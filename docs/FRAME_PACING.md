# Asterfall frame pacing, memory and startup

[Build and play](../README.md) · [Benchmark tool](../tools/benchmark_rt.py) · [Controls](ASTERFALL_INTERIORS.md)

On the RTX 3050 Laptop, the updated game averaged **143.9–144.0 FPS with 144 Hz VSync**. The longest interval containing a player entry was **7.63 ms** and the longest exit was **7.61 ms**. The worst interval anywhere in these four visible walks was **23.45 ms**. These measurements include the new wait before input.

## Visible gameplay at 144 Hz

All tables compare **previous → updated**. This replay used the normal HUD, collision and input simulation in a muted, non-activating window. FPS measures throughput up to the final queue drain. Intervals include display pacing and the Windows message pump.

| Full RT | FPS | GPU ms | P99 ms | P99.9 ms | Peak ms | Over 16.67 ms |
|---|---:|---:|---:|---:|---:|---:|
| 720p DXR | 144.0 → 144.0 | 0.965 → 0.951 | 10.67 → 7.58 | 12.21 → 7.90 | 22.22 → 9.65 | 2 → 0 |
| 720p compute | 143.6 → 144.0 | 1.081 → 1.055 | 10.48 → 7.65 | 17.50 → 9.17 | 28.17 → 16.02 | 5 → 0 |
| 1080p DXR | 143.9 → 143.9 | 1.763 → 1.595 | 10.43 → 7.74 | 12.36 → 9.18 | 13.85 → 21.12 | 0 → 2 |
| 1080p compute | 144.0 → 143.9 | 1.895 → 1.658 | 10.26 → 7.77 | 19.42 → 8.11 | 24.52 → 23.45 | 5 → 2 |

| Full RT | Slot wait ms | Present ms | Join ms | Longest entry ms | Longest exit ms |
|---|---:|---:|---:|---:|---:|
| 720p DXR | 6.333 → 0.002 | 6.200 → 0.383 | 0.154 → 0.003 | 7.02 → 7.39 | 6.83 → 6.97 |
| 720p compute | 6.352 → 0.002 | 6.128 → 0.379 | 0.167 → 0.003 | 6.83 → 7.15 | 6.77 → 7.28 |
| 1080p DXR | 6.410 → 0.002 | 5.860 → 0.437 | 0.119 → 0.003 | 6.89 → 7.07 | 6.66 → 7.61 |
| 1080p compute | 6.410 → 0.002 | 5.601 → 0.423 | 0.100 → 0.003 | 8.24 → 7.63 | 6.84 → 7.18 |

In 16,200 measured frames per build, 12 → 4 intervals exceeded 16.67 ms and 0 → 0 exceeded 33.33 ms. The longest interval with any nearby door open was 23.19 → 12.72 ms. The deliberate wait before input averaged 6.30–6.34 ms per frame in the new build. This is how most of the wait for the next refresh moved out of the allocator and the presentation call. The wait columns overlap and cannot be summed.

DXGI reported 16200 → 16200 flips and 16218 → 16207 refreshes between the two statistics queries. The measured workload submitted exactly 16,200 presents per build. Pending flips at the boundaries can change the statistics by a frame or two. CPU submission intervals do not measure physical input-to-photon latency.

## Uncapped gameplay

This replay keeps the two-buffer flip swap chain and calls `Present(0,0)` in a hidden window. These rates show rendering throughput above the monitor cap. They do not measure visible refresh rate.

| Full RT | FPS | GPU ms | P99 ms | P99.9 ms | Peak ms | Over 16.67 ms |
|---|---:|---:|---:|---:|---:|---:|
| 720p DXR | 1045.9 → 1034.5 | 0.859 → 0.860 | 2.22 → 2.39 | 3.84 → 3.47 | 24.85 → 4.90 | 1 → 0 |
| 720p compute | 905.8 → 924.4 | 1.022 → 0.972 | 2.42 → 2.50 | 3.92 → 5.56 | 25.51 → 21.96 | 3 → 2 |
| 1080p DXR | 543.1 → 521.7 | 1.764 → 1.837 | 3.22 → 3.38 | 3.95 → 4.12 | 21.73 → 14.63 | 1 → 0 |
| 1080p compute | 467.2 → 478.7 | 2.071 → 2.013 | 3.65 → 3.75 | 5.62 → 4.18 | 23.62 → 5.29 | 2 → 0 |

