# D3D12 migration benchmark

These runs were recorded before the profiling and memory changes. See [current results](DX12_PROFILE.md) for the latest comparison.

## RTX 3050 Laptop results

The 24 raw runs (`build/pipeline-benchmark.csv`) compare the previous executable against the new release on the NVIDIA GeForce RTX 3050 Laptop GPU. Each row is the median of three runs of the initial Nagisa Town gameplay view, using full RT, 30 warmup frames and 570 measured frames per run. Both builds submitted 189 scene draws and 402,327 triangles. All 53 asset files matched byte for byte. All runs were headless and uncapped.

| Resolution | Renderer | Tracer | Frame (ms) | FPS | Trace stage (ms) | DXR dispatches (ms) | RAM (MiB) |
| --- | --- | --- | ---: | ---: | ---: | ---: | ---: |
| 1280×720 | D3D11 + D3D12 | DXR | 2.520 | 396.8 | 0.9832 | 0.1973 | 224.2 |
| 1280×720 | D3D12 | DXR | 1.861 | 537.3 | 0.2504 | 0.2504 | 208.3 |
| 1920×1080 | D3D11 + D3D12 | DXR | 4.362 | 229.2 | 1.4276 | 0.5345 | 223.4 |
| 1920×1080 | D3D12 | DXR | 4.013 | 249.2 | 0.7679 | 0.7679 | 187.9 |
| 1280×720 | D3D11 | Compute | 2.618 | 382.0 | 1.0689 | — | 115.4 |
| 1280×720 | D3D12 | Compute | 2.846 | 351.4 | 0.8483 | — | 114.3 |
| 1920×1080 | D3D11 | Compute | 4.121 | 242.6 | 1.7719 | — | 115.1 |
| 1920×1080 | D3D12 | Compute | 3.783 | 264.4 | 1.5805 | — | 123.0 |

DXR frame time decreased by 26.2% at 720p and 8.0% at 1080p. The new renderer won three of three 720p pairs and two of three 1080p pairs. Its median working set fell by 15.9 MiB and 35.5 MiB respectively. The trace stage fell by 74.5% and 46.2% even though the two individual dispatches together took longer. Eliminating the guide pass and cross-device handoff accounts for the change in what the stage has to do. The timers cannot isolate the cost of the old fence alone.

The compute fallback took 8.7% longer at 720p and 8.2% less time at 1080p. It used 1.1 MiB less RAM at 720p and 7.9 MiB more at 1080p. In these runs D3D12 compute also had a slightly lower median frame time than D3D12 DXR at 1080p. Those groups ran at different times under variable laptop load. For a direct tracer comparison, see the second series below.

Results are specific to this view, power state and workload. The new 1080p DXR working set ranged from 187.6 to 209.6 MiB, so an individual row cannot predict how RAM scales with resolution. See [earlier measurements](HYBRID_BASELINE.md) for the original optimization and hybrid DXR runs.

### DXR versus compute within D3D12

A second series of 12 runs (`build/d3d12-tracers.csv`) alternated the tracers on the same D3D12 build. Each row is the median of three runs of 360 frames, with 30 warmup frames per run. DXR finished sooner in all six pairs. Median frame time fell by 12.8% at 720p and 31.8% at 1080p, at a cost of about 85–86 MiB more process RAM.

| Resolution | Tracer | Frame (ms) | FPS | Trace stage (ms) | RAM (MiB) |
| --- | --- | ---: | ---: | ---: | ---: |
| 1280×720 | Compute | 4.841 | 206.6 | 2.0461 | 122.3 |
| 1280×720 | DXR | 4.220 | 237.0 | 0.7088 | 208.4 |
| 1920×1080 | Compute | 9.577 | 104.4 | 4.0594 | 122.4 |
| 1920×1080 | DXR | 6.534 | 153.0 | 1.1230 | 207.3 |

The laptop had other GPU activity between benchmark series. Absolute times changed substantially. Compare the rows within each paired series.

### Capture comparison

The hybrid build (`build/hybrid-baseline/old.png`) and the D3D12 build (`build/native12.png`) rendered the same fixed-step frames. Mean absolute RGB differences use 8-bit channel values and exclude the top 64 rows of gameplay captures because of live FPS and RAM text. The title capture includes its entire menu.

| Scene | Dimensions | Frame | Mean absolute difference / 255 |
| --- | --- | ---: | ---: |
| Day, full DXR | 1280×720 | 60 | 0.146 |
| Golden hour, balanced DXR | 901×507 | 24 | 0.151 |
| Dusk, full compute | 1280×720 | 24 | 0.313 |
| Title, shadow maps | 960×540 | 16 | 0.323 |

The captures have slight differences, particularly in the procedural sky. The separate renderer test compares DXR and compute before drawing any UI.
