# ZeroAnimeEngine

A C11 game engine for Windows with Direct3D 12, native DXR 1.1 ray tracing and a compute fallback. The repository includes two playable scenes, the HLSL shaders and the tools that build the world.

![Nine views of Shiomi, from the palace market to Glass Quay](docs/media/asterfall.png)

## Build and play

Use Windows x64, an AVX2 CPU, a Direct3D 12 GPU, Visual Studio with the Desktop development with C++ workload and the Windows SDK. The SDK's `dxc.exe` is needed for native DXR. The included game assets are ready to use. Python and Blender are optional for playing.

From PowerShell, run

```powershell
git clone https://github.com/E91A/ZeroAnimeEngine.git
cd ZeroAnimeEngine
.\build.cmd
& '.\Play Shiomi.cmd'
```

If the build cannot find `vcvars64.bat`, set `VCVARS` in `build.cmd` to its installed location. To open the original Nagisa Town scene, run `& '.\Play ZeroAnime.cmd'`.

## Explore Shiomi

[Sound and music](docs/SOUND.md) — Eight original instrumental cues change with the time and place. Press **E** near a resident to hear their lines. Skip ahead with **E** or leave with **Esc**.

Walk from Starwater Bridge to the palace or cross the canal to Glass Quay. Press `M` for the city directory. To start at a doorway, open [Play Interiors.cmd](Play%20Interiors.cmd), type `001` for the bakery, `008` for a house or `035` for the palace and press `Enter`. Walk forward to enter.

[City guide](docs/ASTERFALL.md) · [Interior guide](docs/ASTERFALL_INTERIORS.md) · [All 519 addresses](docs/Building-directory.csv) · [Performance measurements](docs/FRAME_PACING.md)

![Shiomi interiors including the bakery, a house, the palace and the observatory](docs/media/interiors.png)

## Development

- [Rebuild Shiomi.cmd](Rebuild%20Shiomi.cmd) regenerates the city from the included assets with Python, NumPy and Pillow. The [builder guide](builder/README.md) covers Blender 5.2 and the external character models used only for a full asset rebuild.
- [Export Shiomi.cmd](Export%20Shiomi.cmd) exports the environment to glTF and optionally Blender.
- `.\build.cmd test` compiles and runs the native tests. To create a portable Windows ZIP, run `python -B builder/package_asterfall.py` after a release build.
- The [engine headers](include), [C implementation](src), [shaders](shaders) and [test suite](tests) are organized by subsystem. Build outputs, driver caches and historical benchmark recordings stay local.

## Rendering and benchmarks

The renderer requires Direct3D 12 with feature level 11_0 or higher. Each frame uses one direct queue for rasterization, ray tracing, denoising, post-processing, UI and presentation. Full ray tracing on the high-performance GPU is the default. The engine tries DXR 1.1 and falls back to the D3D12 compute tracer on hardware without DXR. Press `F3` to check for `RT DXR`, `RT CS` or `RT OFF`. On laptops this can use more battery. Use `--gpu system` to let Windows choose the adapter. If frame time is too high, try `--rt balanced` or switch to shadow maps with `F4`.

```powershell
& '.\Play ZeroAnime.cmd' --play --rt balanced
.\build\ZeroAnimeEngine.exe --benchmark --play --rt-backend dxr --frames 360
.\build\ZeroAnimeEngine.exe --benchmark --play --rt-backend compute --frames 360
.\build\ZeroAnimeEngine.exe --profile --play --rt-backend compute --frames 360
.\build\ZeroAnimeEngine.exe --profile-swap --route --rt-backend dxr --frames 600
python tools\benchmark_rt.py --scene assets/scenes/asterfall.zascene --arrival bridge --visit-route --display --pairs 1
python tools\benchmark_rt.py --route --resolution 720p --pairs 3 --frames 600
python tools\benchmark_rt.py --route --swap --resolution both --pairs 3 --frames 600
python tools\benchmark_rt.py --moving --resolution 720p --pairs 3 --frames 600
.\build.cmd test
```