| Full RT | Slot wait ms | Present ms | Join ms | Longest entry ms | Longest exit ms |
|---|---:|---:|---:|---:|---:|
| 720p DXR | 0.516 → 0.526 | 0.296 → 0.298 | 0.012 → 0.017 | 1.58 → 1.76 | 1.53 → 1.59 |
| 720p compute | 0.647 → 0.600 | 0.285 → 0.306 | 0.009 → 0.015 | 2.31 → 1.87 | 1.47 → 1.30 |
| 1080p DXR | 1.309 → 1.356 | 0.539 → 0.530 | 0.007 → 0.003 | 2.35 → 3.19 | 2.68 → 1.85 |
| 1080p compute | 1.598 → 1.512 | 0.504 → 0.524 | 0.009 → 0.004 | 3.39 → 3.06 | 1.82 → 3.41 |

Across 16,200 frames per build the number of intervals over 16.67 ms changed from 7 to 2. The worst interval was 25.51 → 21.96 ms. During this series the highest launch-end temperature reading was 87 °C. 6 of 8 launch-end readings indicated thermal limiting. Clock rates and background work vary on this laptop. Small differences from one walk are uncertain.

In this pass compute throughput rose at both sizes. Uncapped DXR fell 1.1% at 720p and 3.9% at 1080p. A second DXR-only pass (`dxrReverse.csv`) also measured lower uncapped rates, 947.3 → 915.0 and 582.2 → 520.9 FPS. All four follow-up launches ended under thermal limiting. The 1080p clock snapshots were 1,477 → 1,297 MHz. That is a confounder, and the data cannot determine how much of the slowdown is due to the engine. The worst interval on that follow-up was 35.74 ms. The uncapped results should be treated as a remaining regression.

## Memory

These values come from the uncapped walks, after the last frame drained. Local memory is the process’s DXGI local segment usage, in MiB. It includes driver resources. Working set and private commit describe process memory. They can move in different directions. None of these final snapshots is a peak.

| Full RT | Local GPU MiB | Working set MiB | Private commit MiB |
|---|---:|---:|---:|
| 720p DXR | 214.83 → 196.45 | 271.0 → 263.4 | 460.8 → 467.7 |
| 720p compute | 183.81 → 167.31 | 184.0 → 177.1 | 362.6 → 371.4 |
| 1080p DXR | 260.83 → 242.71 | 275.8 → 273.0 | 498.7 → 502.2 |
| 1080p compute | 229.81 → 215.38 | 190.1 → 186.0 | 396.4 → 399.0 |

The separate `memory.csv` diagnostic took 516 snapshots in each configuration per build, including the five crossings. Before the final lighting-atlas change the maximum local readings fell by 13.88–17.88 MiB. The last change removed eight additional 64 KiB tiles. This earlier diagnostic stays separate from the release table.

## Startup to the first completed frame

| Full RT at 1080p | Previous | Updated | Shorter by |
|---|---:|---:|---:|
| DXR fresh | 9.674 s | 1.562 s | 83.9% |
| DXR repeat | 2.250 s | 0.922 s | 59.1% |
| compute fresh | 8.829 s | 1.336 s | 84.9% |
| compute repeat | 2.147 s | 0.716 s | 66.7% |

Fresh launches used the contents each player ships with. The updated player has 44 portable stages and starts without driver PSOs. Repeat launches reused all 41 DXR or 39 compute pipelines. The comparison uses one previous and one new launch per condition. A private temporary installation isolated the engine caches. Windows file caches and the driver cache stayed enabled. The timer starts in the engine and stops after the first frame's GPU work and presentation join, before the timed gameplay. It excludes process creation and screen scanout. Using only the old boot log would have excluded initial acceleration structure setup.

## Image checks

The rendering changes produced **16,320 matching HUD frames** across every tick of the bridge walk at both sizes on both paths. An additional 2,394 pre-HUD comparisons cover the bridge and shorter routes, including a raster-only run. Another 404 cover Balanced mode. Each comparison hashes the complete RGBA8 readback. The readback runs are separate from timing.

After those comparisons, the last storage change extended zero-tile detection to partial texture edges. A synthetic 257 × 385 texture then passed a byte-for-byte GPU round trip on both the NVIDIA and Intel adapters. Four full-resolution captures from the shipping executable also matched the earlier release at the bakery, house, exit and palace. The D3D12 validation tests include 41 enclosed views checked against full-screen tracing and 89 scenic views. Cache tests covered stale and truncated records, nested includes, read-only storage and missing DXIL.

## What was measured

I used the NVIDIA GeForce RTX 3050 Laptop GPU with 4 GiB of VRAM, driver 610.88 and a 144 Hz display. Both builds used the same Asterfall data, Full RT, resolution, normal third-person controls, collision, lighting, HUD and camera. The timed replays use scripted input with a fixed 1/60 s simulation step so both builds see the same game state at each tick. They are automated gameplay, with sound muted and no human timing variability.

