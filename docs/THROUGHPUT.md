# Presented gameplay on the RTX 3050 Laptop GPU

**1080p compute improved from 4.864 to 4.697 ms per frame.** That is a 3.4% reduction in median frame time. The new build won six of eight paired runs. Its median ray interval fell 9.9%, with indirect lighting and reflections down from 1.769 to 1.517 ms. The two 720p modes also improved. **1080p DXR was 2.6% slower** by median launch time and remains the fastest 1080p option.

## Full-quality gameplay

The [input replay](../include/za_benchmark.h) drives walking, sprinting, a jump, strafing and camera movement through Nagisa Town with the gameplay update, animation, culling, rendering and HUD active. The engine used its usual 60 Hz simulation step on the NVIDIA GeForce RTX 3050 Laptop GPU. Every launch rendered 600 frames, discarded 30 warmup frames and measured 570, including the final GPU drain. All measured camera matrices changed. Every run had camera checksum `cb7c7bd6`, 93,742 scene draws, 176,859,681 triangles and zero checks of stationary ray history.

The swap chain is a real two-buffer DXGI flip-discard chain attached to a hidden window. Every frame calls `Present(0,0)`. All 32 new-build launches reported 570 measured presents. FPS describes uncapped throughput on this machine. Visible scanout, VSync pacing, audio and input latency are outside the measurement.

Each row compares the **saved release (`build/before-throughput.zip`) → current release**. The first four rounds and four additional rounds used both resolutions, both tracers and both builds with balanced launch order. This totals 64 launches and 36,480 measured frames. Frame time, FPS and ray time are separate medians of launch averages. The paired change is the median of the percentage changes within the eight adjacent old/new pairs. A negative change means faster rendering.

| Gameplay and raw runs | Frame time (ms) | FPS | Paired time change | Faster pairs | Ray time (ms) |
| --- | ---: | ---: | ---: | ---: | ---: |
| 720p compute (`build/throughput/swap-720-all.csv`) | 2.559 → 2.534 | 391.0 → 394.7 | −1.5% | 5/8 | 1.1594 → 1.1109 |
| 720p DXR (`build/throughput/swap-720-all.csv`) | 1.749 → 1.668 | 572.0 → 599.8 | −2.6% | 6/8 | 0.4194 → 0.3628 |
| 1080p compute (`build/throughput/swap-1080-all.csv`) | 4.864 → 4.697 | 205.7 → 213.0 | −4.8% | 6/8 | 2.3696 → 2.1360 |
| 1080p DXR (`build/throughput/swap-1080-all.csv`) | 3.310 → 3.395 | 302.5 → 294.5 | +2.2% | 3/8 | 0.7523 → 0.8007 |

The 1080p DXR comparison varied most. Its previous release ranged from 2.995 to 11.509 ms and the new release from 3.095 to 6.518 ms. All results, including the slowest runs, remain in the tables. The mixed DXR timings and small 720p compute delta warrant caution when predicting FPS on another system.

## Why the first result moved

The [earlier comparison](PRESENTATION.md) measured 10.128 → 10.340 ms for 1080p compute with presentation, yet five of the eight paired runs favored the later build. Before editing, I repeated the comparison with two byte-identical copies of that later build. The six new launches (`build/throughput/replicate.csv`) measured medians of 8.44 ms for its predecessor and 8.21 and 8.17 ms for the two copies. The original 2.1% penalty was sensitive to run order and system load. Indirect light and reflections were the largest repeatable cost, about 3.4 ms out of 8.2 ms.

### Isolating the compute change

The diagnostic build (`build/throughput/interleave.py`) alternated the saved and current compute kernels on successive 1080p gameplay frames with the same renderer, world, CPU code and presentation path. Four 600-frame launches reversed which shader ran first in the order AB, BA, BA, AB. Each pair compares neighboring camera poses, and each pose uses each shader twice across the four runs. GPU timestamps were sampled on every measured frame. The timing below is the median percentage change across 1,140 adjacent pairs (`build/throughput/alternating.csv`).

