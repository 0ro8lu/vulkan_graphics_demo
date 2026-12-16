#pragma once

#include <string>

#include "engine/VulkanTypes.h"

class GpuAllocator;
class SamplerCache;
class ImmediateCommands;

// GPU use must finish before destruction or move assignment replaces the image.
class Texture final
{
public:
  Texture() = default;
  Texture(const GpuAllocator& allocator,
          const SamplerCache& samplerCache,
          const ImmediateCommands& immediateCommands,
          unsigned char* data,
          size_t size,
          SamplerType samplerType = SamplerType::LinearRepeat);
  Texture(const GpuAllocator& allocator,
          const SamplerCache& samplerCache,
          const ImmediateCommands& immediateCommands,
          std::string filePath,
          SamplerType samplerType = SamplerType::LinearRepeat);

  ~Texture() = default;

  Texture(Texture&& other) noexcept = default;
  Texture& operator=(Texture&& other) noexcept = default;

  Texture(const Texture&) = delete;
  Texture& operator=(const Texture&) = delete;

  [[nodiscard]] VkImage image() const noexcept { return m_image.image(); }
  [[nodiscard]] VkImageView view() const noexcept { return m_image.view(); }
  [[nodiscard]] VkSampler sampler() const noexcept { return m_sampler; }
  [[nodiscard]] SamplerType samplerType() const noexcept
  {
    return m_samplerType;
  }
  [[nodiscard]] bool isValid() const noexcept { return m_image.isValid(); }

private:
  // Borrowed from SamplerCache; the cache must outlive this texture.
  VkSampler m_sampler = VK_NULL_HANDLE;
  VulkanImage m_image{};
  SamplerType m_samplerType{ SamplerType::LinearRepeat };

  void createTextureImageFromPixels(const GpuAllocator& allocator,
                                    const ImmediateCommands& immediateCommands,
                                    unsigned char* pixels,
                                    int texWidth,
                                    int texHeight);

  static void transitionImageLayout(const ImmediateCommands& immediateCommands,
                                    VkImage image,
                                    VkImageLayout oldLayout,
                                    VkImageLayout newLayout);

  static void copyBufferToImage(const ImmediateCommands& immediateCommands,
                                VkBuffer buffer,
                                VkImage image,
                                uint32_t width,
                                uint32_t height);
};
