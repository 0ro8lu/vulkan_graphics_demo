#include "GpuAllocator.h"

#include "GpuDevice.h"
#include "engine/VulkanCheck.h"

#include <vk_mem_alloc.h>

GpuAllocator::GpuAllocator(const GpuDevice& device)
  : m_device(device)
{
  VmaAllocatorCreateInfo createInfo{};
  createInfo.physicalDevice = m_device.physicalDevice();
  createInfo.device = m_device.device();
  createInfo.instance = m_device.instance();

  VK_CHECK(vmaCreateAllocator(&createInfo, &m_allocator));
}

GpuAllocator::~GpuAllocator()
{
  if (m_allocator != VK_NULL_HANDLE) {
    vmaDestroyAllocator(m_allocator);
    m_allocator = VK_NULL_HANDLE;
  }
}

VulkanBuffer
GpuAllocator::createBuffer(VkDeviceSize size,
                           VkBufferUsageFlags usage,
                           BufferType bufferType) const
{
  if (size == 0 || usage == 0) {
    ReportFatalError("Buffer creation requires nonzero size and usage");
  }

  VulkanBuffer result{};
  result.m_size = size;

  VkBufferCreateInfo bufferInfo{};
  bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
  bufferInfo.size = size;
  bufferInfo.usage = usage;
  bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

  VmaAllocationCreateInfo allocCreateInfo{};
  allocCreateInfo.usage = VMA_MEMORY_USAGE_AUTO;

  switch (bufferType) {
    case BufferType::STAGING_BUFFER:
      allocCreateInfo.flags =
        VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
        VMA_ALLOCATION_CREATE_MAPPED_BIT;
      break;
    case BufferType::GPU_BUFFER:
      allocCreateInfo.flags = 0;
      break;
  }

  VmaAllocationInfo allocInfo{};
  VK_CHECK(vmaCreateBuffer(m_allocator,
                           &bufferInfo,
                           &allocCreateInfo,
                           &result.m_buffer,
                           &result.m_allocation,
                           &allocInfo));

  vmaSetAllocationName(m_allocator, result.m_allocation, "bufferAllocation");
  result.m_mapped = allocInfo.pMappedData;
  result.m_allocator = m_allocator;
  return result;
}

VulkanImage
GpuAllocator::createImage(const ImageCreateInfo& info) const
{
  if (info.width == 0 || info.height == 0 || info.layerCount == 0 ||
      info.mipLevels == 0 || info.format == VK_FORMAT_UNDEFINED ||
      info.usage == 0 || info.aspectFlags == 0) {
    ReportFatalError("Invalid image creation parameters");
  }

  VulkanImage result{};
  result.m_extent = { info.width, info.height };
  result.m_format = info.format;
  result.m_allocator = m_allocator;
  result.m_device = m_device.device();

  VkImageCreateInfo imageInfo{};
  imageInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
  imageInfo.flags = info.flags;
  imageInfo.imageType = VK_IMAGE_TYPE_2D;
  imageInfo.extent.width = info.width;
  imageInfo.extent.height = info.height;
  imageInfo.extent.depth = 1;
  imageInfo.mipLevels = info.mipLevels;
  imageInfo.arrayLayers = info.layerCount;
  imageInfo.format = info.format;
  imageInfo.tiling = info.tiling;
  imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
  imageInfo.usage = info.usage;
  imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;

  imageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

  VmaAllocationCreateInfo allocCreateInfo{};
  allocCreateInfo.usage = VMA_MEMORY_USAGE_AUTO;
  allocCreateInfo.flags = 0;

  VK_CHECK(vmaCreateImage(m_allocator,
                          &imageInfo,
                          &allocCreateInfo,
                          &result.m_image,
                          &result.m_allocation,
                          nullptr));

  vmaSetAllocationName(m_allocator, result.m_allocation, "imageAllocation");

  result.m_view = m_device.createImageView(result.m_image,
                                           info.format,
                                           info.layerCount,
                                           info.aspectFlags,
                                           info.viewType,
                                           info.mipLevels);

  return result;
}
