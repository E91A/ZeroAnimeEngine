# DXR gameplay latency and memory

On the RTX 3050 Laptop GPU the new DXR build rendered the 1080p route faster in seven of eight paired comparisons. **Median paired frame time fell 6.4%, tracing time fell 27.7% and CPU frame-slot wait fell 9.1%.** The median 720p DXR frame improved 2.9% across pairs. All 2,400 full-frame RGBA checks matched the previous release, including the HUD with fixed live statistics.

## Full-quality gameplay with presentation

Each arrow goes from the saved release to the optimized release. Links in the table open the individual launches. There were 64 launches and 36,480 measured gameplay frames.

| Gameplay and raw runs | Frame time (ms) | FPS | Paired time change | Faster pairs | Ray time (ms) | Resident RAM (MiB) |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 720p compute (`build/latency/swap-720-all.csv`) | 1.662 → 1.608 | 601.9 → 623.4 | +0.02% | 4/8 | 0.7585 → 0.7315 | 165.7 → 166.3 |
| 720p DXR (`build/latency/swap-720-all.csv`) | 1.150 → 1.057 | 869.6 → 947.1 | −2.9% | 6/8 | 0.2477 → 0.1728 | 249.2 → 251.0 |
| 1080p compute (`build/latency/swap-1080-all.csv`) | 3.109 → 3.150 | 322.0 → 317.5 | −0.4% | 4/8 | 1.4758 → 1.4608 | 171.0 → 173.0 |
| 1080p DXR (`build/latency/swap-1080-all.csv`) | 2.245 → 2.103 | 445.6 → 475.7 | −6.4% | 7/8 | 0.5713 → 0.4167 | 258.3 → 257.9 |

