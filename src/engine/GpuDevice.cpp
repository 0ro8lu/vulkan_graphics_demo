#include "GpuDevice.h"

#include "engine/Error.h"
#include "engine/VulkanCheck.h"

#include <algorithm>
#include <set>
#include <string_view>
#include <vector>

static QueueFamilyIndices
findQueueFamilies(VkPhysicalDevice device, VkSurfaceKHR surface)
{
  QueueFamilyIndices indices;

  uint32_t queueFamilyCount = 0;
  vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount, nullptr);

  std::vector<VkQueueFamilyProperties> queueFamilies(queueFamilyCount);
  vkGetPhysicalDeviceQueueFamilyProperties(
    device, &queueFamilyCount, queueFamilies.data());

  // First pass: try to find a queue family that supports both graphics and
  // presentation (if surface provided)
  for (uint32_t i = 0; i < queueFamilyCount; ++i) {
    const auto& queueFamily = queueFamilies[i];
    VkBool32 presentSupport = false;
    if (surface != VK_NULL_HANDLE) {
      vkGetPhysicalDeviceSurfaceSupportKHR(device, i, surface, &presentSupport);
    }

    if (queueFamily.queueFlags & VK_QUEUE_GRAPHICS_BIT) {
      if (surface == VK_NULL_HANDLE || presentSupport) {
        indices.graphicsFamily = i;
        if (presentSupport) {
          indices.presentFamily = i;
        }
        break;
      }
    }
  }

  // If no combined family found, search independently
  if (!indices.graphicsFamily.has_value()) {
    for (uint32_t i = 0; i < queueFamilyCount; ++i) {
      if (queueFamilies[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) {
        indices.graphicsFamily = i;
        break;
      }
    }
  }

  if (surface != VK_NULL_HANDLE && !indices.presentFamily.has_value()) {
    for (uint32_t i = 0; i < queueFamilyCount; ++i) {
      VkBool32 presentSupport = false;
      vkGetPhysicalDeviceSurfaceSupportKHR(device, i, surface, &presentSupport);
      if (presentSupport) {
        indices.presentFamily = i;
        break;
      }
    }
  }

  return indices;
}

GpuDevice::GpuDevice(VkInstance instance, VkSurfaceKHR surface)
  : m_instance(instance)
{
  selectPhysicalDevice(surface);
  createLogicalDevice();
}

GpuDevice::~GpuDevice()
{
  if (m_device != VK_NULL_HANDLE) {
    vkDeviceWaitIdle(m_device);
    vkDestroyDevice(m_device, nullptr);
    m_device = VK_NULL_HANDLE;
  }
}

void
GpuDevice::waitIdle() const noexcept
{
  if (m_device != VK_NULL_HANDLE) {
    vkDeviceWaitIdle(m_device);
  }
}

void
GpuDevice::selectPhysicalDevice(VkSurfaceKHR surface)
{
  uint32_t deviceCount = 0;
  vkEnumeratePhysicalDevices(m_instance, &deviceCount, nullptr);

  if (deviceCount == 0) {
    ReportFatalError("Failed to find GPUs with Vulkan support!");
  }

  std::vector<VkPhysicalDevice> devices(deviceCount);
  vkEnumeratePhysicalDevices(m_instance, &deviceCount, devices.data());

  VkPhysicalDevice bestDevice = VK_NULL_HANDLE;
  int32_t bestScore = 0;
  QueueFamilyIndices bestIndices{};
  bool bestPortabilitySupported = false;

  for (const auto& device : devices) {
    QueueFamilyIndices indices{};
    bool portabilitySupported = false;
    int32_t score =
      rateDeviceSuitability(device, surface, indices, portabilitySupported);

    if (score > bestScore) {
      bestScore = score;
      bestDevice = device;
      bestIndices = indices;
      bestPortabilitySupported = portabilitySupported;
    }
  }

  if (bestDevice == VK_NULL_HANDLE || bestScore <= 0) {
    ReportFatalError("Failed to find a suitable GPU!");
  }

  m_physicalDevice = bestDevice;
  m_queueFamilies = bestIndices;
  m_portabilitySubsetSupported = bestPortabilitySupported;

  vkGetPhysicalDeviceProperties(m_physicalDevice, &m_deviceProperties);
  vkGetPhysicalDeviceFeatures(m_physicalDevice, &m_deviceFeatures);
  vkGetPhysicalDeviceMemoryProperties(m_physicalDevice,
                                      &m_deviceMemoryProperties);
}

