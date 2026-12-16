#include "engine/Application.h"
#include "engine/Input.h"
#include "engine/Renderer.h"
#include "engine/Scene.h"
#include "engine/Window.h"

#include <chrono>
#include <format>
#include <memory>
#include <utility>

Application::Application(uint32_t width,
                         uint32_t height,
                         std::string_view appTitle)
  : m_width(width)
  , m_height(height)
  , m_title(appTitle)
{
  m_window = std::make_unique<Window>(Window::Config{
    .width = m_width,
    .height = m_height,
    .title = m_title,
  });

  m_renderer = std::make_unique<Renderer>(*m_window);

  m_scene =
    std::make_unique<Scene>(ResourceManager(m_renderer->device(),
                                            m_renderer->allocator(),
                                            m_renderer->immediateCommands(),
                                            m_renderer->samplerCache()));

  m_renderer->initializeRendering();

  const auto initialSize = m_window->framebufferSize();
  m_scene->m_camera->resizeCamera(initialSize.width, initialSize.height);

  m_window->setResizeCallback(
    [this](uint32_t w, uint32_t h) { requestResize(w, h); });
}

void
Application::requestResize(uint32_t width,
                           uint32_t height,
                           bool forceRecreation) noexcept
{
  if (!m_pendingResize) {
    m_pendingResize.emplace();
  }
  m_pendingResize->extent = { width, height };
  // A window callback must not cancel an out-of-date/suboptimal recovery,
  // even when the framebuffer size has not changed.
  m_pendingResize->forceRecreation |= forceRecreation;
}

void
Application::applyPendingResize()
{
  // Consume before recreating: callbacks during recreation become a new
  // request for the next iteration rather than being cleared afterward.
  const auto request = std::exchange(m_pendingResize, std::nullopt);
  if (!request || request->extent.width == 0 || request->extent.height == 0) {
    return;
  }

  const auto current = m_renderer->swapchain().extent();
  if (!request->forceRecreation && request->extent.width == current.width &&
      request->extent.height == current.height) {
    return;
  }

  m_renderer->resize(request->extent.width, request->extent.height);
  const auto actual = m_renderer->swapchain().extent();
  m_scene->m_camera->resizeCamera(actual.width, actual.height);
}

Application::~Application()
{
  if (m_renderer) {
    m_renderer->waitIdle();
  }

  m_scene.reset();
  m_renderer.reset();
  m_window.reset();
}

void
Application::run()
{
  auto lastFrameTime = std::chrono::steady_clock::now();
  auto lastFpsUpdateTime = lastFrameTime;
  int frameCount = 0;
  constexpr double fpsUpdateInterval = 1.0;

  GameEvent gameEvents = {};
  auto& profiler = m_renderer->profiler();
  profiler.resetStatistics(m_renderer->swapchain().extent());

  while (!m_window->shouldClose()) {
    profiler.beginCpuFrame();
    profiler.measureCpu(FrameProfiler::Cpu::Events,
                        [&] { m_window->pollEvents(); });

    if (m_window->shouldClose()) {
      break;
    }

    if (m_window->isMinimized()) {
      m_window->waitEventsWhileMinimized();
      const auto resumeTime = std::chrono::steady_clock::now();
      lastFrameTime = resumeTime;
      lastFpsUpdateTime = resumeTime;
      frameCount = 0;
      const auto extent = m_window->framebufferSize();
      requestResize(extent.width, extent.height);
      profiler.resetStatistics(m_renderer->swapchain().extent());
      continue;
    }

    applyPendingResize();

    const auto frameStart = std::chrono::steady_clock::now();
    const std::chrono::duration<float> rawDelta = frameStart - lastFrameTime;
    lastFrameTime = frameStart;

    // Clamp delta time to 100ms max to prevent simulation tunneling/spikes
    const float deltaTime = std::min(rawDelta.count(), 0.1f);

    if (m_window->isKeyPressed(KeyCode::Escape)) {
      m_window->setShouldClose(true);
    }

    const auto& renderData =
      profiler.measureCpu(FrameProfiler::Cpu::Update, [&]() -> decltype(auto) {
        GameEvent::pollGameEvents(*m_window, gameEvents);
        m_scene->update(deltaTime, gameEvents);
        return m_scene->getRenderData();
      });
    const bool frameComplete = m_renderer->draw(renderData);
    if (!frameComplete) {
      const auto extent = m_window->framebufferSize();
      requestResize(extent.width, extent.height, true);
    }
    profiler.endCpuFrame(frameComplete);

    // FPS Counter via std::format
    frameCount++;
    const auto now = std::chrono::steady_clock::now();
    const double elapsedSinceFpsUpdate =
      std::chrono::duration<double>(now - lastFpsUpdateTime).count();

    if (elapsedSinceFpsUpdate >= fpsUpdateInterval) {
      const double currentFps = frameCount / elapsedSinceFpsUpdate;
      const std::string newTitle =
        std::format("{} | FPS: {:.0f}", m_title, currentFps);
      m_window->setTitle(newTitle);

      frameCount = 0;
      lastFpsUpdateTime = now;
    }
  }

  if (m_renderer) {
    m_renderer->waitIdle();
  }
}
