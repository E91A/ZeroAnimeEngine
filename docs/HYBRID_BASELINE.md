# Earlier renderer measurements

These results were collected before the full Direct3D 12 migration. For the current renderer and a fresh comparison on the same laptop, see [Performance and testing](PERFORMANCE.md).

## D3D11 rasterization with D3D12 ray tracing

The longer comparison on the GeForce RTX 3050 Laptop GPU used five pairs per resolution, full RT and the initial daytime gameplay view in Nagisa Town. Each run rendered 600 frames, discarding 30 warmup frames. Every measured run drew 402,327 triangles in 189 scene draws. The table shows medians of the five per-run readings for each backend. See the full data (`build/rt-benchmark-extended.csv`).

| Resolution | Backend | Frame (ms) | FPS | Trace stage (ms) | DXR dispatches (ms) | Process RAM (MiB) |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| 1280×720 | D3D11 compute | 5.676 | 176.2 | 2.815 | — | 115.1 |
| 1280×720 | Native DXR | 5.965 | 167.6 | 2.228 | 0.217 | 226.2 |
| 1920×1080 | D3D11 compute | 11.693 | 85.5 | 5.082 | — | 114.9 |
| 1920×1080 | Native DXR | 11.471 | 87.2 | 3.582 | 1.957 | 227.4 |

DXR reduced median tracing time by 21% at 720p and 30% at 1080p. Preparing inputs and synchronizing two APIs consumed a significant part of the gain. The median full frame took 5.1% longer at 720p and 1.9% less time at 1080p. DXR finished sooner in three of five individual pairs at each resolution. Its additional device, driver and resource allocations increased the measured process working set by about 111–112 MiB.

Run-to-run variation was large. In an earlier three-pair comparison (`build/rt-benchmark.csv`) of 360 frames per run, the 720p medians were 1.943 ms for compute and 1.721 ms for DXR. Individual 1080p compute runs in that set ranged from 4.087 to 9.631 ms. These are local throughput samples with varying GPU load. A consistent gameplay FPS gain cannot be inferred. The legacy D3D11 compute path used less RAM in that test.

## Earlier D3D11 optimization baseline

These measurements predate the introduction of DXR and use the D3D11 compute tracer. The optimized D3D11 renderer was compared with the original renderer and shaders in Nagisa Town at 1280×720, day, `--play`, full RT. The baseline had the benchmark timer, fixed step and adapter selection added for comparison. Each pair used the same GPU. Three pairs per GPU ran in alternating order. Each run excluded 30 warmup frames and measured 330 frames on NVIDIA or 90 on Intel.

| GPU | Mean ms/frame for each pair, original → release | Median reduction per pair | Median working set, original → release |
| --- | --- | --- | --- |
| GeForce RTX 3050 Laptop | 2.759 → 2.295, 2.756 → 2.034, 1.937 → 1.660 | 16.8% | 217.1 → 113.5 MiB |
| Intel UHD Graphics | 38.737 → 31.889, 42.455 → 34.069, 72.680 → 34.448 | 19.8% | 247.1 → 197.8 MiB |

Frame times varied substantially between runs. The table takes the median of the three percentage reductions on each adapter so one slow baseline run has less influence. The original default picked Intel on this laptop. The GPU preference change is separate from the savings within each row.

Scene draws fell from 317 to 189 at 402,327 triangles in both builds. The main arena fell from 37.33 to 3.41 MiB. In a separate Intel run during development, full, balanced and off measured 29.83, 22.03 and 15.64 ms/frame respectively. These measurements cover the town's initial gameplay camera. Cost varies with scene, resolution, drivers and laptop power state.
