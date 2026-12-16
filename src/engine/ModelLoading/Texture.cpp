#include "engine/ModelLoading/Texture.h"

#include "engine/Error.h"
#include "engine/GpuAllocator.h"
#include "engine/ImmediateCommands.h"
#include "engine/SamplerCache.h"

#include <cstring>
#include <format>
#include <stb_image.h>

Texture::Texture(const GpuAllocator& allocator,
                 const SamplerCache& samplerCache,
                 const ImmediateCommands& immediateCommands,
                 unsigned char* data,
                 size_t size,
                 SamplerType samplerType)
  : m_samplerType(samplerType)
{
  int texWidth, texHeight, texChannels;

  stbi_uc* pixels = stbi_load_from_memory(data,
                                          static_cast<int>(size),
                                          &texWidth,
                                          &texHeight,
                                          &texChannels,
                                          STBI_rgb_alpha);
  if (!pixels) {
    ReportFatalError(std::format("Failed to load image from memory: {}",
                                 stbi_failure_reason()));
  }

  createTextureImageFromPixels(
    allocator, immediateCommands, pixels, texWidth, texHeight);
  stbi_image_free(pixels);

  m_sampler = samplerCache.get(m_samplerType);
}

Texture::Texture(const GpuAllocator& allocator,
                 const SamplerCache& samplerCache,
                 const ImmediateCommands& immediateCommands,
                 std::string filePath,
                 SamplerType samplerType)
  : m_samplerType(samplerType)
{
  int texWidth, texHeight, texChannels;

  stbi_uc* pixels = stbi_load(
    filePath.c_str(), &texWidth, &texHeight, &texChannels, STBI_rgb_alpha);
  if (!pixels) {
    ReportFatalError(std::format(
      "Failed to load image file '{}': {}", filePath, stbi_failure_reason()));
  }

  createTextureImageFromPixels(
    allocator, immediateCommands, pixels, texWidth, texHeight);
  stbi_image_free(pixels);

  m_sampler = samplerCache.get(m_samplerType);
}

void
Texture::createTextureImageFromPixels(
  const GpuAllocator& allocator,
  const ImmediateCommands& immediateCommands,
  unsigned char* pixels,
  int texWidth,
  int texHeight)
{
  VkDeviceSize imageSize = static_cast<VkDeviceSize>(texWidth) * texHeight * 4;

  // Staging buffer is automatically destroyed when function exits via RAII!
  VulkanBuffer stagingBuffer = allocator.createBuffer(
    imageSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, BufferType::STAGING_BUFFER);

  std::memcpy(stagingBuffer.mapped(), pixels, static_cast<size_t>(imageSize));

  // Allocates image and creates its primary image view automatically!
  m_image = allocator.createImage({
    .width = static_cast<uint32_t>(texWidth),
    .height = static_cast<uint32_t>(texHeight),
    .format = VK_FORMAT_R8G8B8A8_SRGB,
    .usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
  });

  transitionImageLayout(immediateCommands,
                        m_image.image(),
                        VK_IMAGE_LAYOUT_UNDEFINED,
                        VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
  copyBufferToImage(immediateCommands,
                    stagingBuffer.buffer(),
                    m_image.image(),
                    static_cast<uint32_t>(texWidth),
                    static_cast<uint32_t>(texHeight));
  transitionImageLayout(immediateCommands,
                        m_image.image(),
                        VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
}

void
Texture::transitionImageLayout(const ImmediateCommands& immediateCommands,
                               VkImage image,
                               VkImageLayout oldLayout,
                               VkImageLayout newLayout)
{
  immediateCommands.execute([&](VkCommandBuffer commandBuffer) {
    VkImageMemoryBarrier barrier{};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    barrier.oldLayout = oldLayout;
    barrier.newLayout = newLayout;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = image;
    barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    barrier.subresourceRange.baseMipLevel = 0;
    barrier.subresourceRange.levelCount = 1;
    barrier.subresourceRange.baseArrayLayer = 0;
    barrier.subresourceRange.layerCount = 1;

    VkPipelineStageFlags sourceStage;
    VkPipelineStageFlags destinationStage;

    if (oldLayout == VK_IMAGE_LAYOUT_UNDEFINED &&
        newLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL) {
      barrier.srcAccessMask = 0;
      barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;

      sourceStage = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
      destinationStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
    } else if (oldLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL &&
               newLayout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
      barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
      barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

      sourceStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
      destinationStage = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    } else {
      ReportFatalError(
        std::format("Unsupported image layout transition from {} to {}",
                    static_cast<int>(oldLayout),
                    static_cast<int>(newLayout)));
    }

    vkCmdPipelineBarrier(commandBuffer,
                         sourceStage,
                         destinationStage,
                         0,
                         0,
                         nullptr,
                         0,
                         nullptr,
                         1,
                         &barrier);
  });
}

void
Texture::copyBufferToImage(const ImmediateCommands& immediateCommands,
                           VkBuffer buffer,
                           VkImage image,
                           uint32_t width,
                           uint32_t height)
{
  immediateCommands.execute([&](VkCommandBuffer commandBuffer) {
    VkBufferImageCopy region{};
    region.bufferOffset = 0;
    region.bufferRowLength = 0;
    region.bufferImageHeight = 0;
    region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    region.imageSubresource.mipLevel = 0;
    region.imageSubresource.baseArrayLayer = 0;
    region.imageSubresource.layerCount = 1;
    region.imageOffset = { 0, 0, 0 };
    region.imageExtent = { width, height, 1 };

    vkCmdCopyBufferToImage(commandBuffer,
                           buffer,
                           image,
                           VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                           1,
                           &region);
  });
}
