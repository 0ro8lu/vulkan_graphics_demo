#pragma once

#include "engine/FramebufferAttachment.h"

struct SceneRenderData;

#include <optional>

class GpuDevice;
class GpuAllocator;
class SamplerCache;

class BlinnPhongPass
{
public:
  struct AttachmentConfig;
  struct LayoutConfig;

  BlinnPhongPass(const GpuDevice& device,
                 const GpuAllocator& allocator,
                 const SamplerCache& samplerCache,
                 const AttachmentConfig& attachmentConfig,
                 const LayoutConfig& layoutConfig);
  ~BlinnPhongPass();

  BlinnPhongPass(const BlinnPhongPass&) = delete;
  BlinnPhongPass(BlinnPhongPass&& other) = delete;
  BlinnPhongPass& operator=(const BlinnPhongPass&) = delete;
  BlinnPhongPass& operator=(BlinnPhongPass&&) = delete;

  void draw(VkCommandBuffer commandBuffer,
            VkExtent2D extent,
            const SceneRenderData& scene,
            VkDescriptorSet cameraUBODescriptorset,
            VkDescriptorSet lightsUBODescriptorset,
            VkDescriptorSet shadowMapDescriptorSet);
  void recreateAttachments(uint32_t attachmentWidth, uint32_t attachmentHeight);
  void updateDescriptors(const FramebufferAttachment& directionalShadowmap,
                         const FramebufferAttachment& spotPointShadowAtlas,
                         VkDescriptorSet shadowMapDescriptorSet);

  [[nodiscard]] const FramebufferAttachment& hdrAttachment() const noexcept
  {
    return *m_hdrAttachment;
  }

  struct AttachmentConfig
  {
    VkFormat depthFormat;
    uint32_t width;
    uint32_t height;
  };

  struct LayoutConfig
  {
    VkDescriptorSetLayout cameraLayout;
    VkDescriptorSetLayout lightsLayout;
    VkDescriptorSetLayout directionalShadowmapLayout;
    // VkDescriptorSetLayout skyboxLayout;
  };

private:
  std::optional<FramebufferAttachment> m_hdrAttachment;
  std::optional<FramebufferAttachment> m_depthAttachment;
  VkFramebuffer m_hdrFramebuffer{ VK_NULL_HANDLE };
  VkRenderPass m_renderPass{ VK_NULL_HANDLE };

  void createFrameBuffer();
  void createAttachments(uint32_t attachmentWidth,
                         uint32_t attachmentHeight,
                         VkFormat depthFormat);
  void createRenderPass(VkFormat depthImageFormat);

  VkPipeline m_blinnPhongPipeline;
  VkPipelineLayout m_blinnPhongPipelineLayout;

  VkPipeline m_skyboxPipeline;
  VkPipelineLayout m_skyboxPipelineLayout;

  VkPipeline m_lightCubesPipeline;
  VkPipelineLayout m_lightCubesPipelineLayout;

  void createPipelines(const LayoutConfig& layoutConfig);

  const GpuDevice& m_device;
  const GpuAllocator& m_allocator;
  const SamplerCache& m_samplerCache;
};
