#include "engine/VulkanTypes.h"
#include <utility>
#include <vk_mem_alloc.h>

VulkanBuffer::~VulkanBuffer() noexcept
{
  reset();
}

void
VulkanBuffer::reset() noexcept
{
  if (m_buffer != VK_NULL_HANDLE && m_allocator != VK_NULL_HANDLE) {
    vmaDestroyBuffer(m_allocator, m_buffer, m_allocation);
    m_buffer = VK_NULL_HANDLE;
    m_allocation = VK_NULL_HANDLE;
    m_mapped = nullptr;
    m_size = 0;
    m_allocator = VK_NULL_HANDLE;
  }
}

VulkanBuffer::VulkanBuffer(VulkanBuffer&& other) noexcept
  : m_buffer(std::exchange(other.m_buffer, VK_NULL_HANDLE))
  , m_allocation(std::exchange(other.m_allocation, VK_NULL_HANDLE))
  , m_mapped(std::exchange(other.m_mapped, nullptr))
  , m_size(std::exchange(other.m_size, 0))
  , m_allocator(std::exchange(other.m_allocator, VK_NULL_HANDLE))
{
}

VulkanBuffer&
VulkanBuffer::operator=(VulkanBuffer&& other) noexcept
{
  if (this != &other) {
    reset();
    m_buffer = std::exchange(other.m_buffer, VK_NULL_HANDLE);
    m_allocation = std::exchange(other.m_allocation, VK_NULL_HANDLE);
    m_mapped = std::exchange(other.m_mapped, nullptr);
    m_size = std::exchange(other.m_size, 0);
    m_allocator = std::exchange(other.m_allocator, VK_NULL_HANDLE);
  }
  return *this;
}

VulkanImage::~VulkanImage() noexcept
{
  reset();
}

void
VulkanImage::reset() noexcept
{
  if (m_view != VK_NULL_HANDLE && m_device != VK_NULL_HANDLE) {
    vkDestroyImageView(m_device, m_view, nullptr);
    m_view = VK_NULL_HANDLE;
  }
  if (m_image != VK_NULL_HANDLE && m_allocator != VK_NULL_HANDLE) {
    vmaDestroyImage(m_allocator, m_image, m_allocation);
    m_image = VK_NULL_HANDLE;
    m_allocation = VK_NULL_HANDLE;
  }
  m_extent = { 0, 0 };
  m_format = VK_FORMAT_UNDEFINED;
  m_allocator = VK_NULL_HANDLE;
  m_device = VK_NULL_HANDLE;
}

VulkanImage::VulkanImage(VulkanImage&& other) noexcept
  : m_image(std::exchange(other.m_image, VK_NULL_HANDLE))
  , m_allocation(std::exchange(other.m_allocation, VK_NULL_HANDLE))
  , m_view(std::exchange(other.m_view, VK_NULL_HANDLE))
  , m_extent(std::exchange(other.m_extent, { 0, 0 }))
  , m_format(std::exchange(other.m_format, VK_FORMAT_UNDEFINED))
  , m_allocator(std::exchange(other.m_allocator, VK_NULL_HANDLE))
  , m_device(std::exchange(other.m_device, VK_NULL_HANDLE))
{
}

VulkanImage&
VulkanImage::operator=(VulkanImage&& other) noexcept
{
  if (this != &other) {
    reset();
    m_image = std::exchange(other.m_image, VK_NULL_HANDLE);
    m_allocation = std::exchange(other.m_allocation, VK_NULL_HANDLE);
    m_view = std::exchange(other.m_view, VK_NULL_HANDLE);
    m_extent = std::exchange(other.m_extent, { 0, 0 });
    m_format = std::exchange(other.m_format, VK_FORMAT_UNDEFINED);
    m_allocator = std::exchange(other.m_allocator, VK_NULL_HANDLE);
    m_device = std::exchange(other.m_device, VK_NULL_HANDLE);
  }
  return *this;
}
