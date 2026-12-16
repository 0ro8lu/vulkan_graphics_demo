#pragma once

#include "engine/VulkanTypes.h"

class GpuAllocator;
class SamplerCache;

class FramebufferAttachment
{
public:
  struct CreateInfo
  {
    uint32_t width = 0;
    uint32_t height = 0;
    VkFormat format = VK_FORMAT_UNDEFINED;
    uint32_t layerCount = 1;
    VkImageUsageFlags usage = 0;
    const GpuAllocator* allocator = nullptr;
    const SamplerCache* samplerCache = nullptr;
    VkSamplerAddressMode samplerAddressMode =
      VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
  };

  // Returns a valid attachment or terminates. Allocator and any sampler cache
  // must outlive the attachment. Vulkan allocation failures use the same fatal
  // policy.
  [[nodiscard]] static FramebufferAttachment create(
    const CreateInfo& info);

  ~FramebufferAttachment() noexcept = default;

  FramebufferAttachment(FramebufferAttachment&& other) noexcept = default;
  FramebufferAttachment& operator=(FramebufferAttachment&& other) noexcept =
    default;

  FramebufferAttachment(const FramebufferAttachment&) = delete;
  FramebufferAttachment& operator=(const FramebufferAttachment&) = delete;

  // Caller must finish GPU use and release framebuffers referencing the old
  // view. Zero extents are invalid; minimized windows are handled by Renderer.
  void resize(uint32_t width, uint32_t height);

  [[nodiscard]] VkFormat getFormat() const noexcept { return m_image.format(); }
  [[nodiscard]] VkImage getImage() const noexcept { return m_image.image(); }
  [[nodiscard]] VkImageView getView() const noexcept { return m_image.view(); }
  [[nodiscard]] VkSampler getSampler() const noexcept { return m_sampler; }
  [[nodiscard]] bool hasSampler() const noexcept
  {
    return m_sampler != VK_NULL_HANDLE;
  }
  [[nodiscard]] uint32_t getWidth() const noexcept
  {
    return m_image.extent().width;
  }
  [[nodiscard]] uint32_t getHeight() const noexcept
  {
    return m_image.extent().height;
  }
  [[nodiscard]] uint32_t getLayerCount() const noexcept { return m_layerCount; }
  [[nodiscard]] VkImageUsageFlags getUsage() const noexcept { return m_usage; }

private:
  FramebufferAttachment(const CreateInfo& info,
                        VulkanImage&& image,
                        VkSampler sampler) noexcept;

  [[nodiscard]] static VkImageAspectFlags determineAspectMask(
    VkImageUsageFlags usage) noexcept;

  [[nodiscard]] static VulkanImage createImage(const GpuAllocator& allocator,
                                               VkExtent2D extent,
                                               VkFormat format,
                                               VkImageUsageFlags usage,
                                               uint32_t layerCount);

  VulkanImage m_image{};
  VkSampler m_sampler = VK_NULL_HANDLE;
  VkImageUsageFlags m_usage = 0;
  const GpuAllocator* m_allocator = nullptr;
  uint32_t m_layerCount = 0;
};
