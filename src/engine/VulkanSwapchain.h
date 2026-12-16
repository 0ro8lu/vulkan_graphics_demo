#pragma once

#include <optional>
#include <span>
#include <vector>
#include <vulkan/vulkan.h>

#include "engine/GpuDevice.h"

struct SwapChainSupportDetails
{
  VkSurfaceCapabilitiesKHR capabilities{};
  std::vector<VkSurfaceFormatKHR> formats{};
  std::vector<VkPresentModeKHR> presentModes{};
};

class VulkanSwapchain final
{
public:
  explicit VulkanSwapchain(const GpuDevice& device,
                           VkSurfaceKHR surface,
                           VkExtent2D initialExtent);
  ~VulkanSwapchain();

  VulkanSwapchain(const VulkanSwapchain&) = delete;
  VulkanSwapchain& operator=(const VulkanSwapchain&) = delete;
  VulkanSwapchain(VulkanSwapchain&&) = delete;
  VulkanSwapchain& operator=(VulkanSwapchain&&) = delete;

  // The render pass is borrowed for framebuffer creation; it is never owned
  // or stored by the swapchain.
  void recreateSwapChain(VkExtent2D newExtent, VkRenderPass renderPass);
  void createFramebuffers(VkRenderPass renderPass);

  struct AcquiredImage
  {
    uint32_t index;
    bool suboptimal;
  };

  // An empty result means OUT_OF_DATE: no image or semaphore signal to consume.
  // A suboptimal result still owns an acquisition and must be submitted/presented.
  [[nodiscard]] std::optional<AcquiredImage> acquireNextImage(
    VkSemaphore imageAvailableSemaphore);

  [[nodiscard]] bool present(uint32_t imageIndex, VkSemaphore waitSemaphore);

  [[nodiscard]] VkFramebuffer framebuffer(uint32_t imageIndex) const noexcept
  {
    return swapChainFramebuffers[imageIndex];
  }

  [[nodiscard]] size_t imageCount() const noexcept
  {
    return m_swapChainImages.size();
  }

  [[nodiscard]] VkExtent2D extent() const noexcept { return swapChainExtent; }
  [[nodiscard]] uint32_t width() const noexcept
  {
    return swapChainExtent.width;
  }
  [[nodiscard]] uint32_t height() const noexcept
  {
    return swapChainExtent.height;
  }

  [[nodiscard]] VkFormat format() const noexcept { return m_format; }

private:
  VkFormat m_format{ VK_FORMAT_UNDEFINED };
  std::vector<VkFramebuffer> swapChainFramebuffers{};
  VkExtent2D swapChainExtent{};

  const GpuDevice& m_device;
  VkSurfaceKHR m_surface{ VK_NULL_HANDLE };

  [[nodiscard]] SwapChainSupportDetails querySwapChainSupport(
    VkPhysicalDevice device) const;

  VkSwapchainKHR m_swapChain{ VK_NULL_HANDLE };
  std::vector<VkImage> m_swapChainImages{};
  std::vector<VkImageView> m_swapChainImageViews{};

  void createVulkanSwapChain(VkExtent2D extent,
                             VkSwapchainKHR oldSwapchain = VK_NULL_HANDLE);
  void cleanTransientResources();

  [[nodiscard]] static VkSurfaceFormatKHR chooseSwapSurfaceFormat(
    std::span<const VkSurfaceFormatKHR> availableFormats);
  [[nodiscard]] static VkPresentModeKHR chooseSwapPresentMode(
    std::span<const VkPresentModeKHR> availablePresentModes);
  [[nodiscard]] static VkExtent2D chooseSwapExtent(
    const VkSurfaceCapabilitiesKHR& capabilities,
    VkExtent2D requestedExtent);
};
