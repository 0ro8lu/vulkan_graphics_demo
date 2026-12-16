#include "engine/Renderer.h"
#include "engine/Error.h"
#include "engine/Window.h"

#include <array>

Renderer::Renderer(const Window& window)
  : m_instance(std::make_unique<VulkanInstance>())
  , m_surface(m_instance->createSurface(window))
  , m_device(std::make_unique<GpuDevice>(m_instance->instance(), m_surface))
  , m_profiler(*m_device)
{
  m_allocator = std::make_unique<GpuAllocator>(*m_device);
  m_samplerCache = std::make_unique<SamplerCache>(*m_device);
  m_immediateCommands = std::make_unique<ImmediateCommands>(*m_device);

  const auto initialExtent = window.framebufferSize();
  m_vkSwapchain = std::make_unique<VulkanSwapchain>(
    *m_device,
    m_surface,
    VkExtent2D{ initialExtent.width, initialExtent.height });

  m_frameScheduler = std::make_unique<FrameScheduler>(*m_device, m_profiler);
  m_profiler.resetStatistics(m_vkSwapchain->extent());

  m_frameUniforms = std::make_unique<FrameUniforms>(*m_device, *m_allocator);
}

Renderer::~Renderer()
{
  waitIdle();

  m_hdrPass.reset();
  m_blinnPhongPass.reset();
  m_shadowMapPass.reset();
  m_frameUniforms.reset();
  m_frameScheduler.reset();
  m_vkSwapchain.reset();

  if (m_surface != VK_NULL_HANDLE) {
    m_instance->destroySurface(m_surface);
    m_surface = VK_NULL_HANDLE;
  }
}

void
Renderer::waitIdle() const
{
  if (m_device && m_device->device() != VK_NULL_HANDLE) {
    vkDeviceWaitIdle(m_device->device());
  }
}

bool
Renderer::draw(const SceneRenderData& sceneRenderData)
{
  requireRenderingReady();
  auto frame = m_frameScheduler->beginFrame(*m_vkSwapchain);
  if (!frame) {
    return false;
  }

  m_profiler.measureCpu(FrameProfiler::Cpu::Uniforms, [&] {
    m_frameUniforms->update(frame->currentFrame, sceneRenderData);
  });

  m_profiler.beginGpuFrame(frame->commandBuffer, frame->currentFrame);
  m_profiler.recordPass(*frame, FrameProfiler::Gpu::Shadows, [&] {
    m_shadowMapPass->draw(frame->commandBuffer, sceneRenderData);
  });
  m_profiler.recordPass(*frame, FrameProfiler::Gpu::Lighting, [&] {
    m_blinnPhongPass->draw(
      frame->commandBuffer,
      frame->extent,
      sceneRenderData,
      m_frameUniforms->getCameraDescriptorSet(frame->currentFrame),
      m_frameUniforms->getLightsDescriptorSet(frame->currentFrame),
      m_frameUniforms->getShadowMapDescriptorSet());
  });
  m_profiler.recordPass(
    *frame, FrameProfiler::Gpu::PostProcess, [&] { m_hdrPass->draw(*frame); });

  return m_frameScheduler->submitFrame(*m_vkSwapchain, *frame);
}

void
Renderer::initializeRendering()
{
  if (m_renderingReady) {
    ReportFatalError("Rendering has already been initialized");
  }
  static constexpr auto depthCandidates = std::to_array<VkFormat>({
    VK_FORMAT_D32_SFLOAT,
    VK_FORMAT_D32_SFLOAT_S8_UINT,
    VK_FORMAT_D24_UNORM_S8_UINT,
  });
  const VkFormat depthFormat = m_device->findSupportedFormat(
    depthCandidates,
    VK_IMAGE_TILING_OPTIMAL,
    VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT);

  ShadowMapPass::AttachmentConfig shadowAttachmentConfig{};
  shadowAttachmentConfig.depthFormat = depthFormat;
  shadowAttachmentConfig.directionalAtlasSize = DIRECTIONAL_ATLAS_SIZE;
  shadowAttachmentConfig.spotPointAtlasSize = SPOT_POINT_ATLAS_SIZE;
  m_shadowMapPass = std::make_unique<ShadowMapPass>(
    *m_device, *m_allocator, *m_samplerCache, shadowAttachmentConfig);

  BlinnPhongPass::AttachmentConfig blinnPhongAttachmentConfig{};
  blinnPhongAttachmentConfig.depthFormat = depthFormat;
  blinnPhongAttachmentConfig.width = m_vkSwapchain->width();
  blinnPhongAttachmentConfig.height = m_vkSwapchain->height();

  BlinnPhongPass::LayoutConfig blinnPhongLayoutConfig{};
  blinnPhongLayoutConfig.cameraLayout = m_frameUniforms->getCameraLayout();
  blinnPhongLayoutConfig.directionalShadowmapLayout =
    m_frameUniforms->getShadowMapLayout();
  blinnPhongLayoutConfig.lightsLayout = m_frameUniforms->getLightsLayout();

  m_blinnPhongPass =
    std::make_unique<BlinnPhongPass>(*m_device,
                                     *m_allocator,
                                     *m_samplerCache,
                                     blinnPhongAttachmentConfig,
                                     blinnPhongLayoutConfig);

  HDRPass::AttachmentConfig hdrAttachmentConfig{};
  hdrAttachmentConfig.swapchainImageFormat = m_vkSwapchain->format();
  hdrAttachmentConfig.width = m_vkSwapchain->width();
  hdrAttachmentConfig.height = m_vkSwapchain->height();

  m_hdrPass = std::make_unique<HDRPass>(
    *m_device, *m_allocator, *m_samplerCache, hdrAttachmentConfig);

  m_hdrPass->updateDescriptors(m_blinnPhongPass->hdrAttachment());

  m_blinnPhongPass->updateDescriptors(
    m_shadowMapPass->directionalShadowMap(),
    m_shadowMapPass->spotPointShadowAtlas(),
    m_frameUniforms->getShadowMapDescriptorSet());

  m_vkSwapchain->createFramebuffers(m_hdrPass->presentationRenderPass());
  m_renderingReady = true;
}

void
Renderer::resize(uint32_t width, uint32_t height)
{
  requireRenderingReady();
  if (width == 0 || height == 0) {
    return;
  }

  VkExtent2D newExtent{ width, height };
  m_vkSwapchain->recreateSwapChain(newExtent,
                                   m_hdrPass->presentationRenderPass());
  m_profiler.resetStatistics(m_vkSwapchain->extent());

  m_blinnPhongPass->recreateAttachments(m_vkSwapchain->width(),
                                        m_vkSwapchain->height());
  m_hdrPass->recreateAttachments(m_vkSwapchain->width(),
                                 m_vkSwapchain->height());
  m_hdrPass->updateDescriptors(m_blinnPhongPass->hdrAttachment());
}

void
Renderer::requireRenderingReady() const
{
  if (!m_renderingReady) {
    ReportFatalError(
      "Rendering must be initialized before drawing or resizing");
  }
}
