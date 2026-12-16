#pragma once

#include <filesystem>

class GpuDevice;
class GpuAllocator;
class ImmediateCommands;
class SamplerCache;

// does this belong in a separete .h file?
// Most definitely, alongside the methods to modify the transforms of the model
struct SceneModel
{
  size_t id; // do we even need an id? i don't know what else to put here...
  // i've seen some generation counters but i didn't quite grasp how they
  // work... glm transform (mat4)
};

class ResourceManager final
{
public:
  explicit ResourceManager(const GpuDevice& device,
                           const GpuAllocator& allocator,
                           const ImmediateCommands& immediateCommands,
                           const SamplerCache& samplerCache) noexcept;

  // move constructor
  ResourceManager(ResourceManager&&) = default;
  ResourceManager& operator=(ResourceManager&&) = delete;

  SceneModel createModel(const std::filesystem::path& path);

  // TODO: these will need to be private eventually! Scene shouldn't access
  // them!
  [[maybe_unused]] const GpuDevice& m_device;
  [[maybe_unused]] const GpuAllocator& m_allocator;
  [[maybe_unused]] const ImmediateCommands& m_immediateCommands;
  [[maybe_unused]] const SamplerCache& m_samplerCache;
};
