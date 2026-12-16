#pragma once

#include "engine/VulkanTypes.h"

#include <utility>

class GpuDevice;
struct FrameContext;

// The call sites use the same interface in both builds. Only a profiling build
// includes the backend; the disabled implementation is empty and constexpr.
struct ProfilingStages
{
  enum class Cpu : uint32_t
  {
    Events,
    Update,
    FenceWait,
    Acquire,
    Uniforms,
    Recording,
    Submit,
    Present,
    Count
  };
  enum class Gpu : uint32_t
  {
    Shadows,
    Lighting,
    PostProcess,
    Count
  };
};

#if GRAPHICS_DEMO_PROFILING

#include "engine/FrameContext.h"
#include <array>
#include <chrono>

// Single-threaded. The device must outlive this object; GPU work must finish
// before its destruction.
class FrameProfiler final : public ProfilingStages
{
public:
  class CpuScope
  {
  public:
    CpuScope(FrameProfiler& profiler, Cpu stage) noexcept;
    ~CpuScope();
    CpuScope(const CpuScope&) = delete;
    CpuScope& operator=(const CpuScope&) = delete;

  private:
    FrameProfiler& m_profiler;
    Cpu m_stage;
    std::chrono::steady_clock::time_point m_start;
  };

  explicit FrameProfiler(const GpuDevice& device);
  ~FrameProfiler();
  FrameProfiler(const FrameProfiler&) = delete;
  FrameProfiler& operator=(const FrameProfiler&) = delete;

  void beginCpuFrame();
  void endCpuFrame(bool submitted);
  void resetStatistics(VkExtent2D extent);

  // collectGpu() is called after the corresponding frame-slot fence signals.
  void collectGpu(uint32_t slot);
  void beginGpuFrame(VkCommandBuffer commandBuffer, uint32_t slot);
  void endGpuPass(VkCommandBuffer commandBuffer, uint32_t slot, Gpu pass);
  void submitted(uint32_t slot);

  template<typename F>
  decltype(auto) measureCpu(Cpu stage, F&& work);

  template<typename F>
  void recordPass(const FrameContext& frame, Gpu pass, F&& record);

private:
  using Clock = std::chrono::steady_clock;
  static constexpr uint32_t gpuPassCount = static_cast<uint32_t>(Gpu::Count);
  static constexpr uint32_t queryCount = gpuPassCount + 1;
  static constexpr size_t cpuStageCount = static_cast<size_t>(Cpu::Count);

  void report();

  VkDevice m_device;
  VkQueryPool m_queries = VK_NULL_HANDLE;
  double m_timestampPeriod = 0.0;
  uint64_t m_timestampMask = 0;
  uint64_t m_epoch = 0;
  std::array<uint64_t, MAX_FRAMES_IN_FLIGHT> m_slotEpochs{};
  std::array<bool, MAX_FRAMES_IN_FLIGHT> m_pending{};
  VkExtent2D m_extent{};

  Clock::time_point m_frameStart{};
  Clock::time_point m_reportStart = Clock::now();
  std::array<double, cpuStageCount> m_cpuFrame{};
  std::array<double, cpuStageCount> m_cpuTotals{};
  std::array<double, gpuPassCount> m_gpuTotals{};
  double m_frameTotal = 0.0;
  double m_frameMax = 0.0;
  uint64_t m_cpuSamples = 0;
  uint64_t m_gpuSamples = 0;
};

template<typename F>
decltype(auto)
FrameProfiler::measureCpu(Cpu stage, F&& work)
{
  CpuScope timer(*this, stage);
  return std::forward<F>(work)();
}

template<typename F>
void
FrameProfiler::recordPass(const FrameContext& frame, Gpu pass, F&& record)
{
  CpuScope timer(*this, Cpu::Recording);
  std::forward<F>(record)();
  endGpuPass(frame.commandBuffer, frame.currentFrame, pass);
}

#else

class FrameProfiler final : public ProfilingStages
{
public:
  struct CpuScope
  {
    constexpr CpuScope(FrameProfiler&, Cpu) noexcept {}
  };

  constexpr explicit FrameProfiler(const GpuDevice&) noexcept {}
  constexpr void beginCpuFrame() noexcept {}
  constexpr void endCpuFrame(bool) noexcept {}
  constexpr void resetStatistics(VkExtent2D) noexcept {}
  constexpr void collectGpu(uint32_t) noexcept {}
  constexpr void beginGpuFrame(VkCommandBuffer, uint32_t) noexcept {}
  constexpr void endGpuPass(VkCommandBuffer, uint32_t, Gpu) noexcept {}
  constexpr void submitted(uint32_t) noexcept {}

  template<typename F>
  constexpr decltype(auto) measureCpu(Cpu, F&& work)
  {
    return std::forward<F>(work)();
  }

  template<typename F>
  constexpr void recordPass(const FrameContext&, Gpu, F&& record)
  {
    std::forward<F>(record)();
  }
};

#endif
