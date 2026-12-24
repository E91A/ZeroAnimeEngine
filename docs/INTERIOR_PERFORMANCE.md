# Asterfall gameplay measurements

> These results describe the original interiors release. See [frame pacing, startup and VRAM](FRAME_PACING.md) for the current comparison against this build.

[Play](../Play%20Interiors.cmd) · [Player guide](ASTERFALL_INTERIORS.md)

On this RTX 3050 Laptop, the two existing outdoor routes took **5.8–9.2% less time per frame** after the interiors were added. Resident memory fell, while private committed memory, local GPU memory and startup time rose. In 416 primary launches, the longest of 480 player crossings in the release build was **7.89 ms**. Some other frames stalled for as long as 154.25 ms.

The tests recorded 371,520 frames after warmup. Of these, 215,520 used the current build with presentation enabled. On 59 of those frames the CPU took longer than 16.67 ms to reach submission. The remaining frames belonged to the two comparison builds or the offscreen test. The follow-up walks added 240 release-build crossings. All **720 crossings** across the primary and follow-up runs stayed below 8 ms. Frames while a door was open occasionally exceeded 16.67 ms. The diagnostic build is counted separately.

[Uncut walk results](#one-continuous-walk-across-the-city) · [Outdoor comparison](#outdoor-gameplay) · [Memory](#memory-and-startup) · [Short visits](#visits-using-the-gameplay-controls) · [Long waits](#replaying-the-three-longest-waits) · [Indoor comparison](#seven-walks-with-the-camera-moving-throughout) · [Follow-up](#follow-up-with-and-without-presentation) · [Methods](#how-to-read-the-counters) · [Reproduce](#reproduce)

The city loads meshes, lighting and collision data once at startup. Walking into a room does not open files, rebuild a ray tracing acceleration structure, upload a room or wait for a streaming thread.

## One continuous walk across the city

The 68-second recording (`build/doors/Asterfall-Bridge.mp4`) starts on Starwater Bridge, visits Dawn Bakery, climbs to the sleeping loft at address 019, goes back onto the street and ends on the palace dais after a conversation with the regent. The native test measured 191.9 metres of player movement. Its longest movement in one simulation tick was 9.6 cm. No part of the walk changes the player's position by script.

The comparison (`build/doors/bridge_profile.py`) alternated the same route with and without a presentation swap chain and rotated the order of the four workloads. Each of the 32 launches took 4,080 steps, with 4,050 timed frames and 3,957 measured camera changes. Each replay matched the camera signature `30c5a79b`, entered three buildings and left two. Of the 4,080 steps, 1,891 had the player indoors and 1,594 had an enclosed camera view.

Each pair below reads **offscreen / presentation enabled**. Frame, GPU and CPU p99 are medians over four runs per mode in milliseconds. **Slow** counts CPU frames over 16.67 ms out of 16,200 per mode. Entry and exit are the slowest corresponding CPU frames in that mode, in milliseconds.

| Mode | Frame | GPU | CPU p99 | Slow | Entry | Exit |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 720p DXR | 1.052 / 1.062 | 1.029 / 0.951 | 1.863 / 2.535 | 0 / 3 | 1.93 / 2.91 | 1.50 / 1.44 |
| 720p compute | 1.152 / 1.149 | 1.131 / 1.058 | 2.039 / 2.487 | 0 / 4 | 2.40 / 1.92 | 1.68 / 1.65 |
| 1080p DXR | 1.984 / 1.890 | 1.956 / 1.753 | 3.099 / 3.429 | 0 / 6 | 3.58 / 7.89 | 2.86 / 2.63 |
| 1080p compute | 2.186 / 2.138 | 2.159 / 2.005 | 3.472 / 3.853 | 0 / 9 | 3.53 / 3.83 | 3.31 / 3.00 |

**All 160 player crossings were below 8 ms.** The maximum CPU time on those frames for gameplay, animation and culling together was 0.365 ms. The more general visibility-state changes took at most 4.02 ms through submission. Frames during which a nearby door was open reached 39.10 ms, including a 38.44 ms wait for the GPU frame slot on that same frame.

Offscreen there were no CPU frames over 16.67 ms in 64,800 measured frames. With presentation there were 22 out of 64,800. The slowest CPU frame with presentation took 99.29 ms. Of that, 98.70 ms was spent waiting for a reusable GPU slot and 0.087 ms went to simulation, animation and visibility. The same launch recorded a maximum DXGI Present call of 93.68 ms. These measurements associate the largest stalls with the presentation and GPU queue. They do not isolate a particular driver or system process as the cause. The GPU clock and scheduling can differ across launches, so even a faster median in the presented run does not mean presenting a frame makes it cheaper to render.

## Outdoor gameplay

Each cell reads **previous city / city with interiors**. Frame time and GPU time are in milliseconds. WS is the resident process working set in MiB. The change compares the two medians of frame time. Lower is faster.

| Start | Size | Tracer | Frame | Change | GPU | CPU p99 | WS |
| --- | --- | --- | ---: | ---: | ---: | ---: | ---: |
| Bridge | 720p | DXR | 1.530 / 1.393 | -8.9% | 1.464 / 1.345 | 2.437 / 2.278 | 270.5 / 263.7 |
| Bridge | 720p | Compute | 1.831 / 1.710 | -6.6% | 1.788 / 1.626 | 2.706 / 2.700 | 189.1 / 178.5 |
| Bridge | 1080p | DXR | 2.602 / 2.452 | -5.8% | 2.572 / 2.424 | 3.368 / 3.220 | 279.3 / 271.6 |
| Bridge | 1080p | Compute | 3.138 / 2.926 | -6.8% | 3.110 / 2.881 | 3.959 / 3.780 | 200.0 / 186.7 |
| Quay | 720p | DXR | 1.382 / 1.287 | -6.9% | 1.358 / 1.258 | 1.986 / 1.963 | 269.1 / 262.2 |
| Quay | 720p | Compute | 1.769 / 1.607 | -9.2% | 1.734 / 1.581 | 2.490 / 2.382 | 190.4 / 177.5 |
| Quay | 1080p | DXR | 2.539 / 2.329 | -8.3% | 2.496 / 2.272 | 3.395 / 3.036 | 279.7 / 271.9 |
| Quay | 1080p | Compute | 3.176 / 2.910 | -8.4% | 3.148 / 2.884 | 4.091 / 3.693 | 198.3 / 188.0 |

The old scene has no playable rooms. The comparison uses the original street routes because both builds can follow precisely the same camera path. They include walking, running, a jump, strafing and reversing the orbit. The measured camera signatures matched at `e96ea60e` for Starwater Bridge and `e6fa3a15` for Glass Quay. Total submitted triangles rose from 492 to 524 million and from 387 to 413 million, respectively, over the 570 measured frames.

Each combination ran six pairs with alternating launch order, for 27,360 measured frames per build. The new build had lower mean frame time in **all 48 pairs**. The median change within pairs was −7.72%. CPU p99 improved in all eight combinations.

The previous city recorded no CPU frames above 16.67 ms and the interiors build recorded **five**. The worst frames took 15.28 and 32.71 ms respectively. The 32.71 ms frame included 0.068 ms in simulation, animation and visibility. That run spent up to 30.35 ms waiting for presentation. Two of the other long frames included 17.79 and 20.29 ms waiting for GPU frame slots. These events varied across launches. In the first comparison before the camera correction, there were 36 long frames in the reference build and 35 with interiors.

## Memory and startup

These are medians over both street routes, 12 launches per side of each row. Peak WS, private commit, local GPU memory and nonlocal GPU memory are in MiB. Startup and the per-frame wait for a reusable command allocator are in milliseconds.

| Mode | Peak WS | Private | GPU local | GPU nonlocal | Startup | Slot wait |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 720p DXR | 283.6 / 276.6 | 440.9 / 458.3 | 197.1 / 214.8 | 55.2 / 55.2 | 1671 / 2013 | 0.901 / 0.748 |
| 720p Compute | 201.2 / 185.3 | 345.9 / 356.3 | 166.3 / 183.6 | 43.2 / 43.3 | 1397 / 1779 | 1.199 / 1.009 |
| 1080p DXR | 291.1 / 285.7 | 480.1 / 494.8 | 243.1 / 260.8 | 64.0 / 64.0 | 1704 / 2018 | 1.861 / 1.647 |
| 1080p Compute | 209.8 / 196.4 | 379.2 / 391.9 | 212.3 / 229.6 | 51.9 / 52.0 | 1390 / 1745 | 2.452 / 2.157 |

The process used about 7–13 MiB less resident memory across the eight street comparisons. Private commit rose by 10.4–17.4 MiB in the combined table. Local GPU usage rose by 17–18 MiB, including the meshes, material data and lighting needed to keep every room ready. These counters describe different resources and should not be added together.

The peak upload allocation fell from 29.94 to 6.00 MiB. The median time from initialization to readiness across all street launches rose from 1.65 to 1.96 seconds. In particular, the median scene upload and preparation time rose from 135 to 295 ms. This includes packing vertices, preparing GPU data and flushing bounded staging batches. The test used normal shader caches. A first launch can take longer.

## Visits using the gameplay controls

The four video chapters (`build/doors/Asterfall-Gameplay.mp4`) and the benchmark use the [same input scripts](../include/za_visits.h). The bakery walk uses the directory, talks to Marin and returns to the street. The house walk enters address 008, climbs upstairs, descends and exits. The palace walk talks to the regent and climbs the dais. The observatory walk rides to the upper deck. These last two routes finish indoors.

Frame times are medians in milliseconds. Each visit has four runs per tracer and size. **Moving** counts measured frames with changed camera matrices out of 930. **Entry** and **Exit** give the slowest CPU frames on the crossing itself, across all 16 runs for that visit. **Slow** counts all CPU frames above 16.67 ms out of 14,880.

| Visit | Moving | 720p DXR | 720p compute | 1080p DXR | 1080p compute | Entry | Exit | Slow |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Dawn Bakery | 798 | 0.897 | 0.890 | 1.436 | 1.511 | 2.52 | 2.27 | 5 |
| Hearth House | 901 | 0.849 | 0.899 | 1.445 | 1.518 | 2.28 | 2.33 | 5 |
| Palace | 854 | 0.713 | 0.740 | 1.269 | 1.308 | 2.34 | - | 1 |
| Observatory | 849 | 1.146 | 1.244 | 1.831 | 1.953 | 3.05 | - | 2 |

All **96 player crossings** in these 64 launches took at most **3.05 ms** through submission. Update, animation and visibility together took at most 0.194 ms on a crossing. The slowest frame on which the camera side, visible room or enclosure state changed was 3.61 ms. The longest game update and visibility work for those changes took 0.169 ms.

Of 59,520 CPU frames, **13 exceeded 16.67 ms**. Two stood out. In a 720p DXR bakery run, measured frame 672 took 154.25 ms, with 153.76 ms waiting for a GPU frame slot. A 1080p compute house run took 153.57 ms on frame 670, with 151.60 ms waiting for a slot. The respective game updates including animation and visibility were 0.060 ms and 0.120 ms. These are measurements from the same frames, with timing starting after the 30-frame warmup.

A replay of the game state puts the bakery camera in an enclosed room, with the door shut and two static instances visible. In the house, the view opened to the street on frame 649. On frame 670 the door was about one-third open and 132 static instances were visible. The player reached the threshold on frame 796. The other frame above 100 ms occurred at the observatory on frame 568. The camera had a live view of the city, well after leaving the enclosed lift. The CPU took 116.54 ms, of which 114.44 ms were spent waiting for a GPU slot.

### Replaying the three longest waits

A separate diagnostic build (`build/doors/diagnostics/inspect_frames.py`) sampled every measured frame. It recorded the room, door, game update, draw counts, GPU timestamps, frame slot, Present call and wait for the presentation worker. Each case ran eight times in each mode. All 48 replays matched the corresponding camera signature and draw totals. On every frame of a given route, the camera room, visible instance count, opening, active character count, player visibility, draws and triangle count agreed between repetitions.

Below, **Target** is the one-based frame number after warmup. **CPU max** and **GPU max** are the highest times at that exact frame across eight presented replays. The other columns give the slowest CPU times within five frames either side of the target, including the target itself. All times are in milliseconds.

| Visit and mode | Target | Original CPU | CPU max | GPU max | ±5 with presentation | ±5 offscreen |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Bakery, 720p DXR | 672 | 154.25 | 0.73 | 0.50 | 6.64 | 0.68 |
| House, 1080p compute | 670 | 153.57 | 2.29 | 2.17 | 3.43 | 2.57 |
| Observatory, 1080p compute | 568 | 116.54 | 4.83 | 2.70 | 8.23 | 3.08 |

None of the original delays repeated within those 528 frames. The check covers the three in-flight slots as well as a few frames on either side. The slowest of the 80 player crossings in these replays took 2.66 ms.

There were still **22 slow CPU frames in 22,320 with presentation**, and **seven in 22,320 offscreen**. The longest with presentation took 48.73 ms at observatory frame 502. The game spent 46.83 ms waiting for a frame slot. Within that frame and the previous three submissions, the largest measured GPU pass total was 2.17 ms and the largest gap between successive frame timestamps was 46.03 ms. Such gaps can include unmeasured work as well as scheduling delays.

The slowest offscreen frame took 77.56 ms in the house on frame 381, with the door closed. The wall-clock interval around the game update and culling was 76.67 ms there, compared with a median of 0.027 ms at the same point in the eight offscreen replays. GPU work for that frame took 0.79 ms. The timestamps measure elapsed time and cannot distinguish time executing from time descheduled. The results show sporadic delays with several different timing patterns. There is no evidence here of a repeatable cost at the doorway.

## Seven walks with the camera moving throughout

These shorter tests isolate the ray dispatch change. The control renders the same interiors but dispatches rays over the full image. The optimized build skips work in parts of a sealed room where no pixel can use that result. Both use the same scene, shaders, quality and resolution. A player enters, turns, walks through the room, turns back and exits. All 570 timed frames have camera movement. All 224 launches have presentation enabled.

Each time pair is **full-screen / optimized**, in milliseconds. There were four pairs per cell. Entry and exit are the slowest corresponding CPU frames for the optimized game over 16 launches per venue.

| Venue | 720p DXR | 720p compute | 1080p DXR | 1080p compute | Entry | Exit |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Dawn Bakery | 1.123 / 1.087 | 1.204 / 1.157 | 1.897 / 1.843 | 1.997 / 1.951 | 2.55 | 2.03 |
| Hearth House | 1.057 / 1.041 | 1.110 / 1.091 | 1.841 / 1.800 | 1.944 / 1.911 | 2.63 | 2.06 |
| Palace | 1.146 / 1.163 | 1.285 / 1.388 | 2.005 / 1.877 | 2.179 / 2.107 | 4.25 | 3.88 |
| Skyline Apartment | 1.054 / 1.103 | 1.176 / 1.058 | 1.828 / 1.735 | 1.852 / 2.101 | 2.73 | 2.25 |
| Nova Records | 1.026 / 1.019 | 1.171 / 1.157 | 1.817 / 1.763 | 2.137 / 2.112 | 3.08 | 2.75 |
| Meridian Station | 1.119 / 1.087 | 1.288 / 1.274 | 1.954 / 1.850 | 2.152 / 2.032 | 2.75 | 5.70 |
| Orbit Hotel | 1.101 / 1.131 | 1.096 / 1.083 | 1.965 / 1.800 | 2.062 / 1.832 | 2.78 | 7.73 |

The next table pools the 28 launches of each build for each resolution and tracer. RT traversal includes the shadow and indirect ray passes. The percentage columns compare unrounded medians.

| Mode | Frame | Change | GPU | Change | RT traversal | CPU p99 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 720p DXR | 1.097 / 1.087 | -0.8% | 0.998 / 0.956 | -4.1% | 0.091 / 0.084 | 2.915 / 3.362 |
| 720p compute | 1.196 / 1.143 | -4.4% | 1.075 / 1.040 | -3.3% | 0.198 / 0.187 | 3.022 / 3.350 |
| 1080p DXR | 1.881 / 1.829 | -2.8% | 1.792 / 1.698 | -5.2% | 0.191 / 0.177 | 4.220 / 4.048 |
| 1080p compute | 2.046 / 2.006 | -2.0% | 1.957 / 1.902 | -2.8% | 0.362 / 0.344 | 4.021 / 4.100 |

**GPU time fell in all 28 comparisons** by 1.1–6.2% and in 107 of 112 launch pairs. Median total frame time improved in 23 of 28 comparisons and 87 of 112 launch pairs. The median change across matched pairs was −2.56% for total frame time and −3.69% for GPU time. CPU p99 was higher in three of the four pooled modes.

There were 12 CPU frames over 16.67 ms with full dispatch and 19 with the optimization, out of 63,840 frames on each side. The optimized game peaked at 58.16 ms in the apartment. That run also recorded a 57.15 ms wait for the presentation worker. The longest game update on a crossing was 0.410 ms. The longest frame involving a visibility-state change was 6.29 ms. The slowest frame while a door was open was 48.51 ms at the palace, including 0.229 ms in simulation, animation and visibility.

Across these walks and the four 16-second visits, the median of 320 crossing times was **1.57 ms**, the 95th percentile was 2.78 ms and the slowest was 7.73 ms. Including the 68-second trip gives **480 measured crossings** in the release build. All were below 8 ms in these primary tests.

### Follow-up with and without presentation

Five workloads had a higher median frame time with the indoor change. The follow-up (`build/doors/recheck.py`) selected every combination with higher median frame time or GPU time. It repeated the full 600-step walks, keeping launch data separate (`build/doors/recheck.csv`) from the primary results.

Each of eight rounds per workload included both builds with and without presentation. Each configuration occupied each launch position twice, for 160 additional launches and 91,200 measured frames. The camera, movement, number of visible draws, submitted triangle totals and crossing counts matched the original runs.

Values show the change from full-screen dispatch to the optimized build. Negative is faster. **First** is the original four-pair result with presentation. **Swap** and **Offscreen** compare the medians of the new runs in each mode. **Paired** is the median of eight individual percentage changes with presentation enabled.

| Location | Mode | First | Swap | Paired | Swap GPU | Offscreen | Offscreen GPU |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Palace | 720p DXR | +1.5% | -6.6% | -5.7% | -4.1% | -4.5% | -4.5% |
| Palace | 720p compute | +8.0% | -3.8% | -6.1% | -4.6% | -4.6% | -4.5% |
| Skyline Apartment | 720p DXR | +4.7% | -4.5% | -1.1% | -1.8% | -2.4% | -2.5% |
| Skyline Apartment | 1080p compute | +13.4% | +0.6% | +1.6% | -3.3% | -4.8% | -4.1% |
| Orbit Hotel | 720p DXR | +2.8% | -5.6% | -3.0% | -2.5% | -3.2% | -3.0% |

Without presentation the optimized game had lower frame and GPU times in all 40 paired launches. With presentation, it had lower frame times in 26 of 40 pairs and lower GPU times in 38. The largest initial slowdown, 1080p compute at Skyline Apartment, fell from 13.4% to 0.6%. Its median moved from 1.740 to 1.751 ms. GPU time improved in all eight pairs. CPU p99 rose from 3.18 to 3.49 ms, average frame-slot wait fell from 1.167 to 1.072 ms and time in Present rose from 0.484 to 0.503 ms. Blocking on the presentation worker rose from 0.006 to 0.013 ms. The timers overlap, so they cannot be added to explain the entire difference.

Across these five scenarios, each side of each display mode had 22,800 measured frames. With presentation the full-screen control had 15 slow CPU frames and the optimized build had 21. Offscreen the respective counts were four and one. The worst presented frame in the optimized build took 109.47 ms at Orbit Hotel. That run had a maximum wait for the presentation worker of 102.09 ms. The 160 release-build crossings on these follow-up walks took at most **5.37 ms** through submission.

### Five consecutive round trips

The short 1080p compute apartment walk still showed an increase with presentation. A longer test (`build/doors/sustained.csv`) repeated the same controls five times per launch with no restart. Each of the 16 launches reached the same camera signature `b2fce142`, five entries, five exits, 2,970 moving frames after warmup and 1,191,658,770 submitted triangles. The runs used the full preset and presentation. To repeat the test, run the following command after preparing the control.

```powershell
python -B tools/benchmark_rt.py --scene assets/scenes/asterfall.zascene --arrival apartment --interior-route --frames 3000 --resolution 1080p --backend compute --swap --pairs 8 --baseline build/doors/guard/fullscreen --output build/check-sustained.csv
```

The two medians were **1.966 / 1.956 ms**, a reduction of 0.5%. The optimized build finished faster in seven of eight pairs, with a median change within pairs of −5.64%. GPU time fell in every pair, with medians of 1.927 / 1.834 ms, a reduction of 4.8%. Median CPU p99 rose from 3.48 to 3.71 ms. Four frames in the full-screen control and six in the optimized build took longer than 16.67 ms, out of 23,760 frames per build.

The slowest of the optimized build's 80 player crossings took 5.67 ms. The longest frame with an open door took 55.69 ms on frame 318 of pair 3. It included 54.35 ms waiting for a GPU frame slot and 0.097 ms in game update, animation and visibility. The difference in median frame time changed sign between the short and long tests. Taken together, these data show a consistent reduction in GPU work with variable presentation and tail latency.

## Why room changes stay small

- The [scene builder](../builder/asterfall_rooms.py) places reusable 3D meshes inside the shells. A floor references a mesh, transform and material data. Instances share geometry and a [light atlas](../builder/asterfall_room_light.py). Doors move in the vertex shader. One byte per doorway describes the current opening.
- The [scene](../src/za_scene.c) looks up nearby colliders in a grid. It considers the camera and the player separately at a threshold. A street opening, a lift cabin and a live upper window have different visibility rules. The street stays visible through an open doorway. With a sealed view it skips exterior draws and poses for offscreen pedestrians. Their clocks continue.
- The [renderer](../src/za_renderer_d3d12.c) groups matching depth passes, instances repeated street details and projects visible character bounds for enclosed rooms. The [GPU upload path](../src/za_gpu_scene.c) shares geometry buffers and reuses bounded staging allocations. [Vertex tables](../src/za_vertex_pack.c) keep repeated attributes once per mesh.
- The game uses baked surface lighting for the room geometry and live character shadows. The full tracer still runs for exterior views. In an enclosed view only visible actors read ray-traced indirect light. The renderer projects their skinned bounds, pads the projected area for filtering and snaps it to 16 × 16 tiles. When a bound intersects the near plane it uses the full extent. The [trace](../shaders/rt_trace.hlsl) and [filter](../shaders/rt_denoise.hlsl) use absolute pixel coordinates so sampling and noise stay aligned. No resolution, quality or ray-count settings were reduced.
- The [audio mixer](../src/za_audio_wasapi.c) fades street ambience with distance from an open door and changes the footstep sound inside. It reads a few scalar controls from the game thread. The mixer is disabled for timing runs and separately tested in the native suite and recordings.

## How to read the counters

The machine used an NVIDIA GeForce RTX 3050 Laptop GPU with 4 GiB of VRAM and driver 610.88. All runs used Direct3D 12 and the full ray tracing preset. DXR uses hardware tracing. Compute uses the shader fallback. Each launch used the regular camera and input controller at a fixed 1/60 s simulation step with the HUD. Windowed gameplay normally uses VSync. The primary benchmark calls `Present(0,0)` on a hidden, uncapped DXGI flip-discard swap chain. It measures throughput under load. It cannot measure display scanout, input latency or a player's monitor refresh rate.

- **Frame** is elapsed time divided by measured frames, including final GPU completion and pending presentation. The first 30 warmup frames and startup are outside the timing interval. Each table reports the median of those per-launch means. No slow launch was discarded.
- **GPU** is the mean of evenly spaced GPU timestamp intervals per run, summarized by the median across runs. For example, there are 114 intervals in a 570-frame street run and 117 in a 930-frame visit. It excludes CPU-side blocking in DXGI.
- **CPU p99** is the median of per-run 99th percentiles measured from the beginning of the update through submission. These timings include game logic, camera, animation, visibility, command recording, the HUD and blocking waits. They exclude the final drain. A slow CPU frame is a frame longer than 1/60 second in this interval.
- **Wait** for a frame slot is a subset of recording time. **Present** measures time in DXGI on the presentation worker. **Flip wait** is time the game thread spends joining that worker. These overlap other work.
- **Entry** and **Exit** mark the frame where the player changes sides. **Door peak** covers a wider period while the nearby door is opening, open or closing. **Room change** includes the camera crossing and visibility transitions, which can occur before or after a player crossing.
- The [runner](../tools/benchmark_rt.py) alternates launch order and checks the GPU, requested backend, resolution, movement, camera signature and present count. Identical scenes must also match draw counts and triangle totals. The previous city uses the same timing instrumentation as the new one. Its instrumentation patch is in the archive.

## Image and gameplay checks

The [native tests](../tests/test_engine.c) run with Direct3D 12 validation. The tests compared the cropped dispatch against a full-screen dispatch on 41 enclosed views. All 41 matched exactly on each tracer and quality preset. A separate set of 28 moving-game 1920 × 1080 frames also matched pixel for pixel, 14 per tracer. These include the seven indoor walks and views from the continuous route. Across the full-quality DXR-versus-compute comparisons for the city, the largest reported mean RGB error was **0.0006 out of 255**. No pixel exceeded the threshold of 12 per channel. Separate checks unpacked all 831,839 vertices from the 71 room and cabin meshes bit for bit. The Balanced compute suite also passed on Intel UHD Graphics.

On the long walk, a lamp could obscure the player. A tight camera angle could also show the inside of a shoulder. The lamp posts now block the orbit camera. The game hides the player model if the camera comes within 61 cm of the head and waits for 79 cm of clearance before showing it again. Before (`build/doors/edgePreview.png`) and after (`build/doors/guardFrames.png`) show the same six moments.

These comparisons cover the tested views. The interior lighting is new artwork, so there is no corresponding interior reference in the previous city. For gameplay coverage see the [entry, stair, lift, conversation and geometry checks](ASTERFALL_INTERIORS.md#verification).

The movement tests (`build/doors/check_cadence.py`) repeated the door, stair and lift checks at 20, 30, 60, 144 and 240 updates per second and with uneven frame intervals ranging from 5.56 to 27.78 ms. All six passes completed, totaling 8,083,788 simulated updates. These tests run the gameplay and camera code on the CPU. They do not measure display frame rate.

## Reproduce

Run the following PowerShell commands from the project root. Each writes to a new output name. The first two benchmarks use the saved city from before the interiors. The third uses the current scene with full-screen ray dispatch as its control. Each baseline folder has its own executable, assets, shaders and DXIL. The last two commands only require the current build. They can run independently of those historical folders.

```powershell
.\build.cmd
$scene = "assets/scenes/asterfall.zascene"
python -B tools/benchmark_rt.py --scene $scene --route --swap --pairs 6 --frames 600 --different-geometry --baseline build/doors/reference --output build/check-bridge.csv
python -B tools/benchmark_rt.py --scene $scene --route --arrival quay --swap --pairs 6 --frames 600 --different-geometry --baseline build/doors/reference --output build/check-quay.csv
python -B tools/benchmark_rt.py --scene $scene --interior-route --arrival bakery --swap --pairs 4 --frames 600 --baseline build/doors/guard/fullscreen --output build/check-bakery.csv
python -B tools/benchmark_rt.py --scene $scene --visit-route --arrival house --swap --pairs 4 --output build/check-home.csv
python -B build/doors/bridge_profile.py --pairs 4 --output build/check-continuous.csv
```

To recreate the full-screen control, run `python -B build/doors/prepare_fullscreen.py` immediately after a regular `build.cmd`. The script takes the current objects from `build/obj`, so do this before running `build.cmd test` or `build.cmd tour`.

The indoor comparison accepts `bakery`, `house`, `palace`, `apartment`, `records`, `station` and `hotel`. The 16-second visits accept `bakery`, `house`, `palace` and `observatory`. To repeat the 68-second walk once per tracer and size, use `--visit-route --arrival bridge --swap --pairs 1`. In all cases both resolutions are the default.

The measurements archive (`build/doors/Asterfall-measurements.zip`) contains launch data, the summary script (`build/doors/summarize.py`), paired changes (`build/doors/comparisons.csv`), slow runs (`build/doors/runs_with_slow_frames.csv`), test logs and checksums. All 416 primary launches used the packaged game executable or the two named controls. Extract the measurements ZIP and run `python -B summarize.py`, `python -B recheck.py` and `python -B validate_report.py` in that folder to regenerate the summaries and check the tables. These commands do not run the game. For the per-frame diagnostics run `python -B diagnostics/inspect_frames.py --summary` and `python -B diagnostics/check_states.py`.

Earlier development runs are separate in `earlier` and excluded from all tables. In particular, `earlier/before-guard` contains the first 384-launch series before the close-camera fix and the continuous walk were finalized. It includes a 169.43 ms outlier on the observatory visit and a 16.88 ms entry into the apartment building. The latter was the slowest crossing in that series.
