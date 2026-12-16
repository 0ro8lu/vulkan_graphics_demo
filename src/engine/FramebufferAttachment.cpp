#include "engine/FramebufferAttachment.h"
#include "engine/Error.h"
#include "engine/GpuAllocator.h"
#include "engine/SamplerCache.h"

#include <utility>

FramebufferAttachment
FramebufferAttachment::create(const CreateInfo& info)
{
  if (!info.allocator) {
    ReportFatalError("Framebuffer attachment requires an allocator");
  }
  if (info.width == 0 || info.height == 0 || info.layerCount == 0) {
    ReportFatalError(
      "Framebuffer attachment requires nonzero dimensions and layers");
  }

  if ((info.usage & VK_IMAGE_USAGE_SAMPLED_BIT) && !info.samplerCache) {
    ReportFatalError("Sampled framebuffer attachment requires a sampler cache");
  }
  VulkanImage image = createImage(*info.allocator,
                                 { info.width, info.height },
                                 info.format,
                                 info.usage,
                                 info.layerCount);

  VkSampler sampler = VK_NULL_HANDLE;
  if ((info.usage & VK_IMAGE_USAGE_SAMPLED_BIT) && info.samplerCache) {
    if (info.samplerAddressMode == VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE) {
      sampler = info.samplerCache->get(SamplerType::LinearClampToEdge);
    } else if (info.samplerAddressMode ==
               VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER) {
      sampler = info.samplerCache->get(SamplerType::LinearClampToBorder);
    } else {
      sampler = info.samplerCache->get(SamplerType::LinearRepeat);
    }
  }

  return FramebufferAttachment(info, std::move(image), sampler);
}

FramebufferAttachment::FramebufferAttachment(const CreateInfo& info,
                                             VulkanImage&& image,
                                             VkSampler sampler) noexcept
  : m_image(std::move(image))
  , m_sampler(sampler)
  , m_usage(info.usage)
  , m_allocator(info.allocator)
  , m_layerCount(info.layerCount)
{
}

VkImageAspectFlags
FramebufferAttachment::determineAspectMask(VkImageUsageFlags usage) noexcept
{
  VkImageAspectFlags aspectMask = 0;
  if (usage & VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT) {
    aspectMask |= VK_IMAGE_ASPECT_COLOR_BIT;
  }
  if (usage & VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT) {
    aspectMask |= VK_IMAGE_ASPECT_DEPTH_BIT;
  }
  return aspectMask;
}

void
FramebufferAttachment::resize(uint32_t width, uint32_t height)
{
  if (getWidth() == width && getHeight() == height) {
    return;
  }

  if (width == 0 || height == 0 || !m_allocator) {
    ReportFatalError("Framebuffer attachment resize requires nonzero "
                     "dimensions and an allocator");
  }

  VulkanImage newImage = createImage(
    *m_allocator, { width, height }, getFormat(), m_usage, m_layerCount);

  m_image = std::move(newImage);
}

VulkanImage
FramebufferAttachment::createImage(const GpuAllocator& allocator,
                                    VkExtent2D extent,
                                    VkFormat format,
                                    VkImageUsageFlags usage,
                                    uint32_t layerCount)
{
  return allocator.createImage({
    .width = extent.width,
    .height = extent.height,
    .format = format,
    .usage = usage,
    .aspectFlags = determineAspectMask(usage),
    .layerCount = layerCount,
    .viewType =
      layerCount > 1 ? VK_IMAGE_VIEW_TYPE_2D_ARRAY : VK_IMAGE_VIEW_TYPE_2D,
  });
}
