#pragma once

#include <cstdint>
#include <optional>
#include <vulkan/vulkan_core.h>

VK_DEFINE_HANDLE(VmaAllocation);
VK_DEFINE_HANDLE(VmaAllocator);
using VmaAllocationCreateFlags = VkFlags;

inline constexpr uint32_t MAX_FRAMES_IN_FLIGHT = 2;

enum BufferType
{
  STAGING_BUFFER,
  GPU_BUFFER,
};

// Owns the buffer and allocation, but borrows the allocator/device lifetime.
// Finish all GPU use before destruction, reset(), or replacing this owner by
// move assignment. Getters return borrowed handles; callers must not destroy
// them.

/// TODO: probably move this out of here
struct VulkanBuffer
{
  VulkanBuffer() noexcept = default;
  ~VulkanBuffer() noexcept;

  VulkanBuffer(VulkanBuffer&& other) noexcept;
  VulkanBuffer& operator=(VulkanBuffer&& other) noexcept;

  VulkanBuffer(const VulkanBuffer&) = delete;
  VulkanBuffer& operator=(const VulkanBuffer&) = delete;

  void reset() noexcept;

  [[nodiscard]] constexpr bool isValid() const noexcept
  {
    return m_buffer != VK_NULL_HANDLE;
  }

  [[nodiscard]] constexpr operator VkBuffer() const noexcept
  {
    return m_buffer;
  }
  [[nodiscard]] constexpr VkBuffer buffer() const noexcept { return m_buffer; }
  [[nodiscard]] constexpr VmaAllocation allocation() const noexcept
  {
    return m_allocation;
  }
  [[nodiscard]] constexpr void* mapped() const noexcept { return m_mapped; }
  [[nodiscard]] constexpr VkDeviceSize size() const noexcept { return m_size; }
  [[nodiscard]] constexpr VmaAllocator allocator() const noexcept
  {
    return m_allocator;
  }

private:
  friend class GpuAllocator;

  VkBuffer m_buffer{ VK_NULL_HANDLE };
  VmaAllocation m_allocation{ VK_NULL_HANDLE };
  void* m_mapped{ nullptr };
  VkDeviceSize m_size{ 0 };
  VmaAllocator m_allocator{ VK_NULL_HANDLE };
};

// Owns the image, allocation, and primary view; destroys the view before the
// image. Allocator/device must outlive it. Finish GPU use and destroy
// referencing framebuffers before destruction/reset/replacement; update
// descriptors afterward. Handles returned by getters are borrowed and must not
// be destroyed by callers.
struct VulkanImage
{
  VulkanImage() noexcept = default;
  ~VulkanImage() noexcept;

  VulkanImage(VulkanImage&& other) noexcept;
  VulkanImage& operator=(VulkanImage&& other) noexcept;

  VulkanImage(const VulkanImage&) = delete;
  VulkanImage& operator=(const VulkanImage&) = delete;

  void reset() noexcept;

  [[nodiscard]] constexpr bool isValid() const noexcept
  {
    return m_image != VK_NULL_HANDLE;
  }

  [[nodiscard]] constexpr operator VkImage() const noexcept { return m_image; }
  [[nodiscard]] constexpr VkImage image() const noexcept { return m_image; }
  [[nodiscard]] constexpr VmaAllocation allocation() const noexcept
  {
    return m_allocation;
  }
  [[nodiscard]] constexpr VkImageView view() const noexcept { return m_view; }
  [[nodiscard]] constexpr VkExtent2D extent() const noexcept
  {
    return m_extent;
  }
  [[nodiscard]] constexpr VkFormat format() const noexcept { return m_format; }
  [[nodiscard]] constexpr VmaAllocator allocator() const noexcept
  {
    return m_allocator;
  }
  [[nodiscard]] constexpr VkDevice device() const noexcept { return m_device; }

private:
  friend class GpuAllocator;

  VkImage m_image{ VK_NULL_HANDLE };
  VmaAllocation m_allocation{ VK_NULL_HANDLE };
  VkImageView m_view{ VK_NULL_HANDLE };
  VkExtent2D m_extent{ 0, 0 };
  VkFormat m_format{ VK_FORMAT_UNDEFINED };
  VmaAllocator m_allocator{ VK_NULL_HANDLE };
  VkDevice m_device{ VK_NULL_HANDLE };
};

enum class SamplerType : uint8_t
{
  LinearRepeat = 0,
  LinearClampToEdge,
  LinearClampToBorder,
  NearestClampToEdge,
  Count
};

struct QueueFamilyIndices
{
  std::optional<uint32_t> graphicsFamily;
  std::optional<uint32_t> presentFamily;

  [[nodiscard]] bool isComplete(bool requirePresent = true) const noexcept
  {
    if (requirePresent) {
      return graphicsFamily.has_value() && presentFamily.has_value();
    }
    return graphicsFamily.has_value();
  }
};
