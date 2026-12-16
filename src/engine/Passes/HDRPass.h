#pragma once

#include "engine/FrameContext.h"
#include "engine/FramebufferAttachment.h"

#include <optional>

class GpuDevice;
class GpuAllocator;
class SamplerCache;

class HDRPass
{
public:
  struct AttachmentConfig;

  HDRPass(const GpuDevice& device,
          const GpuAllocator& allocator,
          const SamplerCache& samplerCache,
          const AttachmentConfig& attachmentConfig);
  ~HDRPass();

  HDRPass(const HDRPass&) = delete;
  HDRPass(HDRPass&& other) = delete;
  HDRPass& operator=(const HDRPass&) = delete;
  HDRPass& operator=(HDRPass&&) = delete;

  void draw(const FrameContext& frameContext);
  void recreateAttachments(int width, int height);
  void updateDescriptors(const FramebufferAttachment& blinnPhongAttachment);

  [[nodiscard]] VkRenderPass presentationRenderPass() const noexcept
  {
    return m_presentationRenderPass;
  }

  struct AttachmentConfig
  {
    VkFormat swapchainImageFormat;
    uint32_t width;
    uint32_t height;
  };

private:
  std::optional<FramebufferAttachment> m_brightSpotsAttachment;
  std::optional<FramebufferAttachment> m_intermediateBloomAttachment;
  VkFramebuffer m_brightPointFramebuffer{ VK_NULL_HANDLE };
  VkFramebuffer m_horizontalBloomFramebuffer{ VK_NULL_HANDLE };
  VkRenderPass m_brightPointRenderPass{ VK_NULL_HANDLE };
  VkRenderPass m_horizontalBloomRenderPass{ VK_NULL_HANDLE };
  VkRenderPass m_presentationRenderPass{ VK_NULL_HANDLE };
  void createFrameBuffers();
  void createAttachments(uint32_t width, uint32_t height);

  void createRenderPass(VkFormat swapchainImageFormat);

  VkDescriptorPool m_mainDescriptorPool;
  VkDescriptorSetLayout m_bloomDescriptorSetLayout;
  VkDescriptorSet m_brightPointDescriptorSet;
  VkDescriptorSet m_horizontalBloomDescriptorSet;
  VkDescriptorSet m_verticalBloomDescriptorSet;
  void createDescriptors();

  VkPipeline m_brightPointExtractionPipeline;
  VkPipelineLayout m_brightPointExtractionPipelineLayout;

  VkPipeline m_horizontalBloomPipeline;
  VkPipelineLayout m_horizontalBloomPipelineLayout;

  VkPipeline m_verticalBloomPipeline;
  VkPipelineLayout m_verticalBloomPipelineLayout;

  VkPipeline m_compositionPipeline;
  VkPipelineLayout m_compositionPipelineLayout;
  void createPipelines();

  const GpuDevice& m_device;
  const GpuAllocator& m_allocator;
  const SamplerCache& m_samplerCache;
};
