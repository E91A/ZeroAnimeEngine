# Moving-camera benchmarks on the RTX 3050 Laptop GPU

**Compute beat D3D11 in all six rounds on each 720p camera path.** On the moving title it took 2.327 ms versus D3D11’s 2.667 ms. On the gameplay route it took 2.648 ms versus 3.294 ms. The [earlier title profile](DX12_PROFILE.md#moving-camera) had shown a 1.7% regression. The previous DX12 release itself edged ahead of D3D11 in this rerun. The most useful comparison is between builds measured together.

**DXR ray tracing improved modestly.** Isolating the new ray shaders on adjacent frames showed a 1.88% drop in DXR ray time and a 0.74% drop in GPU frame time. At 720p the release benchmark saw lower DXR ray cost but slightly higher end-to-end frame time. Both paths matched the previous renderer on every frame of the full 720p route.

## Release builds

Each row shows **previous DX12 → current DX12**, with full ray tracing and offscreen rendering. Lower times are better. The columns give separate medians across launches. A faster pair means the current build spent less time per frame in that round. Two-build comparisons alternate launch order and three-build comparisons use all six orders. No launches were removed.

| Workload and raw runs | Frame time (ms) | Frame change | FPS | Ray dispatches (ms) | Resident RAM (MiB) | Faster pairs |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Title 720p compute (`build/motion/title.csv`) | 2.587 → 2.327 | −10.0% | 386.6 → 429.7 | 1.1198 → 0.9232 | 112.4 → 114.4 | 6/6 |
| Gameplay 720p compute (`build/motion/route-compute.csv`) | 3.079 → 2.648 | −14.0% | 324.9 → 377.7 | 1.7392 → 1.2593 | 112.1 → 114.2 | 5/6 |
| Gameplay 720p DXR (`build/motion/route-dxr.csv`) | 2.009 → 2.032 | +1.1% | 497.8 → 492.2 | 0.7635 → 0.7322 | 193.1 → 199.0 | 2/6 |
| Gameplay 1080p compute (`build/motion/route-1080.csv`) | 5.791 → 4.856 | −16.1% | 172.7 → 206.0 | 3.3894 → 2.2370 | 111.3 → 114.4 | 4/4 |
| Gameplay 1080p DXR (`build/motion/route-1080.csv`) | 5.162 → 3.973 | −23.0% | 198.9 → 251.7 | 2.1317 → 1.6360 | 186.7 → 199.3 | 3/4 |

Load and clocks varied on this shared laptop. The previous 720p compute build ranged from 2.624 to 15.773 ms in gameplay and the current build from 2.428 to 10.950 ms. At 1080p, DXR varied from 4.103 to 9.069 ms before and from 3.878 to 16.512 ms after. Only four pairs were measured at that resolution. The 23% DXR median difference is a result for these launches, with too much variability to predict a similar gain in play. FPS is uncapped throughput, independent of display refresh.

## Gameplay with presentation

This profile uses the same route with a real hidden flip swap chain and calls `Present(0,0)` after the HUD. GPU pass timestamps covered 114 of the 570 measured frames per launch. Frame time includes submission and GPU completion. The laptop display's VSync and scanout latency are outside this measurement.

| Workload and raw runs | Frame time (ms) | Frame change | FPS | Ray dispatches (ms) | Resident RAM (MiB) | Faster pairs |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Gameplay 720p compute (`build/motion/route-swap.csv`) | 3.045 → 2.645 | −13.1% | 328.4 → 378.1 | 2.0536 → 1.3757 | 163.7 → 163.9 | 3/3 |
| Gameplay 720p DXR (`build/motion/route-swap.csv`) | 2.031 → 2.028 | −0.1% | 492.3 → 493.0 | 0.8627 → 0.7519 | 246.2 → 246.7 | 2/3 |

**The 720p DXR frame rate was effectively flat with presentation.** Its ray dispatches fell from 0.863 to 0.752 ms in this series. World shading rose from 0.249 to 0.301 ms and CPU time in Present went from 0.285 to 0.293 ms. Compute shadow time fell from 1.016 to 0.378 ms. Indirect lighting and reflections still took about 1 ms. The two ray dispatches can overlap, so their combined time is more reliable than the split. Rays still accounted for 51% of sampled compute GPU time and 39% on DXR.

The speedup costs some memory. Median local GPU usage increased from 114.0 to 117.0 MiB for compute and from 143.4 to 144.9 MiB for DXR. Peak mapped upload pages rose from 4.06 to 4.31 MiB on compute and stayed at 4.06 MiB on DXR. Both returned to 0.375 MiB of upload pages in play. Peak resident process RAM increased by 2.5 MiB for compute and 5.0 MiB for DXR in this series. GPU and process memory are separate counters.

## Isolating the change in ray tracing

The GPU ran other workloads during testing. The archived diagnostic script (`build/motion/interleave.py`) loads the previous and current ray shaders into the same renderer. It switches between them every frame, while all other passes use the current code. Four runs reverse the starting order twice so both versions see each position on the route equally often. For each adjacent pair I calculated the percentage change in the GPU timestamps and took the median of those changes. Each individual pair contains two neighboring views. This is a measurement of the shader change within the same process, separate from the release comparisons above.

| 720p route | Ray time change | Faster ray pairs | Total GPU time change | Faster GPU pairs |
| --- | ---: | ---: | ---: | ---: |
| Compute | −27.46% | 1,036 / 1,140 | −15.31% | 1,008 / 1,140 |
| DXR | −1.88% | 926 / 1,140 | −0.74% | 844 / 1,140 |

In all four runs the per-frame timestamps (`build/motion/alternating.csv`) favored the new shaders at the median. Compute ray time fell by 27.0–28.0% per run and DXR ray time fell by 1.7–2.1%. The DXR improvement is small enough for clock changes and background activity to outweigh it in separate launches. Total GPU time here covers the shadow map through the HUD. CPU work, Present and startup are outside those timestamps.

## Image checks

The full-route check (`build/motion/verify_route.py`) added a blocking readback immediately after compositing and before the HUD to diagnostic copies of both builds. It compared SHA-256 digests of the entire 1280×720 RGBA8 buffer, including the 30 warmup frames. All 1,200 comparisons (`build/motion/pixel-hashes.csv`) matched the previous D3D12 renderer, 600 for compute and 600 for DXR. No pixels were masked. The readback builds were excluded from timing.

During development six compute frames differed. The triangle list originally bypassed the BVH slab test near grazing edges. The final index maps triangle IDs to leaves and checks the same bounding box on a hit. The six differences disappeared. The debug-layer tests (`build/motion/tests.txt`) check the mapping, 204,337 projected triangle samples, 576 visibility bounds against full triangle scans, fallback paths, resize, reload and presentation.

The separate PNG checks (`build/motion/quality.txt`) compare 13 selected frames, including a 1080p turn, the jump, the return path at golden hour and dusk, balanced mode at odd dimensions, the moving title and shadow maps. They ignore the live performance card in gameplay. These tests cover the specified town, views and hardware. They cannot establish pixel equality for every custom scene or device.

## What the camera did

The [input sequence](../include/za_benchmark.h) drives the normal third-person controls at 60 simulation ticks per second. It walks and sprints through Nagisa Town, jumps, strafes in both directions, backs up, and changes yaw and pitch throughout. The camera, animation, scene culling, lighting, post-processing and HUD all run as in play. The title test uses the original orbit.

Each process ran 600 frames, discarded 30 for warmup, and timed the next 570 including the final GPU drain. Timing excludes startup and image readback. The renderer ran uncapped with audio disabled. Full quality retained the original shadow and indirect grid sizes, both indirect samples, foliage transmission, animated character shadows, water and glass reflections and spatial denoisers. The harness rejected any backend fallback. All builds used the same 53 asset files.

Every measured gameplay view matrix changed. At 720p each route had camera checksum `cb7c7bd6`, 93,742 scene draws and 176,859,681 triangles across the 570 frames. The harness also compared each resolution's camera checksum and accumulated draws and triangles between runs. No profiled route frame used stationary history. This benchmark measures a specific camera path and workload. It excludes streaming, menu changes, conversations, audio, display scanout and interactive input latency.

## How it works

The sun is directional, so projecting a point along the light onto the ground gives the same coordinates everywhere on its shadow ray. [The scene builder](../src/za_sun_grid.c) projects the original static triangles once per lighting mood into a 256×256 grid centered on the projected spawn. Cells are half a metre wide. Expanded edges include nearby triangles at cell boundaries. Camera motion requires no grid updates.

- Compute reads a list of possible blockers and performs the original floating-point intersection test, including the foliage rule. Each cell has a packed offset and count. Only the triangle IDs use 16 bits. More than 254 candidates in a cell, more than 65,535 scene triangles or an index over 4 MiB route the affected lookups to the stackless BVH.
- DXR stores a height above every potential blocker, including foliage, and a lower bound from opaque triangles covering the entire expanded cell. A shadow ray above the first bound is clear. A ray below the second bound that reaches past the first is blocked. Uncertain rays use inline hardware traversal, capped just beyond the highest possible blocker. Indirect lighting and reflections continue to use native closest-hit queries.
- Missing buffers, a mismatched sun direction, low sun, out-of-range coordinates and excessive build work disable the shortcut where needed. The index is released with the ray scene. The town uses 2.98 MiB of GPU index data in compute or 1.50 MiB of GPU bounds in DXR. The CPU construction arrays are freed after staging the upload.
- The depth and normal prepass now sends fewer vertex outputs. Consecutive parts sharing a model transform update 12 root constants instead of 28. The draw order, mesh detail and output resolution are unchanged.

## Reproduce

Run from the project root using PowerShell. The title comparison uses the preserved D3D11 and D3D12 executables in `build/hybrid-baseline` and `build/motion-original`. For gameplay, `build/motion-legacy` and `build/motion-baseline` use the corresponding renderers recompiled with the same route input and counters. Each saved build loads its own assets, shaders and DXIL. The pre-change archive (`build/before-motion.zip`) preserves the previous D3D12 source and release.

```powershell
.\build.cmd
python tools\benchmark_rt.py --baseline build\hybrid-baseline --baseline build\motion-original --moving --resolution 720p --backend compute --pairs 6 --frames 600 --output build\rerun-title.csv
python tools\benchmark_rt.py --baseline build\motion-legacy --baseline build\motion-baseline --route --resolution 720p --backend compute --pairs 6 --frames 600 --output build\rerun-route-compute.csv
python tools\benchmark_rt.py --baseline build\motion-baseline --route --resolution 720p --backend dxr --pairs 6 --frames 600 --output build\rerun-route-dxr.csv
python tools\benchmark_rt.py --baseline build\motion-baseline --route --resolution 1080p --pairs 4 --frames 600 --output build\rerun-route-1080.csv
python tools\benchmark_rt.py --baseline build\motion-baseline --route --swap --resolution 720p --pairs 3 --frames 600 --output build\rerun-route-swap.csv
.\build.cmd test
python tools\compare_frames.py
```

With only the current build, `python tools\benchmark_rt.py --route --frames 600 --pairs 3` alternates compute and DXR at both resolutions. Add `--swap` for the hidden swap chain. See [performance and testing](PERFORMANCE.md) for all counters and [the earlier profile](DX12_PROFILE.md) for the previous fixed-view results.