The 1080p baseline ranged from 2.162 to 10.131 ms on DXR across launches. At 720p two DXR pairs were substantially slower despite six wins. The compute path split its comparisons evenly at both resolutions. Compute’s 1080p standalone median increased by 1.3% while its paired frame-time change was −0.4%. This sample shows no consistent speed change for compute. A separate [same-process test](#isolating-1080p-dxr) isolates the effect of the new DXR shadow path.

### Where the main thread waited

| Workload | Main thread waiting on flip (ms) | DXGI call (ms) | Frame-slot wait (ms) | Submit + flip wait (ms) |
| --- | ---: | ---: | ---: | ---: |
| 720p compute | 0.014 → 0.015 | 0.339 → 0.306 | 1.180 → 1.133 | 0.136 → 0.134 |
| 720p DXR | 0.005 → 0.008 | 0.301 → 0.305 | 0.753 → 0.675 | 0.104 → 0.109 |
| 1080p compute | 0.004 → 0.011 | 0.466 → 0.492 | 2.529 → 2.514 | 0.149 → 0.193 |
| 1080p DXR | 0.004 → 0.009 | 0.474 → 0.489 | 1.751 → 1.595 | 0.134 → 0.130 |

The 1080p DXR frame-slot wait fell in seven pairs. At 720p it fell in five, with a paired median of −1.7%. The API column is time spent calling DXGI on the presentation thread. The other wait columns track the game thread. The CPU and GPU timelines overlap.

### Memory per process

| Workload | Resident (MiB) | Peak resident (MiB) | Private commit (MiB) | Local GPU (MiB) |
| --- | ---: | ---: | ---: | ---: |
| 720p compute | 165.7 → 166.3 | 175.3 → 175.2 | 282.1 → 280.0 | 113.7 → 111.2 |
| 720p DXR | 249.2 → 251.0 | 263.5 → 262.9 | 380.8 → 381.7 | 145.7 → 142.4 |
| 1080p compute | 171.0 → 173.0 | 181.7 → 183.5 | 309.0 → 309.4 | 163.2 → 157.2 |
| 1080p DXR | 258.3 → 257.9 | 271.7 → 270.9 | 421.9 → 413.4 | 195.3 → 188.4 |

At 1080p DXR private commit dropped by 8.5 MiB and local GPU usage by 6.8 MiB. The working set fell by only 0.4 MiB. At 720p DXR peak resident memory fell by 0.6 MiB, but final resident memory increased by 1.8 MiB and private commit increased by 0.9 MiB. The explicit upload allocation fell from 384 to 192 KiB in all 32 paired comparisons. Smaller engine allocations did not consistently lower process residency.

## How to read the comparison

Both builds use the RTX 3050 Laptop GPU, the same assets, full trace quality and a hidden DXGI flip-discard window with `Present(0,0)`. The [input replay](../include/za_benchmark.h) drives the normal third-person controls through walking, sprinting, a jump, strafing and reversing the camera orbit. Gameplay simulation uses a fixed 60 Hz step. Rendering runs uncapped and includes animation, culling, the UI, presentation and the final queue drain. These are presented gameplay throughput measurements. A visible, composited or VSync-limited window can have different pacing. The test does not measure input-to-display latency.

The saved release (`build/latency-baseline/ZeroAnimeEngine.exe`) is the build from the [previous profile](THROUGHPUT.md). The archive (`build/before-latency.zip`) preserves its sources. The run index (`build/latency/README.md`) identifies release files and experimental data. Round one (`build/latency/rounds.py`) and round two (`build/latency/additional.py`) alternate build order and rotate backend and resolution. Each row above compares eight launches per build. Every launch runs 600 frames, discards 30 warmup frames and records 570 moving frames and 570 presents. All runs reproduced camera signature `cb7c7bd6`, 93,742 scene draws, 176,859,681 triangles, 114 GPU profiles and no history checks. No samples were removed for speed or temperature.

Frame times and FPS are separate medians of the per-launch means and throughput. Paired change takes the median of `100 × (new / old − 1)` within each adjacent pair. The two statistics can disagree when the distributions overlap. Negative time changes are faster. GPU pass timestamps are sampled on the GPU timeline and can include scheduling delays. Frame-slot wait is CPU time blocked before a frame allocator and its upload pages are safe to reuse. The worker's DXGI time overlaps other work.

## Isolating 1080p DXR

The [previous comparison](THROUGHPUT.md) showed a 2.6% increase in median frame time after asynchronous presentation. Two fresh replication pairs (`build/latency/replicate.csv`) against the earlier synchronous build went the other way. The standalone launch medians were 2.364 ms synchronous and 2.114 ms asynchronous. The measurements do not establish that the presentation thread caused the earlier regression. The blocking time moved between Present and frame-slot reuse, so both need to be measured with the final frame drain included.

To separate the new shadow algorithm from those fluctuations, two diagnostic builds kept the new renderer and presentation settings constant. Each had both shaders and their matching grid buffers resident. Both sets of runs used opposite starting phases on the same route. They are excluded from release FPS and memory figures.

| 1080p DXR measurement | Median paired change | Pairs improved |
| --- | ---: | ---: |
| Shadow dispatch | −35.9% | 1,009 / 1,140 |
| Shadow, GI and reflection dispatches together | −23.5% | 913 / 1,140 |
| Full GPU frame including the HUD | −6.1% | 773 / 1,140 |
| End-to-end frame in 15-frame windows | −7.4% | 52 / 76 |
| CPU wait for a frame slot in those windows | −5.7% | 47 / 76 |

- The per-frame diagnostic (`build/latency/alternating_final.py`) switched the DXR code and grid on every frame. GPU timestamps (`build/latency/alternating-final.csv`) cover 2,280 frames. Each camera pose ran twice with each variant.
- The window diagnostic (`build/latency/ray_windows.py`) switched every 15 frames and drained the queue at each boundary, keeping the previous variant's work out of the next window. The 152 windows (`build/latency/ray-windows.csv`) include the drain in elapsed time. The old and new window medians were 5.772 and 5.253 ms per frame. Median slot waits were 2.951 and 2.432 ms. The table shows medians of individual pair changes, which differ from percentage changes of these two medians.

These tests isolate the DXR change at 1080p. A normal run also includes changes to memory placement and upload sizes, concurrent desktop work, and variation in GPU clocks and scheduling.

The 720p timestamp run (`build/latency/alternating-final-720.csv`) showed the same direction, with shadow time down 35.0%, total tracing down 24.3% and GPU frame time down 5.25%. In the 720p windows (`build/latency/ray-windows-720.csv`), frame time fell 3.1% and slot wait fell 4.6% across pairs.

## Shadow queries

At 1080p the previous release spent a median 0.406 ms on shadow rays versus 0.165 ms on GI and reflections. The new shadow dispatch took 0.249 ms, with GI and reflections at 0.168 ms. The old DXR fast path used each triangle’s highest and lowest vertices as bounds in every cell it touched. A long sloped face could keep almost every ray under its maximum even where a blocker was impossible. This caused unnecessary work in the inline queries, including the opaque-only retry after hitting foliage.

[The grid builder](../src/za_sun_grid.c) now evaluates the triangle plane at the cell center and uses its projected slopes to bound the height over the entire expanded cell. It intersects that interval with the triangle's own padded height range. A 1 cm guard on each side and a 5 mm vertical pad protect edge cases. Only a triangle whose three edges enclose the expanded cell can supply a lower bound. Degenerate projections cannot prove coverage.

The DXR grid uses the same 256×256 cells at a higher density around player spawn. Its usual footprint is 32×32 m. When projection work exceeds the budget, the builder tries the original 128×128 m footprint. Compute retains its separate 50 cm triangle lists. A changed sun direction, failed build, out-of-range height or position outside the grid takes the ordinary ray path. Long trips away from spawn may see smaller gains.

Each DXR cell now fits four unsigned 16-bit heights into two words. Upward rounding preserves upper bounds for all blockers and opaque blockers. Downward rounding preserves lower bounds for fully covering opaque and foliage triangles. Zero means no coverage. [The shader](../shaders/rt_trace.hlsl) can return leaf transmission directly if a ray crosses a guaranteed foliage layer above every possible opaque blocker. Ambiguous rays still trace the original geometry. Ray origins, sample counts, reflections, depth and normal precision, shadow resolution and denoising stay the same. Rebuild and ship both DXIL files with this executable because the `t11` buffer layout changed.

## Memory

A separate memory trace (`build/latency/ram-trace.txt`) recorded the first DXR driver call before building the acceleration structures. The process working set rose from 153.9 to 226.8 MiB at that point. The bottom-level structure itself needed 1,330,048 bytes and the top level 2,048 bytes. That initial rise helps explain why native DXR still uses substantially more resident memory than compute on this laptop. The changes below target engine allocations.

- [DXR staging](../src/za_dxr.c) builds one 512 KiB table at a time in CPU memory and writes each mood to mapped upload memory. The old CPU allocation was 2.25 MiB. The three uploaded tables total 1.50 MiB, down from 2.25 MiB.
- [Frame targets](../src/za_targets.c) use the driver’s allocation sizes and alignments to place the three bloom levels next to each other on the same heap as the 2048² dynamic shadow map. World shading finishes reading shadows before bloom starts. Aliasing barriers and a depth clear or color discard separate uses. The renderer retains committed targets as a fallback.
- [Rig upload](../src/za_gpu_scene.c) records the largest matrix index that the skinning shader can fetch, including zero-weight influences, clamped to the shader limit. Draws copy only through that index. The [HUD](../src/za_ui.c) keeps the original vertex data and index order. Its 192-quad batch and the active poses fit in one 64 KiB upload page per frame on this route. Longer menus can flush and continue in another batch.

Private commit, working set, peak working set and per-process DXGI local usage track different resources. They overlap and should be read separately.

## Frame slots

The CPU still waits for the GPU to finish using an allocator and its upload pages before resetting them. The queue retains three frame slots, two swap-chain buffers, one submission per frame and one presentation worker. A presented frame's fence follows its DXGI present. Reducing the GPU work on the critical path leaves the allocator free sooner when the GPU is the limiting factor.

Two scheduling experiments ran in separate builds with alternating 15-frame windows on the 1080p DXR route. Signaling before Present (`build/latency/fence-pilot.csv`) increased paired frame time by 1.9% across 114 pairs. Registering the next fence notification early (`build/latency/prearm.csv`) increased frame time by 2.8% and slot wait by 4.1% across 76 pairs. Both experiments were dropped.

## Validation

- Every one of 2,400 full RGBA comparisons (`build/latency/pixel-hashes.csv`) matched the saved build. The comparison harness (`build/latency/verify_route.py`) built two diagnostic executables, checked their DXIL against each corresponding release and compared SHA-256 digests after the HUD for both resolutions and both tracers. It included warmup, fixed only the live statistics values to identical numbers and masked no pixels. These blocking readbacks run separately from timed gameplay.
- A trial that instanced the UI quads changed antialiasing at some text edges. The shipped code keeps the original HUD shader, vertex layout and drawing order. The [final memory optimization](../src/za_renderer_d3d12.c) uploads smaller bone palettes and batches the HUD into the remaining page space.
- Thirteen fixed captures (`build/latency/quality.txt`) also matched in RGB, covering other lighting moods, balanced mode, odd image sizes, the title and RT off. These gameplay PNG checks mask the dynamic statistics panel.
- Six D3D12 validation runs (`build/latency/tests.txt`) cover auto, full and balanced compute and DXR on the RTX 3050 and balanced compute on Intel UHD. The tests exercise resize, reload, toggles, moving and stationary views, readback, slope bounds, foliage, packed height limits and the coarse-grid retry. A run without the DXIL files (`build/latency/fallback.txt`) selected compute on the NVIDIA GPU and completed all 90 measured presents.
- These checks cover the tested paths and hardware. They cannot establish equality for every custom scene or graphics driver.

## Reproduce

Run from the project root in PowerShell. The diagnostic scripts build temporary copies. The benchmark scripts overwrite the linked CSVs. The capture script uses Pillow.

```powershell
.\build.cmd
python -B build\latency\rounds.py
python -B build\latency\additional.py
python -B build\latency\alternating_final.py
python -B build\latency\ray_windows.py
python -B build\latency\alternating_final.py --height 720
python -B build\latency\ray_windows.py --height 720
python -B build\latency\verify_route.py
python -B tools\compare_frames.py --baseline build\latency-baseline
.\build.cmd test
```

[Performance and testing](PERFORMANCE.md) explains the counters and validation commands. For a fresh two-build comparison that preserves the saved results, run `python -B tools\benchmark_rt.py --route --swap --resolution both --frames 600 --pairs 8 --baseline build\latency-baseline --output build\rerun-latency.csv`.