The continuous route walks from the bridge into Dawn Bakery and out, enters Hearth House 019, climbs to the loft, comes down and leaves, then enters the palace. It takes 68 seconds of game time. With the fixed step it runs faster in real time at higher FPS. The benchmark excludes 30 warmup frames and times the next 4,050. Every measured full walk has the following checks.

- 3,957 frames with camera motion, camera hash `30c5a79b`, 831,250 draws and 1,887,928,711 triangles.
- Three player entries and two exits, 1,891 indoor frames and 1,594 enclosed frames.

The reference uses the prior [interiors release](INTERIOR_PERFORMANCE.md), rebuilt with timing and display hooks in `display_base.json`. The renderer and shaders in that build are unchanged. The tables use one complete walk per configuration and build. The visible reference was the first recorded set of matching baseline walks. The release walks ran later. In the primary uncapped comparison the reference ran first for DXR and the updated build first for compute. Earlier queue experiments and diagnostic traces are excluded from these tables. No individual frames were removed.

The GPU column averages timestamp samples from up to 128 measured frames per walk. Each percentile is taken within a walk. Peak entry and exit durations refer to the specific frame the player's room changed. Approaching, opening and closing a door can happen on other frames. No new scene data is loaded while crossing a threshold.

## What the profiler found

In the first 12 uncapped presentation runs of the previous release, 45 of 48,600 update-to-submit samples took longer than 16.67 ms. The two worst delays occurred in different places. A 720p DXR frame waited 97.9 ms to join the presentation worker. A 1080p compute frame spent 92.1 ms waiting for an allocator fence.

For a separate diagnostic, I timestamped every pass of every measured frame. Across 64,800 frames the longest GPU command interval was 3.51 ms. The gaps between command lists reached 44.31 ms. A CPU wait for a frame slot includes time waiting for the worker to signal the fence after `Present`. It cannot be used as a measurement of how long the GPU spent shading. The detailed trace also identified delays waking the worker and resuming the game after it finished.

