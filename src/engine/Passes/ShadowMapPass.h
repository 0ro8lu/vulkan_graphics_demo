#pragma once

#include "engine/FramebufferAttachment.h"

struct SceneRenderData;
class GpuDevice;
class GpuAllocator;
class SamplerCache;

#include <optional>

class ShadowMapPass
{
public:
  struct AttachmentConfig;

  ShadowMapPass(const GpuDevice& device,
                const GpuAllocator& allocator,
                const SamplerCache& samplerCache,
                const AttachmentConfig& attachmentConfig);
  ~ShadowMapPass();

  ShadowMapPass(const ShadowMapPass&) = delete;
  ShadowMapPass(ShadowMapPass&& other) = delete;
  ShadowMapPass& operator=(const ShadowMapPass&) = delete;
  ShadowMapPass& operator=(ShadowMapPass&&) = delete;

  void draw(VkCommandBuffer commandBuffer, const SceneRenderData& scene);

  [[nodiscard]] const FramebufferAttachment& directionalShadowMap()
    const noexcept
  {
    return *m_directionalShadowMap;
  }
  [[nodiscard]] const FramebufferAttachment& spotPointShadowAtlas()
    const noexcept
  {
    return *m_spotPointShadowAtlas;
  }

  struct AttachmentConfig
  {
    VkFormat depthFormat;
    uint32_t directionalAtlasSize;
    uint32_t spotPointAtlasSize;
  };

private:
  std::optional<FramebufferAttachment> m_directionalShadowMap;
  std::optional<FramebufferAttachment> m_spotPointShadowAtlas;
  VkFramebuffer m_directionalShadowMapFramebuffer{ VK_NULL_HANDLE };
  VkRenderPass m_shadowMapRenderPass{ VK_NULL_HANDLE };
  VkFramebuffer m_spotShadowMapFramebuffer{ VK_NULL_HANDLE };
  void createShadowMaps(VkFormat depthImageFormat);

  void createFrameBuffers();

  void createDirectionalRenderPass();

  VkPipeline m_shadowMapPipeline;
  VkPipelineLayout m_shadowMapPipelineLayout;
  void createShadowMapPipeline();

  uint32_t m_directionalShadowmapSize;
  uint32_t m_spotPointShadowmapSize;

  const GpuDevice& m_device;
  const GpuAllocator& m_allocator;
  const SamplerCache& m_samplerCache;
};
