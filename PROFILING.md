# Optional profiling

Profiling is a compile-time option, disabled by default:

```sh
cmake --preset release
cmake --build --preset release --parallel 4
./build/release/Vulkan_Engine
```

The `release` preset uses `Release`, with profiling and application validation
disabled. `debug` also excludes profiling and enables validation. To include the
profiling backend, use the `profile` preset (`RelWithDebInfo`, validation off):

```sh
cmake --preset profile
cmake --build --preset profile --parallel 4
./build/profile/Vulkan_Engine
```

Presets require CMake 3.21 or newer. Any build can select profiling explicitly
with `-DGRAPHICS_DEMO_PROFILING=ON` or `OFF`, independently of build type and
`GRAPHICS_DEMO_VALIDATION=AUTO|ON|OFF`. There is no profiling environment switch.
For a controlled instrumented/uninstrumented comparison, use the same build type
and compiler settings with only `GRAPHICS_DEMO_PROFILING` changed.

When profiling is off, CMake excludes `FrameProfiler.cpp`. A small inline,
constexpr implementation forwards the measured work without timers, logging,
query pools, runtime enable checks, or allocations. The profiler in Renderer is
an empty `[[no_unique_address]]` member; FrameScheduler borrows its interface.
The call sites use the same interface in either build; conditional compilation
is confined to the profiler header and build configuration. Optimized builds
eliminate these forwarding wrappers.

When profiling is on, one report per second is written to stderr in milliseconds:

- CPU: events, input/update/render-data preparation, uniform uploads, command
  recording, fence waiting, acquisition, queue submission, and presentation.
  Frame average/max is CPU iteration elapsed time, including waits, rather than
  pure CPU work or end-to-end display latency.
- GPU: completed-pass intervals for shadows, lighting, and all HDR/bloom/
  presentation work. Bottom-of-pipe timestamps include dependencies and may
  affect overlap; these are not isolated shader execution times.

GPU results are read after the existing frame-slot fence, without an additional
wait. Query ranges are disjoint per frame slot and reset before reuse; timestamp
conversion respects valid bits and the device timestamp period. CPU-only timing
remains available when the queue does not support timestamps.

Reports include resolution and separate CPU/GPU sample counts because GPU results
arrive later. Statistics reset on resize and minimize/restore; old GPU samples
are discarded. Frames skipped or recreated by `Renderer::draw` are excluded.
Deferred resize work happens before scene update and can appear in the first
CPU iteration's maximum at the new resolution, outside the named CPU stages.

## Interpreting measurements

Measurements describe a specific hardware/driver/API path. On this Mac that
includes MoltenVK's translation to Metal. Time spent inside `vkQueueSubmit` can
include driver work, synchronization, or pacing; it does not by itself identify
which one dominates or justify restructuring the renderer.

Use these counters to locate something worth investigating, then inspect a GPU
capture or system trace. Test any proposed optimization on the relevant target.
Do not infer native-Vulkan performance from a MoltenVK run, or generalize results
from one native-Vulkan driver to another. The earlier local timing sample is a
diagnostic observation, not an architectural baseline.

Keep resolution, camera, scene, presentation mode, and build settings fixed for
comparisons, allow warm-up, and ensure validation is disabled when measuring.
External layer injection through Vulkan Configurator or environment variables
can enable validation independently of the application's build configuration.