int32_t
GpuDevice::rateDeviceSuitability(VkPhysicalDevice device,
                                 VkSurfaceKHR surface,
                                 QueueFamilyIndices& outIndices,
                                 bool& outPortabilitySupported) const
{
  outIndices = findQueueFamilies(device, surface);
  bool requirePresent = (surface != VK_NULL_HANDLE);
  if (!outIndices.isComplete(requirePresent)) {
    return 0;
  }

  uint32_t extensionCount = 0;
  vkEnumerateDeviceExtensionProperties(
    device, nullptr, &extensionCount, nullptr);

  std::vector<VkExtensionProperties> availableExtensions(extensionCount);
  vkEnumerateDeviceExtensionProperties(
    device, nullptr, &extensionCount, availableExtensions.data());

  if (!checkDeviceExtensionSupport(device, availableExtensions)) {
    return 0;
  }

  outPortabilitySupported = std::ranges::any_of(
    availableExtensions, [](const VkExtensionProperties& ext) {
      return std::string_view(ext.extensionName) == "VK_KHR_portability_subset";
    });

  if (surface != VK_NULL_HANDLE) {
    uint32_t formatCount = 0;
    vkGetPhysicalDeviceSurfaceFormatsKHR(
      device, surface, &formatCount, nullptr);

    uint32_t presentModeCount = 0;
    vkGetPhysicalDeviceSurfacePresentModesKHR(
      device, surface, &presentModeCount, nullptr);

    if (formatCount == 0 || presentModeCount == 0) {
      return 0;
    }
  }

  VkPhysicalDeviceFeatures supportedFeatures{};
  vkGetPhysicalDeviceFeatures(device, &supportedFeatures);

  if (!supportedFeatures.samplerAnisotropy) {
    return 0;
  }

  // Base score for meeting all requirements
  int32_t score = 1000;

  VkPhysicalDeviceProperties properties{};
  vkGetPhysicalDeviceProperties(device, &properties);

  if (properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) {
    score += 10000;
  } else if (properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU) {
    score += 2000;
  } else if (properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU) {
    score += 1000;
  } else if (properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU) {
    score += 100;
  }

  // Weight VRAM heap size
  VkPhysicalDeviceMemoryProperties memoryProperties{};
  vkGetPhysicalDeviceMemoryProperties(device, &memoryProperties);
  VkDeviceSize deviceLocalMemory = 0;
  for (uint32_t i = 0; i < memoryProperties.memoryHeapCount; ++i) {
    if (memoryProperties.memoryHeaps[i].flags &
        VK_MEMORY_HEAP_DEVICE_LOCAL_BIT) {
      deviceLocalMemory += memoryProperties.memoryHeaps[i].size;
    }
  }
  score += static_cast<int32_t>(deviceLocalMemory / (16 * 1024 * 1024));

  return score;
}

bool
GpuDevice::checkDeviceExtensionSupport(
  VkPhysicalDevice,
  std::span<const VkExtensionProperties> availableExtensions) const
{
  return std::ranges::all_of(
    kRequiredDeviceExtensions, [&](std::string_view required) {
      return std::ranges::any_of(
        availableExtensions, [&](const VkExtensionProperties& ext) {
          return std::string_view(ext.extensionName) == required;
        });
    });
}