| GPU interval | Change | Faster pairs |
| --- | ---: | ---: |
| Indirect light and reflections | −18.8% | 748 / 1,140 |
| Shadow and indirect rays together | −14.2% | 738 / 1,140 |
| First through last GPU timestamp | −7.4% | 676 / 1,140 |

Each compute thread used to walk the BVH alongside neighbors with widely different ray directions. [The compute shader](../shaders/rt_trace.hlsl) now schedules each complete 16×16 tile in approximate angular order. Sorting the existing interleaved gradient noise values locally gives a fixed 256-byte permutation. Four 8×8 groups each process a disjoint quarter. Incomplete tiles use the original dispatch coordinates. Both indirect rays, reflections, depth reconstruction, water animation and output writes use the original pixel coordinates. Traversal order, precision, ray length, resolution, materials, filtering and sample counts are unchanged. The native DXR kernels are byte-identical to the saved release.

## What the presentation numbers mean

[Presentation](../src/za_gpu12.c) uses one worker per swap chain. After submitting the command list, the game thread can start the next update and record offscreen draws while the worker runs Present and signals the queue fence. There is at most one pending flip. The window thread services synchronous messages when it has to wait. It joins the worker before reading the next backbuffer index, submitting another list, resizing, taking a capture or shutting down. Worker initialization failure retains synchronous presentation. The renderer also binds related descriptors together and keeps the HDR input bound through the bloom passes.

**Main-thread wait** compares the previous inline Present time with the new time spent joining the worker, including the final join. **DXGI call** measures the full time inside Present on the calling thread. **Allocator wait** measures time waiting to reuse a frame slot. A lower join time does not imply the same reduction in elapsed frame time. CPU recording, GPU execution and presentation overlap.

| Workload | Main-thread wait (ms) | DXGI call (ms) | Allocator wait (ms) | Submit + flip wait (ms) |
| --- | ---: | ---: | ---: | ---: |
| 720p compute | 0.489 → 0.022 | 0.489 → 0.446 | 1.503 → 1.854 | 0.662 → 0.174 |
| 720p DXR | 0.406 → 0.020 | 0.406 → 0.400 | 0.881 → 1.133 | 0.541 → 0.151 |
| 1080p compute | 0.536 → 0.020 | 0.536 → 0.551 | 3.398 → 3.787 | 0.703 → 0.210 |
| 1080p DXR | 0.574 → 0.021 | 0.574 → 0.616 | 2.076 → 2.650 | 0.754 → 0.210 |

The new game thread spent 95–96% less time waiting directly on presentation. The DXGI call itself took longer at 1080p and the wait for an available allocator rose in every workload. The last column adds each launch’s time issuing the list to its exposed presentation cost before taking the median. On the old build, submission already included Present.

The 1080p DXR control (`build/throughput/flip_windows.py`) alternated the inline and worker paths inside the same renderer. Each 15-frame window ended with a GPU drain. Six launches reversed the order so each route segment used each mode three times. The worker won 62 of 114 neighboring pairs (`build/throughput/presentation-windows.csv`), with a median 1.1% reduction. This small, mixed result does not explain the 2.6% slowdown in the separate full-release launches. The latter remains a measured limitation.

Trying the compute permutation on DXR (`build/throughput/dxr_sort.txt`) raised the paired median ray interval by 0.33%. The release keeps the original native kernels.

## Where memory went

[File-backed views](../src/za_arena.c) replace private copies of mesh, rig and animation data when mapping succeeds. The town assets contain 6,634,668 bytes of meshes and rigs and 2,199,040 bytes of animation clips. Upload completion releases the geometry views. Active animation pages can still be resident. The game retains the skeletons and the CPU BVH for gameplay and RT toggles.

