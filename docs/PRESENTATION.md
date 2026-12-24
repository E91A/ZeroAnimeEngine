# DXR and compute gameplay on the RTX 3050 Laptop GPU

**The 720p DXR regression was reversed.** On the same offscreen route that previously measured a 1.1% slowdown, median frame time dropped from 4.264 to 3.522 ms in a fresh six-pair comparison. With presentation, 720p DXR fell from 4.019 to 3.724 ms. Both comparisons favored the new build in five of six pairs. The biggest saving came from ending foliage traversal after the first leaf.

## Gameplay with presentation

The [scripted route](../include/za_benchmark.h) drives walking, sprinting, a jump, strafing and camera orbit through Nagisa Town with the gameplay update, animation, culling, full-quality rendering and HUD active. Every run used the NVIDIA GeForce RTX 3050 Laptop GPU and 60 Hz simulation. After 30 warmup frames, all 570 measured frames had changing view matrices, no stationary ray reuse, camera checksum `cb7c7bd6`, 93,742 scene draws and 176,859,681 triangles across the route. The benchmarks include the final GPU drain and omit initialization.

The swap-chain runs use a hidden DXGI window and a real flip-discard swap chain with `Present(0,0)` every frame. This measures uncapped gameplay throughput. The player's monitor refresh, interactive VSync, audio and input latency are outside the measurement.

Each row compares **the immediately preceding DX12 build → the new release**. Frame time and FPS are separate medians of the logged values. The paired change is the median of the percentage changes within individual rounds. Lower times are better. The raw files include all launches.

| Gameplay and raw runs | Frame time (ms) | FPS | Paired time change | Faster pairs | Ray time (ms) | Resident RAM (MiB) |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 720p compute (`build/present/swap-720.csv`) | 4.951 → 4.667 | 202.2 → 214.3 | −3.6% | 5/6 | 2.2651 → 1.9900 | 159.6 → 163.4 |
| 720p DXR (`build/present/swap-720.csv`) | 4.019 → 3.724 | 248.9 → 268.5 | −8.3% | 5/6 | 1.4370 → 0.6980 | 248.7 → 248.9 |
| 1080p compute (`build/present/swap-1080-all.csv`) | 10.128 → 10.340 | 98.8 → 96.8 | −2.5% | 5/8 | 5.1793 → 5.4305 | 164.8 → 174.1 |
| 1080p DXR (`build/present/swap-1080-all.csv`) | 7.772 → 5.664 | 129.2 → 177.1 | −21.9% | 7/8 | 2.9390 → 1.3738 | 251.3 → 245.7 |

**DXR ray time fell in all 14 presentation pairs.** The 720p median ray interval fell 51.4%. Median frame time fell 7.3% at 720p and 27.1% at 1080p. CPU time spent inside Present changed from 1.097 to 1.090 ms at 720p and from 0.941 to 0.838 ms at 1080p. CPU and GPU intervals overlap. Faster ray traversal was the clearest benefit. The data show little change in the cost of the 720p Present call itself.

The laptop ran other GPU workloads, with large changes in clocks and scheduling. The first four 1080p rounds (`build/present/swap-1080.csv`) had compute means ranging from 3.531 to 16.736 ms. The four extra rounds (`build/present/swap-1080-extra.csv`) rotated all four build and tracer combinations through each launch position. The table keeps all eight rounds. In compute, the new 1080p build won five pairs but had a 2.1% higher median time across launches. The supplemental series alone measured 9.814 → 9.764 ms. Treat 1080p compute as inconclusive. The compute shader itself did not change. DXR also had extreme runs, so the percentage gains depend on load.

The offscreen 720p DXR check (`build/present/dxr-720.csv`) used the same route without presentation and timed the ray stage without the extra pass markers. Its six pairs measured 234.8 → 284.1 FPS and 1.460 → 0.650 ms of GPU ray time. The frame-time median fell 17.4%, with a median paired change of −12.0%. Compare results within each series because the runs took place under different loads.

**Memory tradeoff.** The additional opaque height costs 0.75 MiB across three lighting modes. The full DXR grid now uses 2.25 MiB. DXGI local usage rose from 144.94 to 145.69 MiB at 720p and from 194.50 to 195.25 MiB at 1080p. The compute index and GPU allocation stayed the same. Resident process RAM varied by launch. The 1080p compute working set rose 9.3 MiB at the median while private commit fell 1.6 MiB.

## Isolating DXR under changing load

The diagnostic build (`build/present/interleave.py`) alternates the two releases’ native DXIL pairs inside a single process, using the original two-float or current three-float buffer layout as appropriate. All other passes run the current code. Four presentations of the same route at each resolution reverse the starting order twice. This gives each shader the same set of camera views across runs. Each individual pair consists of neighboring frames. GPU timestamps cover every measured frame in this test.

