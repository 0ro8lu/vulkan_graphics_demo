#include "engine/FrameProfiler.h"
#include "engine/GpuDevice.h"
#include "engine/VulkanCheck.h"

#include <algorithm>
#include <format>
#include <iostream>
#include <limits>
#include <vector>

FrameProfiler::CpuScope::CpuScope(FrameProfiler& profiler, Cpu stage) noexcept
  : m_profiler(profiler)
  , m_stage(stage)
  , m_start(Clock::now())
{
}

FrameProfiler::CpuScope::~CpuScope()
{
  m_profiler.m_cpuFrame[static_cast<size_t>(m_stage)] +=
    std::chrono::duration<double, std::milli>(Clock::now() - m_start).count();
}

FrameProfiler::FrameProfiler(const GpuDevice& device)
  : m_device(device.device())
{
  uint32_t count = 0;
  vkGetPhysicalDeviceQueueFamilyProperties(
    device.physicalDevice(), &count, nullptr);
  std::vector<VkQueueFamilyProperties> families(count);
  vkGetPhysicalDeviceQueueFamilyProperties(
    device.physicalDevice(), &count, families.data());
  const uint32_t bits =
    families[device.queueFamilies().graphicsFamily.value()].timestampValidBits;
  m_timestampPeriod = device.properties().limits.timestampPeriod;
  if (bits == 0 || m_timestampPeriod <= 0.0) {
    std::clog
      << "[profile] GPU timestamps unavailable; CPU timings remain enabled\n";
    return;
  }
  m_timestampMask = bits == 64 ? std::numeric_limits<uint64_t>::max()
                               : (uint64_t{ 1 } << bits) - 1;
  VkQueryPoolCreateInfo info{
    .sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO,
    .queryType = VK_QUERY_TYPE_TIMESTAMP,
    .queryCount = queryCount * MAX_FRAMES_IN_FLIGHT,
  };
  VK_CHECK(vkCreateQueryPool(m_device, &info, nullptr, &m_queries));
  std::clog << "[profile] CPU and GPU timings enabled (milliseconds); GPU "
               "results lag by frame-slot reuse\n";
}

FrameProfiler::~FrameProfiler()
{
  if (m_queries != VK_NULL_HANDLE) {
    vkDestroyQueryPool(m_device, m_queries, nullptr);
  }
}

void
FrameProfiler::beginCpuFrame()
{
  m_cpuFrame.fill(0.0);
  m_frameStart = Clock::now();
}

void
FrameProfiler::endCpuFrame(bool submittedFrame)
{
  if (!submittedFrame) {
    return;
  }
  const double elapsed =
    std::chrono::duration<double, std::milli>(Clock::now() - m_frameStart)
      .count();
  m_frameTotal += elapsed;
  m_frameMax = std::max(m_frameMax, elapsed);
  for (size_t i = 0; i < cpuStageCount; ++i) {
    m_cpuTotals[i] += m_cpuFrame[i];
  }
  ++m_cpuSamples;
  if (Clock::now() - m_reportStart >= std::chrono::seconds(1)) {
    report();
    resetStatistics(m_extent);
  }
}

void
FrameProfiler::resetStatistics(VkExtent2D extent)
{
  m_extent = extent;
  m_reportStart = Clock::now();
  m_cpuTotals.fill(0.0);
  m_gpuTotals.fill(0.0);
  m_frameTotal = m_frameMax = 0.0;
  m_cpuSamples = m_gpuSamples = 0;
  ++m_epoch;
}

void
FrameProfiler::collectGpu(uint32_t slot)
{
  if (m_queries == VK_NULL_HANDLE || !m_pending[slot]) {
    return;
  }
  m_pending[slot] = false;
  if (m_slotEpochs[slot] != m_epoch) {
    return;
  }
  std::array<uint64_t, queryCount> ticks{};
  // The caller already waited for the frame fence: no WAIT_BIT or extra stall.
  const VkResult result = vkGetQueryPoolResults(m_device,
                                                m_queries,
                                                slot * queryCount,
                                                queryCount,
                                                sizeof(ticks),
                                                ticks.data(),
                                                sizeof(uint64_t),
                                                VK_QUERY_RESULT_64_BIT);
  if (result == VK_NOT_READY) {
    return;
  }
  VK_CHECK(result);
  for (uint32_t i = 0; i < gpuPassCount; ++i) {
    const uint64_t delta = (ticks[i + 1] - ticks[i]) & m_timestampMask;
    m_gpuTotals[i] += static_cast<double>(delta) * m_timestampPeriod / 1e6;
  }
  ++m_gpuSamples;
}

void
FrameProfiler::beginGpuFrame(VkCommandBuffer commandBuffer, uint32_t slot)
{
  if (m_queries == VK_NULL_HANDLE) {
    return;
  }
  const uint32_t first = slot * queryCount;
  vkCmdResetQueryPool(commandBuffer, m_queries, first, queryCount);
  // Bottom-of-pipe boundaries measure completed pass intervals. They can affect
  // overlap, so compare throughput with instrumentation disabled as well.
  vkCmdWriteTimestamp(
    commandBuffer, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, m_queries, first);
}

void
FrameProfiler::endGpuPass(VkCommandBuffer commandBuffer,
                          uint32_t slot,
                          Gpu pass)
{
  if (m_queries != VK_NULL_HANDLE) {
    vkCmdWriteTimestamp(commandBuffer,
                        VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,
                        m_queries,
                        slot * queryCount + static_cast<uint32_t>(pass) + 1);
  }
}

void
FrameProfiler::submitted(uint32_t slot)
{
  m_pending[slot] = true;
  m_slotEpochs[slot] = m_epoch;
}

void
FrameProfiler::report()
{
  constexpr std::array names{ "events",   "update", "fence",  "acquire",
                              "uniforms", "record", "submit", "present" };
  std::string line =
    std::format("[profile] {}x{} CPU n={} frame avg={:.3f} max={:.3f} ms |",
                m_extent.width,
                m_extent.height,
                m_cpuSamples,
                m_frameTotal / static_cast<double>(m_cpuSamples),
                m_frameMax);
  for (size_t i = 0; i < cpuStageCount; ++i) {
    line += std::format(" {}={:.3f}",
                        names[i],
                        m_cpuTotals[i] / static_cast<double>(m_cpuSamples));
  }
  if (m_gpuSamples > 0) {
    const double n = static_cast<double>(m_gpuSamples);
    line +=
      std::format(" | GPU n={} shadows={:.3f} lighting={:.3f} post={:.3f} ms",
                  m_gpuSamples,
                  m_gpuTotals[0] / n,
                  m_gpuTotals[1] / n,
                  m_gpuTotals[2] / n);
  } else {
    line += " | GPU unavailable/pending";
  }
  std::clog << line << '\n';
}