[Compute history](../src/za_targets.c) allocates only when two successive views match. During movement a separate null UAV keeps earlier descriptor bindings valid. After 120 intervening submissions the renderer releases unused history once its last fence has completed. This avoids reserving 3.30 MiB at 720p and 7.42 MiB at 1080p on a continuously moving route. The stationary view retains exact depth and guide matching. DXR has no history allocation.

The town's main arena fell from 3,495 to 1,347 KiB, a 61.5% reduction. This is the memory charged to that arena. Median process RAM fell by 0.5–1.0 MiB for compute and rose by 1.2–1.7 MiB for DXR. Peak resident RAM also varied. The process did not see a uniform memory saving.

| Workload | Resident (MiB) | Peak resident (MiB) | Private commit (MiB) | Local GPU (MiB) |
| --- | ---: | ---: | ---: | ---: |
| 720p compute | 166.1 → 165.6 | 174.5 → 175.9 | 283.2 → 280.0 | 117.0 → 113.7 |
| 720p DXR | 247.9 → 249.2 | 263.0 → 262.4 | 380.3 → 381.9 | 145.7 → 145.7 |
| 1080p compute | 174.4 → 173.4 | 182.5 → 184.1 | 326.1 → 319.2 | 170.7 → 163.3 |
| 1080p DXR | 255.9 → 257.6 | 268.9 → 271.7 | 421.4 → 420.5 | 195.3 → 195.3 |

Two frame slots (`build/throughput/slots-pilot.csv`) reduced persistent upload pages from 384 to 256 KiB but lost all four 1080p frame-time comparisons against three slots. Skipping the two compute fallback pipelines on DXR (`build/throughput/memory-pilot.csv`) showed no consistent process RAM saving. The release keeps three slots and the ready fallback.

The process working set includes resident mapped pages, runtime libraries and driver allocations. Private commit and DXGI local usage measure different resources and overlap other counters. Adding them together would double count memory.

## Visual and functional checks

- All 2,400 pre-HUD comparisons (`build/throughput/pixel-hashes.csv`) matched. The verification harness (`build/throughput/verify_route.py`) built both releases with the same blocking readback and compared SHA-256 digests of the entire RGBA image at every step, including warmup. These separate runs are excluded from performance timings.
- Thirteen fixed captures (`build/throughput/quality.txt`) also matched in RGB, including balanced mode, other lighting moods, the title and RT off. The gameplay PNG checks mask the dynamic statistics panel. The pre-HUD comparisons mask nothing.
- Six D3D12 validation runs (`build/throughput/tests.txt`) passed. The RTX 3050 ran auto, compute and DXR, including both quality levels for the explicit backends. Intel UHD ran balanced compute. The tests cover arena rewind, cached versus fresh tracing, retirement and reallocation after a long pan, shader reload, resizing immediately after a flip, sync intervals 0 and 1, capture and RT toggling.
- A standalone release copy without DXIL (`build/throughput/fallback.txt`) automatically chose the compute fallback and issued all 90 measured presents at 903×507 balanced quality.
- The tile coverage check (`build/throughput/verify_results.py`) verifies the 256 entries and checks that every valid pixel is visited once, including partial tiles and odd sizes.

## Reproduce

Run these commands from the project root in PowerShell. The diagnostic scripts use temporary copies of the renderer. The comparison scripts use the saved executable, shaders, compiled DXIL and assets in `build/throughput-baseline`. The two rounds scripts overwrite the CSVs linked above.

```powershell
.\build.cmd
python -B build\throughput\rounds.py
python -B build\throughput\additional.py
python -B build\throughput\interleave.py
python -B build\throughput\flip_windows.py
python -B build\throughput\verify_route.py
python -B tools\compare_frames.py --baseline build\throughput-baseline
.\build.cmd test
```

For a new comparison that writes a separate file, run `python tools\benchmark_rt.py --route --swap --resolution both --frames 600 --pairs 8 --baseline build\throughput-baseline --output build\rerun-throughput.csv`. The standard harness alternates builds within each backend. The two rounds scripts also rotate workloads. See [performance and testing](PERFORMANCE.md) for all test commands and counter definitions.
