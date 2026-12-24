# Direct3D 12 performance on the RTX 3050 Laptop GPU

## Gameplay benchmark

The 720p compute regression is resolved in the benchmark view. The [migration benchmark](D3D12_MIGRATION.md) measured an 8.7% slowdown compared with D3D11. The new six-round comparison (`build/dx12-profile/compute-720.csv`) put the two saved releases much closer, with D3D11 at 2.810 ms and the original D3D12 build at 2.769 ms. **Optimized D3D12 took 1.803 ms**. It beat both saved renderers in all six rounds. The trace stage dropped by 59.1% versus the original D3D12 build.

All rows compare the **saved D3D12 release → optimized D3D12 release** at full quality. The values are medians across launches. Each launch measured 570 frames after 30 warmup frames in the initial Nagisa Town gameplay view. All builds used the NVIDIA GeForce RTX 3050 Laptop GPU and identical copies of 53 asset files. Each submitted 189 scene draws and 402,327 triangles in the final frame.

| Workload and raw runs | Frame time (ms) | Frame change | FPS | Ray dispatches (ms) | Resident RAM (MiB) | Faster pairs |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 720p compute (`build/dx12-profile/compute-720.csv`) | 2.769 → 1.803 | −34.9% | 361.5 → 554.8 | 1.1364 → 0.4648 | 122.7 → 112.4 | 6/6 |
| 1080p compute (`build/dx12-profile/compute-1080.csv`) | 3.601 → 2.400 | −33.4% | 277.7 → 416.7 | 1.5255 → 0.4645 | 122.4 → 111.3 | 3/3 |
| 720p DXR (`build/dx12-profile/dxr-combined.csv`) | 1.763 → 1.567 | −11.1% | 567.3 → 638.3 | 0.2804 → 0.2228 | 208.7 → 198.1 | 2/3 |
| 1080p DXR (`build/dx12-profile/dxr-combined.csv`) | 6.748 → 6.318 | −6.4% | 148.2 → 158.3 | 1.2697 → 1.3149 | 202.0 → 197.5 | 7/10 |

The laptop had other GPU activity and variable clocks. Compare builds within each row. The benchmarks ran uncapped offscreen. Each pair alternated launch order, with all six possible orders used for three-way comparisons. FPS and time are separate medians of the logged values, rounded after aggregation.

**DXR results varied.** The first three 1080p pairs (`build/dx12-profile/dxr-optimized.csv`) showed a slowdown from 5.129 to 7.904 ms. The next seven pairs (`build/dx12-profile/dxr-continuation.csv`) continued the launch order. The table includes all ten pairs. The original build ranged from 4.050 to 8.380 ms and the optimized build from 5.437 to 8.340 ms. Although end-to-end frame time fell in the median, the median 1080p ray dispatch interval increased. At 720p the release and detailed profiling series also disagreed. These measurements do not show a reliable DXR traversal improvement.

### Moving camera

The six-round title-camera test (`build/dx12-profile/compute-motion-extended.csv`) ran for 600 frames per launch with the same warmup and full 720p compute settings. The camera moves continuously. Its final frame submitted 173 scene draws and 400,143 triangles. A separate motion profile (`build/dx12-profile/after-profile-motion.txt`) recorded zero history checks in 180 measured frames.

| Renderer | Frame time (ms) | FPS | Trace (ms) | Resident RAM (MiB) |
| --- | ---: | ---: | ---: | ---: |
| D3D11 | 5.875 | 170.9 | 2.6374 | 118.9 |
| D3D12 before | 6.149 | 162.7 | 2.4261 | 122.4 |
| D3D12 optimized | 5.977 | 167.4 | 2.9327 | 113.1 |

The optimized renderer finished faster in five of six pairs against the saved D3D12 release, with a 2.8% reduction in median frame time. The median trace interval increased. D3D11 still won five pairs, with a 1.7% lower median frame time. The larger compute gain in the original gameplay benchmark depends on keeping the camera stationary.

## RAM and startup

The 720p profiles (`build/dx12-profile/pass-profile.csv`) give process peaks and private commit in addition to the working set at the end of each run. Each number is the median of four launches, in MiB.

| Metric | Compute before | Compute after | DXR before | DXR after |
| --- | ---: | ---: | ---: | ---: |
| Process peak working set | 153.0 | 119.9 | 209.4 | 198.6 |
| Process private commit | 216.0 | 214.2 | 324.1 | 320.0 |
| Local GPU memory | 97.2 | 100.5 | 129.6 | 129.6 |
| Nonlocal GPU memory | 28.8 | 28.4 | 40.7 | 40.1 |
| Peak upload pages | 16.00 | 4.06 | 16.00 | 4.06 |
| Upload pages after gameplay | 0.750 | 0.375 | 0.750 | 0.375 |

