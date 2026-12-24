# Asterfall

[Explore all 519 buildings](ASTERFALL_INTERIORS.md) · [Play the city](../Play%20Asterfall.cmd) · [Build and export](#run-or-rebuild)

![Asterfall's palace, market, station and canal](media/asterfall.png)

## A walk through the city

Choose **Building directory** or press `M` on the title screen. Type a number, select an address from the list or click a roof. Start at the door and walk straight in. See the [interior guide](ASTERFALL_INTERIORS.md) for a bakery visit, a climb to a sleeping loft, the royal hall and an observatory lift ride.

Choose **Explore Asterfall** to start on Starwater Bridge and retrace the uncut walk to the palace. Walk north between the blue standards, past the flower cart at Star Books and the market stalls. Climb the Astral Steps and go under the clock arch to reach the fountain on Crown Terrace. Look back through the arch to see the shops descending toward the canal.

Choose **Market at Sunset** for warm light across the storefronts. Walk down Bell Lane or Orchard Lane to take a quieter bridge across the water. Three stone crossings join the districts.

Choose **Glass Quay at Dusk** to face the luminous ring. Walk through it and follow the boulevard under the elevated train to Meridian Station. The ring frames the station clock and the observatory. You can also reach this side by turning around at the initial spawn.

One continuous scene connects the old town, the palace, both banks of the canal, the hillside housing and the high-rises. Every numbered building has a furnished interior. The ring is a walk-through landmark. The railway and airships are moving scenery. Ten residents walk their routes and stop to talk. Three more live near landmarks, and 51 attendants work inside.

| Control | Action |
| --- | --- |
| WASD, ZQSD or arrows | Walk |
| Shift / Space | Run / jump |
| Mouse drag / wheel / C | Orbit / zoom / recenter |
| M | Select a starting address at the title or track a door while exploring |
| V | Switch between the orbit camera and first person |
| E | Talk, advance a conversation or use a lift |
| R / F | Cycle stops in the lift |
| 1 / 2 / 3 | Day / golden hour / dusk |
| F2 | Enter or exit Photo Mode |
| Left or right in Photo Mode | Switch to a scenic camera and its lighting |
| Enter in Photo Mode | Save the scene without UI to `build/Photo-*.png` |
| C in Photo Mode | Return to the player orbit |
| Tab | Free camera |
| F1 / F3 / F4 | Help / performance / toggle ray tracing |
| Esc | Close a panel or return to the title menu |

Use Photo Mode to visit the market, canal, station and aerial map.

## Visual references

- The [capital artwork in Cubed3’s Black Clover review](https://www.cubed3.com/features/anime-reviews/black-clover-season-one-part-2) suggested the layers of brightly tiled roofs and the taller conical spires. Asterfall’s own silhouette builds toward a gold astronomical dial. The gatehouse, palace and clock line up from the center of the bridge.
- In [Cartoon Brew’s interview with the Solo Leveling team](https://www.cartoonbrew.com/anime/from-light-novel-to-anime-sensation-solo-leveling-producer-and-action-director-discuss-the-breakout-hit-242140.html), the action director discusses staging scenes around the urban background. [Crunchyroll’s episode recap](https://www.crunchyroll.com/news/features/2024/1/23/solo-leveling-episode-3-recap) describes gates as part of daily life. Glass Quay places its glowing ring between ordinary businesses, crosswalks, a taxi and a passing train.
- The [Violet Evergarden art team’s discussion of world building](https://tv.violet-evergarden.jp/special/worldtour/) informed the attention to street-level life. Shop lettering, striped awnings, lamp brackets, flower boxes, benches and moored boats give the two banks a human scale.

The street plan, skyline, meshes, painted motifs and star emblem were created for this city. The game, exchange model and film use original environment art. The walkthrough uses an original instrumental score. Gameplay retains the engine’s existing ambient sound.

## Run or rebuild

The [portable build](../builder/package_asterfall.py) needs Windows x64, AVX2 and Direct3D 12. Extract the entire folder and open `Play Asterfall.cmd`. The app chooses DXR on supported hardware and uses the compute tracer as a fallback.

In the engine workspace, the original launcher and the executable with no arguments open Nagisa Town. The city has a separate launcher. The commands below run from the project root in PowerShell.

```powershell
& '.\Play Asterfall.cmd'
& '.\Play Asterfall.cmd' --play --width 1920 --height 1080
& '.\Play Asterfall.cmd' --arrival quay
& '.\Play Asterfall.cmd' --view gate
.\build\ZeroAnimeEngine.exe --scene assets/scenes/asterfall.zascene --view canal --mood golden --no-hud --width 1920 --height 1080 --benchmark --frames 60 --shot build/canal.png
```

Photo Mode cycles through 89 views, including `citadel`, `harbor`, `market`, `gate`, `skyline`, `heights`, `bakery`, `bedroom`, `throne`, `recording`, `lookout` and `map`. The 24 `arrival_*` markers are separate. Use `--arrival bridge`, `--arrival market` or `--arrival quay` for the three outdoor starts. For other doorways, use a name or number from the [directory](Building-directory.csv). An explicit `--mood` overrides lighting. The `--route` benchmark controls its own camera.

### Source and exchange files

- [build_asterfall.py](../builder/build_asterfall.py) assembles the street plan, collision volumes, arrival markers, camera angles, dialogue and walking paths. The district modules cover the [palace and market](../builder/asterfall_old_town.py), [canal](../builder/asterfall_canal.py), [shop details](../builder/asterfall_crafts.py), [Glass Quay](../builder/asterfall_quay.py), [street furniture and transit](../builder/asterfall_transport.py) and [hills and high-rises](../builder/asterfall_scenery.py).
- [Materials](../builder/asterfall_materials.py), [sky](../builder/asterfall_sky.py) and [ground illumination](../builder/asterfall_lighting.py) are generated locally. Rebuilding the environment needs Python 3, NumPy and Pillow. It uses the installed fonts for sign lettering. This build used Python 3.13 on Windows with Georgia, Arial and Malgun Gothic. Retain the shipped character assets for play.
- [Rebuild Asterfall.cmd](../Rebuild%20Asterfall.cmd) builds 149 environment meshes, the city textures, four wardrobe rigs, the scene and the directory. See the [interior sources and validation steps](ASTERFALL_INTERIORS.md#building-the-interiors). `--mesh-only` skips the painted textures and sky, and still updates ground light. Run [build.cmd](../build.cmd) for native changes.
- [Export Asterfall.cmd](../Export%20Asterfall.cmd) reads the current compiled scene and writes `build/city/Asterfall.glb`. With Blender 5.2 it also generates and reopens `Asterfall.blend`. Set the `BLENDER` environment variable to the path to `blender.exe` if installed elsewhere. Save edits under a different name before regenerating these two outputs.
- The editable models contain the environment, cameras, train and three airships. The GLB has 13 embedded images. Interior names start with the same three-digit addresses as the game. Tower floors additionally carry their stop names. The Blender project adds a packed sky, daylight rig, collections for districts, interiors and towers and a 24 fps timeline. The transport animation loops in about 23.6 seconds. Materials approximate the engine in standard glTF. The cast, collisions, live lighting changes, ray tracing and animated water are native game features. In Blender, use the scene camera and Material Preview or press F12.
- Run `python -B builder/package_asterfall.py --verify` to recreate and test the ZIP on a DXR-capable machine. Omit `--verify` to package without launching the GPU checks.
- Run `.\build.cmd tour` followed by `python -B tools/asterfall_tour.py` to recreate the film. The capture tool runs a 60 Hz simulation, records every second frame at 3840 × 2160 and pipes the frames to FFmpeg for a 1920 × 1080, 30 fps H.264 movie with stereo AAC. This requires NumPy and an FFmpeg build with libx264.

## Rendering and validation

Asterfall contains 3,207 environment instances using 149 meshes. Their combined 15,486,146 triangles include the repeated room layouts on every floor. The engine submits only the relevant floors and culls the exterior in enclosed rooms. The static ray structures contain 21,000 opaque and 3,312 foliage triangles. The ground light map combines local lamp irradiance with occlusion around buildings and street furniture. Indoor light and contact shadows are baked into shared surfaces and a floor atlas.

The [format notes](FORMATS.md) describe the material, scene, role and motion flags. Read the [interior benchmark report](INTERIOR_PERFORMANCE.md) for updated DXR and compute results, and the [interior guide](ASTERFALL_INTERIORS.md) for traversal and rendering tests.

### Earlier exterior-only build

The table and frame comparisons below describe the previous 152-instance, 59-mesh release. Its CSV files and exterior tour are retained as a historical reference.

| Start | Resolution | Tracer | Frame | Throughput | Trace passes | CPU frame-slot wait | Process working set |
| --- | --- | --- | ---: | ---: | ---: | ---: | ---: |
| Bridge, day | 1280 × 720 | DXR | 1.4425 ms | 693.1 fps | 0.1330 ms | 0.932 ms | 270.1 MiB |
| Bridge, day | 1280 × 720 | Compute | 1.6815 ms | 594.8 fps | 0.4034 ms | 1.142 ms | 190.0 MiB |
| Bridge, day | 1920 × 1080 | DXR | 2.3995 ms | 416.8 fps | 0.2834 ms | 1.787 ms | 276.9 MiB |
| Bridge, day | 1920 × 1080 | Compute | 2.8470 ms | 351.3 fps | 0.7678 ms | 2.214 ms | 198.3 MiB |
| Quay, dusk | 1280 × 720 | DXR | 1.3380 ms | 747.4 fps | 0.1419 ms | 0.857 ms | 269.7 MiB |
| Quay, dusk | 1280 × 720 | Compute | 1.6305 ms | 613.3 fps | 0.4788 ms | 1.116 ms | 193.9 MiB |
| Quay, dusk | 1920 × 1080 | DXR | 2.3090 ms | 433.1 fps | 0.3076 ms | 1.720 ms | 279.1 MiB |
| Quay, dusk | 1920 × 1080 | Compute | 2.8885 ms | 346.2 fps | 0.9340 ms | 2.236 ms | 198.4 MiB |

The bridge runs (`build/city/gameplay.csv`) and Glass Quay runs (`build/city/quay.csv`) used the NVIDIA GeForce RTX 3050 Laptop GPU and the full ray-tracing preset. The table shows medians of four runs per configuration with alternating backend order. Each run used 30 warmup frames and 570 measured moving-camera frames, a fixed simulation step of 1/60 s and a hidden, uncapped DXGI swap chain. All 32 runs recorded 570 measured presents. Within each start, the camera trace, draw count and submitted triangles matched across both backends and resolutions. The camera signatures were `e96ea60e` from the bridge and `e6fa3a15` from the quay.

These figures measure throughput on scripted routes using the third-person game controls. Visible play with vertical synchronization depends on display refresh, power settings and the view. Working set measures resident process memory. GPU memory is reported separately in the CSV files. The frame-slot wait is part of the frame time. At 1080p DXR saved 0.45 ms per frame on the bridge route and 0.58 ms on the quay route. The DXR process used about 79–81 MiB more resident memory at that resolution.

The test suite compared the two renderers at 640 × 360, 647 × 363 and 503 × 277, including all 18 scenic views at the last size. Across 21 frame comparisons the highest reported mean absolute RGB error was 0.0004 out of 255. No pixel exceeded the test threshold of 12 in any channel. A separate 18-frame test compared cached and fresh compute tracing and found exact matches.

```powershell
.\build.cmd
.\build.cmd test
.\build\ZeroAnimeTests.exe --scene assets/scenes/asterfall.zascene --rt-backend dxr
.\build\ZeroAnimeTests.exe --scene assets/scenes/asterfall.zascene --rt-backend compute
python -B tools/benchmark_rt.py --scene assets/scenes/asterfall.zascene --route --swap --resolution both --frames 600 --pairs 4 --output build/doors/new_bridge.csv
python -B tools/benchmark_rt.py --scene assets/scenes/asterfall.zascene --arrival quay --route --swap --resolution both --frames 600 --pairs 4 --output build/doors/new_quay.csv
```