During an earlier 1080p DXR diagnostic, one exit frame had a 111.47 ms submission interval. Its GPU work was 1.58 ms and its pre-input wait was 110.39 ms. Other gaps included time in `PeekMessage`. An isolated instrumented run recorded 18–19 ms inside that function when a [Windows power notification](https://learn.microsoft.com/en-us/windows/win32/power/wm-powerbroadcast) arrived. In that exit interval, the refresh counter advanced 16 times while the flip count advanced once. The window callback in the input test itself was fast. The trace establishes the timing overlap, without identifying why Windows took that long to deliver the notification.

## Changes

### Frame pacing

- A dedicated Win32 thread owns the game window. It keeps servicing messages while the game loads, renders and waits. The game consumes one consistent snapshot of held keys, newly pressed keys, ordered digits, mouse movement, wheel and resize state. The window stays alive until after the renderer releases the swap chain. A live drag defers resizing the GPU buffers until the drag ends. The render thread waits directly on an event when another thread owns the window. An inline window owner still dispatches synchronous messages during a wait.
- The VSync swap chain allows two frames of latency. It waits [before polling input, including on the first frame](https://learn.microsoft.com/en-us/windows/win32/api/dxgi1_3/nf-dxgi1_3-idxgiswapchain2-getframelatencywaitableobject). This makes input newer at submission and puts deliberate refresh pacing in a separate counter. The asynchronous presentation worker still signals the GPU fence after `Present`. The game waits for that fence before reusing a command allocator.
- Uncapped presentation and offscreen profiling keep their original synchronization intervals. The live performance display includes pacing in frame time. No artificial benchmark delay, skipped rendering, frame interpolation or quality scaling is used.
- During diagnosis I tried a short timeout that continued rendering without a signalled display event. It allowed the queue to grow from two to four pending presents. The driver then blocked in `Present` again. That experiment was discarded.

A separate queue-depth trial compared two and three pending frames. With three allowed, the longest intervals across the four configurations were 34.8–56.2 ms. With two allowed they were 8.4–23.7 ms. The two-frame setting also avoids the extra potential frame of input latency.

In a 1080p diagnostic with both tracers I alternated the wait method in groups of four frames (ABBA, then BAAB in the reversed runs). Each method received 8,100 samples. With message-aware waits on the game thread, 13 intervals exceeded 16.67 ms and P99.9 was 17.15 ms. Direct event waits had one such interval and an 8.45 ms P99.9. Mean GPU work was 1.608 and 1.609 ms respectively. These are measurements of the wait methods in an instrumented build, separate from the release comparison.

### Memory and GPU work

- On compatible adapters the 2048 × 2048 shadow map reserves its full coordinate space. A conservative mask covers every possible PCF footprint including diagonal neighbours. Nearby spare tiles stay mapped so small movements seldom update the queue. The backing heap also serves bloom after the last shadow reader. Busy scenes and raster-only lighting can expand to the full map, and the overflow allocation retires only after a fence.
- Only completely zero RGBA base tiles may be left unmapped on [tiled resource tier 2 or higher](https://learn.microsoft.com/en-us/windows/win32/api/d3d12/ne-d3d12-d3d12_tiled_resources_tier). The four character textures save 4 MiB. The indoor lighting atlas saves another 0.5 MiB. Right and bottom edges check only valid texels. Colour behind zero alpha, all generated mips and the packed tail remain intact. Unsupported layouts use fully backed textures.
- Both paths project each character's ground contact volume into a conservative 16 × 16 screen mask. Per-pixel evaluation visits only the possible characters in their original order. Volumes intersecting the near plane cover every tile.
- The DXR hit buffer stores the original edge vectors, packed colour and emission in 32 bytes per triangle. The BLAS still uses all original positions. The compute tracer retains its 48-byte triangles. Versioned DXIL prevents old kernels from interpreting the new stride.
- On devices supporting mixed heaps, transient DXR ray outputs share storage with the later HDR colour pass. [Aliasing barriers](https://learn.microsoft.com/en-us/windows/win32/api/d3d12/nf-d3d12-id3d12device-createplacedresource) separate the two lifetimes. The denoiser clamps to the padded valid region and HDR starts with a full clear. Compute history stays independent. The fallback uses ordinary resources.

### Startup

- CPU scene loading, lossless geometry packing and the projected sunlight index overlap device creation. Shader work runs in small batches. Once both mipmap pipelines are ready, the owner can submit texture and mesh uploads while workers complete the remaining pipelines. Three upload pages circulate through the existing allocator fences. No disk reads or pipeline compilation occur at a doorway.
- The Windows ZIP includes only portable Shader Model 5 bytecode alongside the source and DXIL. A regular source build prepares the same stage cache automatically. To refresh it, run `.\build\ZeroAnimeEngine.exe --bake-shaders`. Stage keys include expanded source, entry point, target and compiler flags. After timing, a clean-install test found that absolute paths in compiler-generated `#line` records invalidated the cache when the game moved. The final key excludes those diagnostic markers. All 44 packaged shader payloads matched the tested bytecode byte for byte.
- [D3D12 pipeline libraries](https://learn.microsoft.com/en-us/windows/win32/api/d3d12/nf-d3d12-id3d12device1-createpipelinelibrary) are created locally per adapter and backend. The library input stays live until the library is released. The root signature, shader bytes and pipeline recipes contribute to the key. D3D12 validates compatibility and the [individual descriptors](https://learn.microsoft.com/en-us/windows/win32/api/d3d12/nf-d3d12-id3d12pipelinelibrary-loadgraphicspipeline). Missing, stale, corrupt, unsupported or unwritable caches fall back to compilation. Driver libraries are excluded from both distributable packages.

## Reproduce

On Windows x64, run the following from the repository root. The release build prepares the portable shader cache after linking.

```powershell
.\build.cmd
.\build.cmd test
.\build\ZeroAnimeTests.exe --scene assets/scenes/asterfall.zascene --rt-backend dxr
.\build\ZeroAnimeTests.exe --scene assets/scenes/asterfall.zascene --rt-backend compute
python -B tools/check_shader_cache.py --backend dxr
python -B tools/check_shader_cache.py --backend compute --driver-only
python -B builder/package_asterfall.py --verify
```

Run the following separately in PowerShell. The first opens muted windows at both resolutions and includes VSync. Leave them visible for valid display measurements. The second runs the same route at maximum speed with a hidden swap chain. The engine verifies the requested API, adapter, backend, frame count, camera signature, door crossings, draws and triangles. The default here is Full RT.

```powershell
$route = @('--scene', 'assets/scenes/asterfall.zascene', '--arrival', 'bridge', '--visit-route', '--resolution', 'both', '--pairs', '2')
python -B tools/benchmark_rt.py @route --display --output build/display.csv
python -B tools/benchmark_rt.py @route --swap --output build/uncapped.csv
```

The separate measurements archive (`build/pacing/Asterfall-Pacing-Measurements.zip`) is a local profiling artifact excluded from Git. It contains the original renderer and instrumentation, scripts for matched before/after runs, CSVs, all-frame diagnostic traces, cache tests and pixel digests. Extract it into the project directory alongside `src` and `build`. See `build/pacing/Read-Pacing.md`. To check the recorded results without opening a game window, run `python -X utf8 -B build/pacing/report.py` with NumPy installed.
