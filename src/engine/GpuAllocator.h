#pragma once

#include "engine/VulkanTypes.h"

class GpuDevice;

// The device must outlive this allocator, which must outlive every resource it
// creates. Creation returns a valid owner or terminates through
// ReportFatalError/VK_CHECK.
class GpuAllocator final
{
public:
  explicit GpuAllocator(const GpuDevice& device);
  ~GpuAllocator();

  GpuAllocator(const GpuAllocator&) = delete;
  GpuAllocator& operator=(const GpuAllocator&) = delete;
  GpuAllocator(GpuAllocator&&) = delete;
  GpuAllocator& operator=(GpuAllocator&&) = delete;

  [[nodiscard]] VmaAllocator allocator() const noexcept { return m_allocator; }

  // --- Buffer management ---

  [[nodiscard]] VulkanBuffer createBuffer(VkDeviceSize size,
                                          VkBufferUsageFlags usage,
                                          BufferType bufferType) const;

  // --- Image management ---

  struct ImageCreateInfo
  {
    uint32_t width = 0;
    uint32_t height = 0;
    VkFormat format = VK_FORMAT_UNDEFINED;
    VkImageUsageFlags usage = 0;
    VkImageAspectFlags aspectFlags = VK_IMAGE_ASPECT_COLOR_BIT;
    uint32_t mipLevels = 1;
    uint32_t layerCount = 1;
    VkImageTiling tiling = VK_IMAGE_TILING_OPTIMAL;
    VkImageCreateFlags flags = 0;
    VkImageViewType viewType = VK_IMAGE_VIEW_TYPE_2D;
  };

  [[nodiscard]] VulkanImage createImage(const ImageCreateInfo& info) const;

private:
  const GpuDevice& m_device;
  VmaAllocator m_allocator{ VK_NULL_HANDLE };
};
