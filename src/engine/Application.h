#pragma once

#include "engine/Window.h"
#include "engine/ResourceManager.h"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

class Renderer;
class Scene;

class Application final
{
public:
  Application(uint32_t width, uint32_t height, std::string_view appTitle);
  ~Application();

  Application(const Application&) = delete;
  Application& operator=(const Application&) = delete;
  Application(Application&&) = delete;
  Application& operator=(Application&&) = delete;

  void run();

private:
  struct ResizeRequest
  {
    WindowExtent extent;
    bool forceRecreation = false;
  };

  void requestResize(uint32_t width,
                     uint32_t height,
                     bool forceRecreation = false) noexcept;
  void applyPendingResize();

  uint32_t m_width{ 800 };
  uint32_t m_height{ 600 };
  std::string m_title;

  // TODO: Do these need to be pointers? All of them? What about normal objects, or heck even references?
  std::unique_ptr<Window> m_window;
  std::unique_ptr<Renderer> m_renderer;
  std::unique_ptr<Scene> m_scene;

  std::optional<ResizeRequest> m_pendingResize;
};