| Resolution | Ray time change | Faster ray pairs | Whole GPU frame change | Faster GPU pairs |
| --- | ---: | ---: | ---: | ---: |
| 720p | −60.52% | 1,003 / 1,140 | −18.54% | 793 / 1,140 |
| 1080p | −55.71% | 990 / 1,140 | −18.56% | 813 / 1,140 |

These are medians of adjacent-frame percentage changes (`build/present/alternating.csv`). All eight runs showed a median improvement in both timing intervals. The ray interval includes shadows, indirect lighting and reflections. The whole GPU interval runs from the shadow map through the HUD. CPU time spent in Present is outside these GPU timestamps. These results isolate the DXR change from the shared renderer updates.

## Shadow queries

The [native shader](../shaders/rt_trace.hlsl) previously visited every intersected leaf until it found an opaque blocker or finished the ray. The town uses one foliage transmission factor of 0.42, regardless of how many leaves overlap. The first foliage candidate therefore establishes the result unless a solid blocks the ray.

1. The existing directional grid can still prove that a segment is fully lit or fully blocked. Uncertain segments use the inline DXR query.
2. On the first foliage candidate the shader ends that query. The [grid](../src/za_sun_grid.c) now also stores the highest possible **opaque** blocker in each cell. Foliage supplies no height to this bound. A ray already above the bound has transmission 0.42.
3. Otherwise a second hardware query ignores non-opaque geometry and stops at the first solid. It starts at the original minimum distance because candidate order is unspecified. The maximum distance stays inside the original segment and, where available, just beyond the last possible solid. Outside the grid or for unsupported light directions the original distance limit stays in effect.

Indirect light and reflections retain their closest-hit queries. The sample counts, ray resolution, full-resolution geometry, foliage shading, denoising and animated shadows are unchanged. Compute continues to use its original candidate lists and stackless BVH fallback.

## Presentation

The [renderer](../src/za_renderer_d3d12.c) acquires the current backbuffer when compositing and reuses it through HUD rendering and the final transition to Present. The cached binding is valid only on the same recorded list. A readback, resize, next frame or fresh command list requires rebinding. Bloom updates only its four root constants. [Resource transitions](../src/za_targets.c) for the same pass are grouped into one call.

A separate experiment moved character shadows between ray tracing and filtering. Median GPU time rose slightly. Signaling the frame fence before Present also gave inconsistent results. Both experiments were discarded. The shipped code retains the original pass order, two swap-chain buffers, three allocator slots, one submission per normal frame, post-Present fence and interactive VSync behavior.

## Visual and renderer checks

- The route verification script (`build/present/verify_route.py`) built diagnostic copies from the saved and current sources, checked the native shaders against each release and read the complete RGBA8 backbuffer before the HUD with the swap chain active. The 2,400 pairs of SHA-256 digests (`build/present/pixel-hashes.csv`) matched, including warmup. Each of the four comparisons covered 600 distinct frames. No pixels were masked. Readback forces a wait, so these copies were excluded from performance measurements.
- All PNG checks (`build/present/quality.txt`) matched exactly across 13 individual views including the jump, turn, return, balanced quality, golden hour, dusk and shadow maps. They exercise HUD drawing on the normal list and skip only the variable performance card in gameplay.
- The six debug-layer runs (`build/present/tests.txt`) cover the RTX 3050 and Intel UHD fallback. They check 864 visibility bounds per run against full triangle scans, including rays between the opaque and foliage bounds, and exercise shader reload, resize, presentation and readback. The image comparisons establish agreement for these workloads and views.

## Reproduce

Run from the workspace root in PowerShell. The source and binary snapshot (`build/before-present.zip`) and `build/present-baseline` contain the preceding release. The latter also contains the matching 53 asset files and shader cache. The commands below write fresh CSVs. The four supplementary 1080p rounds (`build/present/rounds.py`) follow the same settings, rotating launch order across both backends. That script reads the original four-round CSV and writes the extra and combined CSVs in the report directory.

```powershell
.\build.cmd
python -B tools\benchmark_rt.py --baseline build\present-baseline --route --frames 600 --resolution 720p --backend dxr --pairs 6 --output build\rerun-dxr-720.csv
python -B tools\benchmark_rt.py --baseline build\present-baseline --route --frames 600 --resolution 720p --swap --pairs 6 --output build\rerun-swap-720.csv
python -B tools\benchmark_rt.py --baseline build\present-baseline --route --frames 600 --resolution 1080p --swap --pairs 4 --output build\rerun-swap-1080.csv
.\build.cmd test
python tools\compare_frames.py --baseline build\present-baseline
```

For a direct comparison between the two tracers in the current build, run `python tools\benchmark_rt.py --route --swap --resolution both --frames 600 --pairs 4`. See [performance and testing](PERFORMANCE.md) for individual counters and [the previous route report](MOTION.md) for the earlier 720p regression.