The Windows SDK’s `dxc.exe` builds the two `build/dxr/*.v2.dxil` kernels. Keep them with the executable and matching HLSL. The [Windows packager](builder/package_asterfall.py) also includes precompiled Shader Model 5 stages. The default `build.cmd` prepares those stages after linking. Run `.\build\ZeroAnimeEngine.exe --bake-shaders` to refresh them independently. Missing stages compile on demand. Driver-specific pipeline libraries are created locally under `build/shader-cache`.

See [Shiomi gameplay measurements](docs/FRAME_PACING.md) for the latest RTX 3050 comparisons and [performance and testing](docs/PERFORMANCE.md) for benchmark options, counters and earlier measurements.

## CLI Flags

- `--headless` — hidden offscreen mode (implies `--no-sound`)
- `--gpu high|system` — prefer the high-performance adapter or use the system default
- `--rt-backend auto|dxr|compute` — choose the tracer independently of quality. Explicit benchmark requests fail if the requested backend did not run throughout the measurement.
- `--rt full|balanced|off` — full or reduced ray resolution, or shadow maps only
- `--benchmark` — uncapped headless run with fixed simulation steps and GPU completion checks (180 frames by default)
- `--route` — benchmark gameplay with scripted walking, sprinting, a jump, strafing and camera orbit. Use `--frames 600` for one complete input sequence.
- `--profile` — run a benchmark with GPU pass times, CPU timing, startup and memory counters
- `--profile-display` — replay in a visible, non-activating window with the HUD, VSync and muted sound. The benchmark exits at its frame limit.
- `--bake-shaders` — build the portable shader cache without opening a window. Run this command by itself.
- `--profile-swap` — profile a hidden DXGI swap chain, including time inside Present and the game thread’s wait for it. Use `--profile` for screenshots.
- `--no-ray-reuse` — trace every compute ray from scratch even at a fixed camera. DXR evaluates visibility independently each frame.
- `--width <px>` / `--height <px>` — backbuffer dimensions (default `1280x720`)
- `--mcp-port <port>` — enable loopback-only `127.0.0.1` playtest bridge
- `--scene <path>` — override scene file (`assets/scenes/nagisa_town.zascene`)
- `--arrival <name|number>` — start at a marker such as `bridge`, `market`, `quay`, `bakery` or `palace`, or at any Shiomi address from `001` to `519`.
- `--directory` — open the Shiomi building map on startup
- `--interior-route` — benchmark a walk in and out with `--arrival bakery` and `--frames 600`
- `--visit-route` — replay the 68-second continuous walk with `--arrival bridge`, or a 16-second visit with `--arrival bakery`, `house`, `palace` or `observatory`. Omit `--frames` to play the full sequence.
- `--view <name>` — open a named scene camera in Photo Mode using its authored lighting
- `--no-hud` — skip the UI, including the photo viewfinder, for clean renders
- `--mood <day|golden|dusk>` — initial lighting mood, overriding the camera default
- `--play` — skip title menu straight into exploration
- `--shot <path>` + `--frames <n>` — capture a PNG on frame `n` and exit
- `--no-sound` — disable audio output
- `--music 60 --ambience 80 --voices 100 --effects 75` — set individual volumes from 0 to 100. All default to 100.

## Controls

- `WASD` / `ZQSD` / Arrows — move (`Shift` run)
- Mouse drag / `Right Click` — orbit camera (`C` recenter, `Tab` free camera)
- `Space` — jump
- `E` — talk / advance dialogue / ride the lift (`R` and `F` change stops)
- `M` — open the city directory and choose a starting door or waypoint, `V` — toggle first person
- `1` / `2` / `3` — Day / Golden Hour / Twilight Dusk
- `F1` — controls card, `F2` — photo mode, `F3` — performance and process RAM
- In Photo Mode, left/right arrows choose a view, `C` restores orbit and `Enter` saves a PNG
- `F4` — toggle ray tracing, `F5` — reload shaders (run `build.cmd shaders` first after editing the native DXR shaders)
- `Esc` — title / close overlay

See `docs/FORMATS.md` for binary asset specs and `docs/MCP_PLAYTEST.md` for live playtest automation.