Resident RAM declined more than private commit. Compute uses about 3.3 MiB more local GPU memory at full 720p for ray guides and 7.4 MiB at 1080p. DXR skips that cache. The moving title screen still used 768 KiB of upload pages because of its UI.

Texture mapping and smaller staging batches reduced the peak at the cost of more time during loading. Median scene upload took 149 → 195 ms on compute and 139 → 187 ms on DXR. Device and shader initialization remained the largest startup cost at roughly three to four seconds.

## Where the frame goes

The 720p profiles (`build/dx12-profile/pass-profile.csv`) compare the original D3D12 renderer with instrumentation added against the optimized build. Each column gives the median of four per-run mean GPU times, in milliseconds. Each launch measured 570 frames, with 114 sampled by GPU timestamps. Percentages use each run’s own sampled GPU total before taking medians. Medians need not sum to the median frame time.

| GPU interval (ms) | Compute before | Compute after | DXR before | DXR after |
| --- | ---: | ---: | ---: | ---: |
| Shadow map | 0.161 | 0.121 | 0.067 | 0.125 |
| Depth and normals | 0.417 | 1.134 | 0.379 | 0.297 |
| Shadow rays, GI and reflections | 2.801 | 1.540 | 0.549 | 1.249 |
| Both filters | 0.182 | 0.142 | 0.215 | 0.137 |
| Sky | 0.085 | 0.076 | 0.079 | 0.077 |
| World color | 1.290 | 0.242 | 1.148 | 1.028 |
| Character color | 0.207 | 1.009 | 0.214 | 0.189 |
| Outlines | 0.225 | 0.092 | 0.152 | 0.087 |
| Petals | 0.001 | 0.001 | 0.001 | 0.001 |
| Bloom and composite | 0.683 | 0.210 | 0.557 | 0.325 |
| UI and final transition | 0.193 | 0.012 | 0.041 | 0.495 |

- **Compute.** The median share spent tracing in the gameplay view fell from 44% to 34%. The depth prepass and character shading intervals now stand out at 24% and 22%. Both grew in this series. With the camera moving, rays took 2.21 of 4.44 sampled GPU milliseconds in the motion profile.
- **DXR.** The largest remaining intervals were ray dispatches and world shading at 32% and 26%. The UI interval rose to 12%. The profiled frame median increased from 3.897 to 4.389 ms, with a slowdown in all four pairs. This differs from the 720p release benchmark. The timestamps include GPU scheduling gaps and adjacent work can overlap. They cannot isolate shader execution cost or establish a consistent native DXR speedup.
- **CPU.** The median wait to reuse a frame allocator fell from 5.37 to 3.64 ms for compute and rose from 2.66 to 3.41 ms for DXR. Recording commands excluding that wait took about 0.57 ms for both optimized paths. The CPU often catches up to in-flight GPU work. The frame queue remains three slots deep.
- **Presentation.** A separate hidden swap-chain DXR profile (`build/dx12-profile/profile-present-dxr.txt`) averaged 3.37 ms per frame, including 1.24 ms inside Present. It ended at 227.4 MiB resident RAM. Shadow maps with presentation (`build/dx12-profile/after-profile-swap.txt`) averaged 2.26 ms with 0.80 ms inside Present. These are single diagnostic runs, with DXGI overhead absent from the headless comparison.

## Image checks and validation

All seven captures (`build/dx12-profile/compare-frames.txt`) matched the saved release exactly in RGB outside the live performance card. A candidate shader merged the two shadow paths and introduced differences at 1080p on compute. Restoring separate foliage and opaque queries resolved them. The results here use the corrected shader. The two native DXR shader binaries were identical to the saved release. Resolution, filtering and the two indirect samples per traced pixel are unchanged.

D3D12 validation (`build/dx12-profile/tests.txt`) passed on the RTX 3050 and Intel UHD. The automated test compared 18 cached and freshly traced compute frames per configuration with no differing bytes, including shader reload, camera motion, resize and lighting changes. [Profiling instructions and test cases](PERFORMANCE.md) include all reproduction commands. For the full set of logs and CSVs, use the final benchmark folder (`build/dx12-profile/`). Earlier experimental runs are under `build/profile-development`.