void
GpuDevice::createLogicalDevice()
{
  std::vector<VkDeviceQueueCreateInfo> queueCreateInfos;
  std::set<uint32_t> uniqueQueueFamilies = {
    m_queueFamilies.graphicsFamily.value(),
  };
  if (m_queueFamilies.presentFamily.has_value()) {
    uniqueQueueFamilies.insert(m_queueFamilies.presentFamily.value());
  }

  float queuePriority = 1.0f;
  for (uint32_t queueFamily : uniqueQueueFamilies) {
    VkDeviceQueueCreateInfo queueCreateInfo{};
    queueCreateInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    queueCreateInfo.queueFamilyIndex = queueFamily;
    queueCreateInfo.queueCount = 1;
    queueCreateInfo.pQueuePriorities = &queuePriority;
    queueCreateInfos.push_back(queueCreateInfo);
  }

  VkPhysicalDeviceFeatures enabledDeviceFeatures{};
  enabledDeviceFeatures.samplerAnisotropy = VK_TRUE;

  std::vector<const char*> enabledExtensions(kRequiredDeviceExtensions.begin(),
                                             kRequiredDeviceExtensions.end());
  if (m_portabilitySubsetSupported) {
    enabledExtensions.push_back("VK_KHR_portability_subset");
  }

  VkDeviceCreateInfo createInfo{};
  createInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
  createInfo.pEnabledFeatures = &enabledDeviceFeatures;
  createInfo.queueCreateInfoCount =
    static_cast<uint32_t>(queueCreateInfos.size());
  createInfo.pQueueCreateInfos = queueCreateInfos.data();
  createInfo.enabledExtensionCount =
    static_cast<uint32_t>(enabledExtensions.size());
  createInfo.ppEnabledExtensionNames = enabledExtensions.data();
  createInfo.enabledLayerCount = 0;

  VK_CHECK(vkCreateDevice(m_physicalDevice, &createInfo, nullptr, &m_device));

  vkGetDeviceQueue(
    m_device, m_queueFamilies.graphicsFamily.value(), 0, &m_graphicsQueue);
  if (m_queueFamilies.presentFamily.has_value()) {
    vkGetDeviceQueue(
      m_device, m_queueFamilies.presentFamily.value(), 0, &m_presentQueue);
  }
}

VkFormat
GpuDevice::findSupportedFormat(std::span<const VkFormat> candidates,
                               VkImageTiling tiling,
                               VkFormatFeatureFlags features) const
{
  for (VkFormat format : candidates) {
    VkFormatProperties props;
    vkGetPhysicalDeviceFormatProperties(m_physicalDevice, format, &props);

    if (tiling == VK_IMAGE_TILING_LINEAR &&
        (props.linearTilingFeatures & features) == features) {
      return format;
    } else if (tiling == VK_IMAGE_TILING_OPTIMAL &&
               (props.optimalTilingFeatures & features) == features) {
      return format;
    }
  }

  ReportFatalError("Failed to find supported format!");
}

VkImageView
GpuDevice::createImageView(VkImage image,
                           VkFormat format,
                           uint32_t layerCount,
                           VkImageAspectFlags aspectFlags,
                           VkImageViewType viewType,
                           uint32_t levelCount,
                           uint32_t baseMipLevel) const
{
  VkImageViewCreateInfo viewInfo{};
  viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
  viewInfo.image = image;
  viewInfo.viewType = viewType;
  viewInfo.format = format;
  viewInfo.subresourceRange.aspectMask = aspectFlags;
  viewInfo.subresourceRange.baseMipLevel = baseMipLevel;
  viewInfo.subresourceRange.levelCount = levelCount;
  viewInfo.subresourceRange.baseArrayLayer = 0;
  viewInfo.subresourceRange.layerCount = layerCount;

  VkImageView imageView = VK_NULL_HANDLE;
  VK_CHECK(vkCreateImageView(m_device, &viewInfo, nullptr, &imageView));

  return imageView;
}

void
GpuDevice::destroyImageView(VkImageView view) const noexcept
{
  if (view != VK_NULL_HANDLE) {
    vkDestroyImageView(m_device, view, nullptr);
  }
}
