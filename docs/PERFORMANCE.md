# Performance and testing

See [Asterfall gameplay on the RTX 3050](FRAME_PACING.md) for the latest results, frame comparisons and measurements. Earlier tests cover the [interiors release](INTERIOR_PERFORMANCE.md), [presented gameplay](LATENCY.md), [compute and the presentation thread](THROUGHPUT.md), [DXR foliage and presentation](PRESENTATION.md), the [moving camera](MOTION.md), [pipeline profile](DX12_PROFILE.md), [D3D12 migration](D3D12_MIGRATION.md) and [hybrid DXR](HYBRID_BASELINE.md).

## Choose a ray tracer

All rendering passes use a single Direct3D 12 device and direct queue. Select the static world tracer with `--rt-backend`.

| Backend | Behavior |
| --- | --- |
| `auto` (default) | Try native DXR 1.1 on the active GPU. If unavailable, use the D3D12 compute tracer. |
| `dxr` | Request native DXR. In normal play, fallback stays enabled. Benchmarks fail if any measured frame used another path. |
| `compute` | Run the D3D12 compute shader with a directional shadow index and stackless BVH. Skip DXR pipelines and acceleration structures. |

The default `--gpu high` asks DXGI for its high-performance adapter. If that device cannot start, the renderer tries the remaining adapters, then the WARP software renderer with shadow maps. Check the `[gfx] adapter` line to see the actual selection. `--gpu system` skips the preference and can save battery on hybrid laptops. A device without a usable ray tracer can still render shadow maps.

| Mode | Shadow rays at 1280×720 | Indirect light and reflections | Use |
| --- | --- | --- | --- |
| `--rt full` | 640×360 | 320×180 | Default, highest ray resolution |
| `--rt balanced` | 426×240 | 213×120 | Lower cost with softer details |
| `--rt off` | Shadow map | Disabled | Lowest ray tracing cost |

Both backends use the same static triangles, two indirect samples per traced pixel, foliage transmission, world shading, reflection masks and spatial denoising. Animated characters cast dynamic shadows through the shadow map. They are outside the static ray scene. `F4` switches RT off and back to the selected quality. Starting with RT off and pressing `F4` selects full quality. `F3` reports `RT DXR`, `RT CS` or `RT OFF` and process RAM.

## What changed

