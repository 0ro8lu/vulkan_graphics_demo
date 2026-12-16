#include "engine/ResourceManager.h"

#include "engine/GpuDevice.h"

ResourceManager::ResourceManager(const GpuDevice& device,
                                 const GpuAllocator& allocator,
                                 const ImmediateCommands& immediateCommands,
                                 const SamplerCache& samplerCache) noexcept
  : m_device(device)
  , m_allocator(allocator)
  , m_immediateCommands(immediateCommands)
  , m_samplerCache(samplerCache)
{
}

SceneModel
ResourceManager::createModel([[maybe_unused]] const std::filesystem::path& _)
{
  // load the model from disk
  // it will return a set of nodes and stuff, and we need to parse it somehow.
  // extract the meshes (probably as i've already done, but only CPU-sided).
  // maybe the texture could be an index into a separately-handled texture array
  // the rest of the materials except the texture can be just numbers filled in.
  // now generate an id (do we need an id?) or a generation (should the
  // generation be handled by the scene?) like... mh... back to the ownership
  // question... i think the resource manager should own the models, both GPU
  // and CPU. and the id and or generation is going to be needed as an index
  // into an array (or map, in case we want to do caching) of these models, and
  // when you want to delete the model from the scene you pass the id and or
  // generation to the resource manager which (based on caching maybe) is going
  // to remove it. Now, as for the upload, i feel like that should either be
  // handled by a sub-system of the resource manager or by the rm itself, as
  // they will probably be two giant centralized buffers (both index and vertex)
  // instead of being per-model, which is going to make model binding a little
  // more difficult at render time. As now the renderer should question the
  // resource manager about the verex and index buffer, but it should pass the
  // right "slice" for it. How do you get it? You need access to the counterpart
  // of SceneModel, let's call it GPUModel. Ok, we need an index from that,
  // could we use the same one Scene received in SceneModel? If so, couldn't
  // scnene just accidentally ask for a GPUModel when it shouldn't? Isn't this
  // an abstraction leak? Maybe that is pushing in the direction of a separate
  // ResourceManager and... GPUResourceManager? And they should communicate
  // whilst at the same time remaining separate wtf? Ok this is quite complex...
  // and there are surely a ton of things i've not considered yet... I could fix
  // some of this with 'friend' but i don't even know if that is idiomatic C++
  // in the first place... onto the samplers... i think making scene own the
  // resource manager might have been a bad idea? Mhh... let me see. If scene
  // own it, it can pass the rm to the renderer. If the resoure manager hold the
  // sampler (and it is not that static bullshittery) this could work. only
  // awkward thing is that scene is passing an object (res manager) which knows
  // about vulkan and could do a bunch of stuff to the render, that also knows
  // about vulkan and has a bunch of objects to do stuff... i do not know if
  // this could ever fly.

  return SceneModel{
    .id = 0,
  };
}