- **Moving camera.** For each lighting mood the renderer projects the static triangles along the sun direction. Compute checks the original triangles from a conservative per-cell list. DXR uses conservative upper and lower height bounds for opaque surfaces and foliage. A triangle that covers the whole cell can prove a solid block, or leaf transmission when no opaque blocker is reachable. Remaining rays use inline queries against the full scene. The [DXR grid](LATENCY.md#shadow-queries) handles 12.5 cm cells near spawn and retries with 50 cm cells for expensive projections. Outside the table, at unsupported heights or when the sun direction changes, the full tracer runs.
- **Compute rays.** Each complete 16×16 tile schedules nearby indirect rays with similar sampling angles together. A 256-byte permutation changes execution order while preserving pixel coordinates, samples and intersection order. Partial edge tiles keep their original order. At a fixed view the compute shader can reuse an existing raw output texel if its R32 depth and all four R16F normal and material channels match exactly. It stores 12 bytes per ray location. The cache uses 3.30 MiB of GPU storage at full 720p and 7.42 MiB at full 1080p. The first stable pair of views triggers allocation. After 120 intervening submissions during movement the renderer can release it once its last fence completes. A distinct null UAV remains bound during motion. Allocation is optional, capped at 8 MiB and disabled by `--no-ray-reuse`. DXR has no frame history.
- **Invalidation.** A change in the inverse view-projection matrix, eye, mood or sunlight bypasses the history. The first stable frame records fresh guides. Subsequent frames compare per pixel. Resize, scene upload, RT toggles and successful shader reloads invalidate the data. Time-dependent water reflections are always traced. Denoising still runs on every frame. `history_checks` counts frames eligible for comparisons. It cannot tell how many pixels matched.
- **Shared GPU work.** Foliage and opaque surfaces retain separate shadow queries. Combining them in development changed some shadow edges on the 1080p compute path. Depth-tested character, foliage and world color passes use early depth testing with depth writes disabled after the prepass. Alpha clipping is preserved. Glass, lamps and signs skip texture and lighting work whose results they replace. Transitions for the three ray textures are batched.
- **RAM.** Meshes, rigs and animation clips use read-only file mappings owned by their arenas. Upload completion releases the geometry views. Active animations retain their mappings until scene teardown. Arena rewinds unmap discarded files and a failed mapping falls back to a buffered read. The loader reads texture files through validated read-only mappings during BVH construction. It retains headers, releases the mappings and remaps one texture at a time for GPU upload. Staging targets 4 MiB per batch, allowing an oversized texture to upload by itself. Upload pages round up to 64 KiB. The renderer uploads bone matrices through the largest clamped index the mesh can fetch, including zero-weight influences. The HUD batches up to 192 quads at a time. Shader blobs are released before [unloading the delay-loaded compiler](https://learn.microsoft.com/en-us/cpp/build/reference/linker-support-for-delay-loaded-dlls?view=msvc-170). Reloading shaders loads it on demand.

## Reproduce the comparison

Use `--route` for moving gameplay, `--moving` for the title camera or omit both for the fixed gameplay view. The script's `--swap` option enables profiling and a hidden DXGI swap chain. A complete route takes 600 simulation ticks. The harness verifies that every measured view matrix changed and compares the camera checksum and accumulated draw and triangle counts across runs.

```powershell
python tools\benchmark_rt.py --route --resolution 720p --pairs 3 --frames 600 --output build\rerun-route.csv
python tools\benchmark_rt.py --route --swap --resolution both --baseline build\latency-baseline --pairs 3 --frames 600 --output build\rerun-swap.csv
```

See [the gameplay results](LATENCY.md) for matching saved builds and commands.

### Earlier comparisons

Run from the project root in PowerShell. These commands create new CSVs. The saved directories contain their own shaders, DXIL and assets. `hybrid-baseline` is the old D3D11 renderer, `d3d12-baseline` is the unmodified D3D12 release and `d3d12-instrumented` contains that same renderer with profiling added. Only instrumented builds support `--profile`.

```powershell
.\build.cmd
python tools\benchmark_rt.py --baseline build\hybrid-baseline --baseline build\d3d12-baseline --backend compute --resolution 720p --pairs 6 --frames 600 --output build\rerun-compute-720.csv
python tools\benchmark_rt.py --baseline build\d3d12-baseline --backend compute --resolution 1080p --pairs 3 --frames 600 --output build\rerun-compute-1080.csv
python tools\benchmark_rt.py --baseline build\d3d12-baseline --backend dxr --resolution 720p --pairs 3 --frames 600 --output build\rerun-dxr-720.csv
python tools\benchmark_rt.py --baseline build\d3d12-baseline --backend dxr --resolution 1080p --pairs 10 --frames 600 --output build\rerun-dxr-1080.csv
python tools\benchmark_rt.py --baseline build\hybrid-baseline --baseline build\d3d12-baseline --backend compute --moving --resolution 720p --pairs 6 --frames 600 --output build\rerun-compute-motion-extended.csv
python tools\benchmark_rt.py --baseline build\d3d12-instrumented --profile --resolution 720p --pairs 4 --frames 600 --output build\rerun-pass-profile.csv
```

With no `--baseline`, the script compares compute and DXR on the current release. It uses only Python's standard library. Two-way comparisons alternate order. Three-way comparisons rotate through all six permutations. Use `--start-pair` to continue the launch order in a separate CSV. The script checks rendering API, adapter, dimensions, quality, actual backend, frame counts, final scene draws and triangles. If a requested backend falls back during measurement the engine returns failure. Historical sources and executables are saved in `build/before-d3d12.zip` and `build/before-d3d12-profile.zip`. Restore into separate directories with the matching assets.

### Reading a profile

```powershell
.\build\ZeroAnimeEngine.exe --profile --play --rt-backend compute --frames 360
.\build\ZeroAnimeEngine.exe --profile --play --rt-backend compute --no-ray-reuse --frames 360
.\build\ZeroAnimeEngine.exe --profile --rt-backend compute --frames 360
.\build\ZeroAnimeEngine.exe --profile-swap --route --rt-backend dxr --frames 600
.\build\ZeroAnimeEngine.exe --profile-swap --play --rt off --frames 120
```

- `--benchmark` renders uncapped offscreen, without audio, using a fixed 1/60 s simulation step. Warmup takes a quarter of the frames up to 30. The CPU waits for GPU completion at the two measurement boundaries. Mean frame time includes the final drain. Startup, warmup and PNG capture are separate. Omitting both `--play` and `--route` exercises the moving title camera.
- `--profile` adds [GPU timestamps](https://learn.microsoft.com/en-us/windows/win32/direct3d12/timing) at pass boundaries on up to 128 evenly spaced frames. The renderer resolves them on the existing list and reads them once after completion. Normal benchmarks sample only the two endpoints of the tracing stage. `trace_stage` includes the shadow and indirect dispatches and excludes denoising. In D3D12 DXR it also appears as `dxr_dispatch`. Adjacent GPU work can overlap and timestamp samples include scheduling noise. Read the two ray passes together. A sample near zero for the second pass does not mean the dispatch was skipped.
- `[startup]` separates device setup, the remaining scene wait, concurrent shader and upload work, ray setup and game/UI initialization. `[preload]` and `[pipelines]` show work that can overlap those intervals. `[first]` includes the first GPU frame and presentation join, measured once before timed frames begin.
- `[cpu]` covers update, animation and culling, recording, UI and submission. `slot_wait` is part of `record_incl_wait`. It measures the CPU waiting for a frame slot to become available. `present` measures the DXGI call on whichever thread runs it. With `async_flip=1`, `submit_incl_present` measures list submission and dispatch to the worker. `flip_wait` measures time the game thread waits to acquire the next backbuffer or finish the last flip. It is normally inside `record_incl_wait`, with the last wait in the final drain. On the inline path, `present` is inside `submit_incl_present`. The CPU intervals overlap GPU work. In the CSVs `cpu_ui_ms` and `ui_ms` distinguish CPU and GPU UI time.
- `--profile-display` uses a visible, non-activating VSync window and muted audio. `[cadence]` records submission intervals including the pre-input display wait, OS scheduling and input processing. `[pacing]` covers game update through submission. `[display]` reports refresh statistics when DXGI supplies them. The wall-clock intervals, the display counters and the concurrent worker times overlap.
- `--profile-swap` uses a hidden window with a real flip swap chain and calls Present with sync interval zero. The `presents` counter must match the measured frame count. Actual monitor scanout and interactive VSync latency are outside this test. Use `--profile` with `--shot` for screenshots.
- `working_set` and `peak_ws_kib` describe resident process RAM at completion and the high-water mark since launch. `private_kib` measures private commit. `arena` covers main arena allocations including mapping records. File-backed data contributes to the working set when resident. `history_kib` reports the compute history allocation at the end of the run. `upload_kib` and `peak_upload_kib` cover mapped upload pages. `local_kib` and `nonlocal_kib` come from [DXGI per-process memory accounting](https://learn.microsoft.com/en-us/windows/win32/api/dxgi1_4/nf-dxgi1_4-idxgiadapter3-queryvideomemoryinfo) when available. They are separate measurements and should not be added to the process working set.

## Frame and resource lifetime

- `za_gpu12.c` owns the device, direct queue, command list, one fence, three frame allocators, descriptor heaps and the two-buffer flip swap chain. A normal frame records one list. For a swap chain, a worker calls Present and then signals the queue fence. The game thread can run simulation and record offscreen commands in the meantime. It joins the pending flip before querying the next backbuffer, submitting a list or draining the queue. The original inline path is available if worker startup fails. Reusing an allocator waits only if its earlier work is still in flight. Resize, reload, capture and shutdown drain outstanding work. See Microsoft’s [fence-based resource management](https://learn.microsoft.com/en-us/windows/win32/direct3d12/fence-based-resource-management).
- `za_renderer_d3d12.c` records shadow maps, the depth and normal prepass, tracing, denoising, sky, the shaded scene and outlines, petals, bloom and compositing. `za_ui.c` adds the HUD to the same list and reuses the composite pass’s backbuffer, viewport and scissor. A new list binds the output again. The common root signature uses nine descriptor tables. The ray outputs, world data and guides each bind as a range. HDR stays bound from extraction through final compositing. The first part of a model sets 28 root constants. Later parts sharing its transform update only the last 12. Frame constants, character transforms, poses and UI vertices use persistently mapped pages owned by each frame slot.
- `za_targets.c` tracks [resource states](https://learn.microsoft.com/en-us/windows/win32/direct3d12/using-resource-barriers-to-synchronize-resource-states-in-direct3d-12) and emits transitions between writers and readers. There is one set of offscreen scene textures for the ordered queue. Three bloom textures used across five passes share a heap with the earlier shadow depth map. Aliasing barriers and a depth clear or color discard separate their lifetimes. If the driver rejects placement, the renderer uses separate resources. Captures allocate a readback buffer on demand and respect the padded row pitch.
- `za_gpu_scene.c` uploads mesh data to default heaps, packs eligible indices into 16 bits and generates mipmaps on the GPU. Uploads run in batches so staging memory can be released during loading. Call `za_scene_finish_upload` after upload to release the CPU asset arena. Skeletons, animation clips, gameplay data and the CPU BVH remain valid.
- `za_dxr.c` builds one static BLAS with opaque and foliage ranges, one TLAS instance and matching material data. The fallback uses structured buffers with the same CPU triangles and stackless BVH nodes. Only the selected geometry representation resides on the GPU. Switching RT off releases ray textures and GPU geometry for tracing. The pipelines stay loaded.
- `za_shaders.c` creates 35 graphics pipelines and four general compute pipelines from 44 Shader Model 5 stages, plus two DXR compute pipelines on compatible hardware. `za_shader_cache.c` checks expanded HLSL, entry point, target and compiler flags before reusing portable bytecode. `za_pso_cache.c` manages adapter-specific pipeline libraries.

## Build and reload shaders

The Windows SDK's DXC compiler builds the two Shader Model 6.5 entries in `shaders/rt_trace.hlsl`. Ship `dxr/*.v2.dxil` next to the executable along with the HLSL sources. The version suffix identifies the compact DXR hit layout. Rebuild both DXIL files with this version to use the current frame constants and the four packed height bounds in each `uint2` sun cell at `t11`. Run `build.cmd shaders` after editing shared HLSL or the DXR code, then press `F5` to reload. A failed reload keeps the last working shader set. Missing DXIL at startup selects the compute path.

Run `python -B tools/check_shader_cache.py --backend dxr` after building Asterfall to exercise cache recovery and the missing-DXIL fallback. Use `--backend compute` on systems without native ray tracing.

## Image and renderer checks

The route verification (`build/latency/verify_route.py`) compares all 600 RGBA frames per backend and resolution, including the HUD. Both diagnostic builds feed identical FPS, frame time and memory values to the statistics label. Its blocking readbacks run separately from the benchmark. The capture comparisons (`build/latency/quality.txt`) check 8-bit RGB output against the previous D3D12 renderer in `build/latency-baseline`. The gameplay comparison masks only the 620×72 rectangle in the top right containing the live FPS, frame time and RAM card. The moving title and shadow-map cases compare every pixel. The test checks these fixed frames, so it cannot establish equality for every possible view.

| Case | Size | Frame |
| --- | ---: | ---: |
| Route jump, full compute and DXR | 1280×720 | 126 |
| Route turn, full compute and DXR | 1920×1080 | 264 |
| Route return, balanced compute at golden hour and DXR at dusk | 903×507 | 452 |
| Day, full compute | 1280×720 | 360 |
| Moving title, full compute | 1280×720 | 51 |
| Golden hour, full DXR | 1280×720 | 120 |
| Dusk, balanced compute | 903×507 | 81 |
| Title with shadow maps | 1280×720 | 30 |
| Day, full compute | 1920×1080 | 96 |
| Day, full DXR | 1920×1080 | 96 |

Run the image comparisons with Python and Pillow installed. Pass case names such as `compute1080` or `moving` to run a subset. The C tests compare matched compute frames with and without ray reuse before drawing any UI. They compare every RGBA byte over 18 frames with animated geometry, changes to the light and camera, shader reload, an RT toggle and a resize. The C tests also compare sun bounds against triangle scans and check projected triangle corners and centroids against their lists. The validation log (`build/latency/tests.txt`) includes the RTX 3050 and Intel UHD runs.

```powershell
python tools\compare_frames.py --baseline build\latency-baseline
.\build.cmd test
.\build\ZeroAnimeTests.exe --rt-backend dxr
.\build\ZeroAnimeTests.exe --rt-backend dxr --rt balanced
.\build\ZeroAnimeTests.exe --rt-backend compute
.\build\ZeroAnimeTests.exe --rt-backend compute --rt balanced
.\build\ZeroAnimeTests.exe --gpu system --rt balanced
.\build\ZeroAnimeTests.exe --gpu system --rt-backend compute --rt balanced
```

The explicit DXR tests require a compatible adapter. They render the same moving scene with DXR and compute before the HUD, checking RGB differences at 640×360, 647×363 and 503×277. The tests use the town assets and a Direct3D 12 GPU. Test and debug builds request the D3D12 debug layer when installed. Error and corruption messages fail GPU completion checks. The tests compare 512 CPU BVH ray queries against a full triangle scan, check arena growth and upload cleanup, and exercise shader reload, movement, UI, RT toggles, odd dimensions and pixel readback. A hidden DXGI window checks one queue submission per steady frame across several allocator and backbuffer cycles. It exercises sync intervals zero and one, verifies that resize waits for the last flip and writes `build/test-swap.png`.
