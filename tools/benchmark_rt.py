"""Compare tracers or up to three renderer builds using the same adapter and camera."""
import argparse
import csv
from pathlib import Path
import re
from statistics import median
import subprocess

ROOT = Path(__file__).resolve().parents[1]
EXE = ROOT / "build" / "ZeroAnimeEngine.exe"


def measure(args, pair, size, backend, variant, exe, cwd, api):
    width, height = size
    visible = getattr(args, "display", False)
    mode = "--profile-display" if visible else "--profile-swap" if args.swap else "--profile" if args.profile else "--benchmark"
    command = [str(exe), mode, "--gpu", args.gpu,
               "--rt", args.quality, "--rt-backend", backend, "--frames", str(args.frames),
               "--width", str(width), "--height", str(height)]
    if args.scene:
        command.extend(("--scene", str(args.scene)))
    if args.arrival:
        command.extend(("--arrival", args.arrival))
    if args.route:
        command.append("--visit-route" if args.visit_route else "--interior-route" if args.interior_route else "--route")
    elif not args.moving:
        command.append("--play")
    run = subprocess.run(command, cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                         text=True, errors="replace", timeout=max(180, 60 + args.frames / 20) if visible else 180)
    if run.returncode:
        raise SystemExit(f"Cannot measure {variant} {backend}\n{run.stdout}")
    line = next((s for s in run.stdout.splitlines() if s.startswith("[bench]")), "")
    fields = dict(re.findall(r"(\w+)=([^\s]+)", line))
    adapter = re.search(r"\[gfx\] adapter: (.+)", run.stdout)
    signature = f"[gfx] {api} ready"
    if (signature not in run.stdout or not adapter or fields.get("backend") != backend
            or fields.get("rt") != args.quality or not line.startswith(f"[bench] {width}x{height} ")):
        raise SystemExit(f"Requested mode was unavailable\n{run.stdout}")
    timings = dict(re.findall(r"\[gpu\] (\w+)=([\d.]+)ms", run.stdout))
    if not timings.get("trace_stage") or (backend == "dxr" and not timings.get("dxr_dispatch")):
        raise SystemExit(f"GPU timestamps unavailable\n{run.stdout}")
    print(f"{pair} {size[0]}x{size[1]} {variant} {backend}  {fields['mean']}  {fields['fps']} fps  "
          f"trace {timings.get('trace_stage', 'n/a')} ms", flush=True)
    row = dict(variant=variant, view="route" if args.route else "title" if args.moving else "play", adapter=adapter[1].strip(),
               resolution=f"{width}x{height}", quality=args.quality,
               pair=pair, backend=backend, warmup=int(fields["warmup"]), frames=int(fields["frames"]),
               frame_ms=float(fields["mean"][:-2]), fps=float(fields["fps"]),
               trace_ms=timings.get("trace_stage", ""), dxr_dispatch_ms=timings.get("dxr_dispatch", ""),
               working_set_kib=int(fields["working_set"][:-2]),
               arena_kib=int(fields["arena"][:-2]) if "arena" in fields else "",
               draws=int(fields["draws"]), triangles=int(fields["tris"]))
    if args.scene:
        row["scene"] = args.scene.as_posix()
    if args.arrival:
        marker = "[visit] route=" if args.visit_route else "[za] arrival="
        if marker + args.arrival not in run.stdout.splitlines():
            raise SystemExit(f"Requested arrival unavailable for {variant}")
        row["arrival"] = args.arrival
    if row["frames"] + row["warmup"] != args.frames:
        raise SystemExit("Incorrect frame count.")
    if args.route:
        if args.interior_route or args.visit_route:
            crossed = re.search(r"\[interior\] entered=(\d+) exited=(\d+) indoor=(\d+) enclosed=(\d+)", run.stdout)
            expected = 1 if args.visit_route else args.frames//600
            exits = 0 if args.visit_route and args.arrival in ("palace", "observatory") else expected
            if args.visit_route and args.arrival == "bridge":
                expected, exits = 3, 2
            if not crossed or int(crossed[1]) != expected or int(crossed[2]) != exits:
                raise SystemExit(f"Unexpected entry or exit count at {args.arrival}\n{run.stdout}")
            row.update(view="visit" if args.visit_route else "interior", entries=int(crossed[1]), exits=int(crossed[2]),
                       indoor=int(crossed[3]), enclosed=int(crossed[4]))
        route = re.search(r"\[route\] moving=(\d+) camera=([a-f0-9]+) draws=(\d+) triangles=(\d+)", run.stdout)
        # Visits pause at the map, the counter and the lift controls.
        if not route or int(route[1]) < (240 if args.visit_route else row["frames"]):
            raise SystemExit(f"Gameplay camera motion missing for {variant}")
        row.update(moving_frames=int(route[1]), camera=route[2], total_draws=int(route[3]),
                   total_triangles=int(route[4]))
    if args.profile:
        boot = re.search(r"\[za\] boot=([\d.]+)ms", run.stdout)
        if boot:
            row["boot_ms"] = float(boot[1])
        prefixes = {"[first]": "first_", "[display]": "display_", "[preload]": "preload_",
                    "[pipelines]": "pso_", "[shadow]": "shadow_"}
        for line in run.stdout.splitlines():
            prefix = prefixes.get(line.partition(" ")[0], "")
            if prefix or line.startswith(("[pass]", "[cpu]", "[memory]", "[profile]", "[startup]",
                                          "[pacing]", "[cadence]")):
                for key, value, units in re.findall(r"(\w+)=([\d.]+)(ms)?", line):
                    if key == "frames":
                        continue
                    # CPU recording and GPU execution both report a UI time.
                    if line.startswith("[cpu]") and key == "ui":
                        key = "cpu_ui"
                    row[prefix + key + ("_ms" if units else "")] = float(value)
        if not {"total_ms", "cpu_ui_ms", "ui_ms", "peak_ws_kib", "samples", "slot_wait_ms"} <= row.keys():
            raise SystemExit(f"Profiling unavailable for {variant}")
        if not 0 < row["samples"] <= min(128, row["frames"]):
            raise SystemExit(f"Incorrect number of GPU samples for {variant}")
        if "timed" in row:
            times = [row[key+"_ms"] for key in ("p50","p95","p99","peak")]
            if row["timed"] != row["frames"] or sorted(times) != times:
                raise SystemExit(f"Invalid frame-time samples for {variant}")
            if "peak_frame" in row:
                peak = sum(row[k+"_ms"] for k in ("peak_game","peak_recording","peak_submit"))
                if abs(row["peak_ms"]-peak)>.00025:
                    raise SystemExit(f"Inconsistent peak timing for {variant}")
                if args.interior_route and not (row["enter_ms"] and row["exit_ms"]):
                    raise SystemExit(f"Entry or exit wasn't timed for {variant}")
            if args.interior_route and (not row["near_door"] or row["door_peak_ms"] > row["peak_ms"]):
                raise SystemExit(f"Missing doorway frame measurements for {variant}")
        if "wall_p99_ms" in row:
            times = [row[key+"_ms"] for key in ("wall_p50", "wall_p95", "wall_p99", "wall_p999", "wall_peak")]
            if sorted(times) != times or not 0 <= row["over_30"] <= row["over_60"] <= row["frames"]:
                raise SystemExit(f"Inconsistent presentation intervals for {variant}")
        if "first_complete_ms" in row:
            if not row["first_complete_ms"] >= row["first_submit_ms"] >= row["boot_ms"] - 0.01:
                raise SystemExit(f"First-frame timing out of order for {variant}")
        if args.visit_route and "wall_enter_ms" in row:
            if not row["wall_enter_ms"] or row["exits"] and not row["wall_exit_ms"]:
                raise SystemExit(f"Missing timed visit crossings for {variant}")
        if visible and (row.get("display_visible") != 1 or row.get("display_interval") != 1):
            raise SystemExit(f"Visible VSync profiling unavailable for {variant}")
        if row.get("swap") != int(args.swap):
            raise SystemExit(f"Presentation mode mismatch for {variant}")
        if "presents" in row and row["presents"] != (row["frames"] if args.swap else 0):
            raise SystemExit(f"Incorrect number of presents for {variant}")
        if args.route and not args.visit_route and row.get("history_checks", 0):
            raise SystemExit(f"Unexpected stationary frames on the route for {variant}")
    return row


def summarize_profile(samples):
    stages = ("shadow_map", "prepass", "trace_setup", "shadow_rays", "gi_reflections",
              "shadow_filter", "gi_filter", "sky", "world", "characters", "outlines",
              "petals", "bloom", "composite", "ui")
    times = {key: median(r[key + "_ms"] for r in samples) for key in stages}
    print("  GPU passes (ms)  " + "  ".join(f"{key}={ms:.4f}" for key, ms in
                                           sorted(times.items(), key=lambda item: -item[1])))
    record = median(r["record_incl_wait_ms"] - r["slot_wait_ms"] - r.get("flip_wait_ms", 0)
                    for r in samples)
    wait = median(r["slot_wait_ms"] for r in samples)
    print(f"  CPU (ms)  record={record:.4f}  slot_wait={wait:.4f}")
    if all("p99_ms" in r for r in samples):
        print("  Update through submission (ms)  " + "  ".join(
            f"{k}={median(r[k + '_ms'] for r in samples):.4f}" for k in ("p50","p95","p99","peak","door_peak")))
    if all("wall_p999_ms" in r for r in samples):
        print("  Submission intervals (ms)  " + "  ".join(
            f"{k}={median(r['wall_' + k + '_ms'] for r in samples):.4f}" for k in ("p50","p99","p999","peak")))
        slow = sum(int(r["over_60"]) for r in samples)
        very_slow = sum(int(r["over_30"]) for r in samples)
        print(f"  Long intervals  >16.67 ms={slow}  >33.33 ms={very_slow}  frames={sum(r['frames'] for r in samples)}")
        if "entries" in samples[0]:
            print("  Longest crossing interval (ms)  " + "  ".join(
                f"{k}={max(r['wall_' + k + '_ms'] for r in samples):.4f}"
                for k, count in (("enter", "entries"), ("exit", "exits")) if samples[0][count]))
    if all("first_complete_ms" in r for r in samples):
        print(f"  First frame complete (ms)  {median(r['first_complete_ms'] for r in samples):.2f}")
    if samples[0].get("swap"):
        present = median(r["present_ms"] for r in samples)
        blocked = median(r["flip_wait_ms"] if r.get("async_flip") else r["present_ms"] for r in samples)
        print(f"  Presentation (ms)  API={present:.4f}  main_thread={blocked:.4f}")
        if all(r.get("display_visible") for r in samples):
            if all("display_wait_ms" in r for r in samples):
                print(f"  Before-input display wait (ms)  {median(r['display_wait_ms'] for r in samples):.4f}")
            if all(r.get("display_stats") for r in samples):
                flips = sum(int(r["display_flips"]) for r in samples)
                refreshes = sum(int(r["display_refreshes"]) for r in samples)
                print(f"  DXGI counters  flips={flips}  refreshes={refreshes}  difference={refreshes-flips}")
            else:
                print("  DXGI refresh statistics unavailable on at least one launch.")
    memory = ("working_set", "peak_ws", "private", "upload", "peak_upload", "local", "nonlocal")
    print("  Memory (MiB)  " + "  ".join(
        f"{key}={median(r[key + '_kib'] for r in samples) / 1024:.3f}"
        for key in memory if all(key + "_kib" in r for r in samples)))


def summarize(rows):
    for variant, backend in dict.fromkeys((r["variant"], r["backend"]) for r in rows):
        samples = [r for r in rows if r["variant"] == variant and r["backend"] == backend]
        parts = []
        for field in ("frame_ms", "fps", "trace_ms", "dxr_dispatch_ms", "working_set_kib"):
            values = [float(r[field]) for r in samples if r[field] != ""]
            if len(values) == len(samples):
                parts.append(f"{field}={median(values):.4f}")
        print(f"{rows[0]['resolution']} {variant} {backend} median  " + "  ".join(parts))
        if "total_ms" in samples[0]:
            summarize_profile(samples)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--scene", type=Path, help="Scene path relative to each build root")
    parser.add_argument("--arrival", help="Named gameplay entry in the selected scene")
    parser.add_argument("--gpu", choices=["high", "system"], default="high")
    parser.add_argument("--quality", choices=["full", "balanced"], default="full")
    parser.add_argument("--pairs", type=int, default=3)
    parser.add_argument("--start-pair", type=int, default=1,
                        help="Continue pair numbering and launch order in a separate CSV")
    parser.add_argument("--frames", type=int, help="Defaults to 360, or the full route length for a visit")
    parser.add_argument("--baseline", type=Path, action="append", default=[],
                        help="Saved build with separate shaders, DXIL and assets. Repeat for a three-way test.")
    parser.add_argument("--different-geometry", action="store_true",
                        help="Allow draw/triangle changes between scene revisions, keeping identical cameras")
    parser.add_argument("--resolution", choices=["720p", "1080p", "both"], default="both")
    camera = parser.add_mutually_exclusive_group()
    camera.add_argument("--visit-route", action="store_true",
                        help="Replay a complete bakery, house, palace, observatory or multi-building bridge visit")
    camera.add_argument("--interior-route", action="store_true",
                        help="Walk into the requested building and back out, turning twice per 600 frames")
    camera.add_argument("--route", action="store_true", help="Run the fixed gameplay input sequence")
    presentation = parser.add_mutually_exclusive_group()
    presentation.add_argument("--swap", action="store_true", help="Profile uncapped DXGI presentation in a hidden window")
    presentation.add_argument("--display", action="store_true", help="Profile a visible game window with VSync and the HUD")
    camera.add_argument("--moving", action="store_true", help="Use the moving title camera")
    parser.add_argument("--profile", action="store_true", help="Include CPU, pass and memory counters")
    parser.add_argument("--backend", choices=["compute", "dxr", "both"], default="both",
                        help="Backends to compare when --baseline is set")
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    visit_frames = 4080 if args.arrival == "bridge" else 960
    if args.frames is None:
        args.frames = visit_frames if args.visit_route else 360
    if args.visit_route:
        if args.arrival not in ("bakery", "house", "palace", "observatory", "bridge") or args.frames != visit_frames:
            parser.error("--visit-route needs --arrival bakery|house|palace|observatory (960 frames) or bridge (4080 frames)")
        args.route = True
    if args.interior_route:
        if not args.arrival or args.frames % 600:
            parser.error("--interior-route requires --arrival and a multiple of 600 frames")
        args.route = True
    if args.arrival and args.moving:
        parser.error("--arrival selects gameplay and cannot use the title camera")
    if args.display:
        args.swap = True
    if args.swap:
        args.profile = True
    if args.start_pair < 1:
        parser.error("--start-pair must be positive.")
    if args.pairs < 1 or args.frames < 4:
        parser.error("Use at least one pair and four frames so the GPU has a warmup period.")
    if not EXE.exists():
        parser.error("Run build.cmd first.")
    if args.different_geometry and (not args.baseline or not args.route):
        parser.error("--different-geometry requires --baseline and the deterministic --route.")
    if not args.baseline and args.backend != "both":
        parser.error("--backend selects a workload for --baseline.")
    if len(args.baseline) > 2:
        parser.error("Use at most two saved builds.")
    if not args.output:
        name = "renderer-comparison.csv" if args.baseline else "tracers.csv"
        args.output = ROOT / "build" / name
    backends = ("compute", "dxr") if args.backend == "both" else (args.backend,)
    builds = []
    for path in args.baseline:
        base = path.resolve()
        old = base / EXE.name
        if not old.is_file() or not (base / "shaders/common.hlsli").is_file() or not (base / "assets").is_dir():
            parser.error("Provide the original executable, shaders and assets together in --baseline.")
        api = "D3D11" if (base / "shaders/rt_guides.hlsl").is_file() else "D3D12"
        builds.append((base.name, old, base, api))
    builds.append(("d3d12", EXE, ROOT, "D3D12"))
    if len({item[0] for item in builds}) != len(builds):
        parser.error("Give saved builds distinct directory names.")
    if args.baseline:
        comparisons = [[(b, *build) for build in builds] for b in backends]
    else:
        comparisons = [[(b, *builds[0]) for b in backends]]
    rows = []
    for size in [(1280, 720), (1920, 1080)]:
        if args.resolution not in ("both", f"{size[1]}p"):
            continue
        for modes in comparisons:
            group = []
            for pair in range(args.start_pair, args.start_pair + args.pairs):
                # Balance launch position over all six permutations of three builds.
                shift = ((pair - 1) // 2) % 3 if len(modes) == 3 else 0
                order = modes[shift:] + modes[:shift]
                for mode in order if pair % 2 else reversed(order):
                    row = measure(args, pair, size, *mode)
                    if rows and rows[0]["adapter"] != row["adapter"]:
                        raise SystemExit("Adapter changed during comparison.")
                    keys = ("draws", "triangles", "warmup", "frames")
                    if args.display:
                        keys += ("display_interval", "display_refresh_hz")
                    if args.route:
                        keys += ("camera", "moving_frames", "total_draws", "total_triangles")
                    if args.interior_route or args.visit_route:
                        keys += ("entries", "exits", "indoor", "enclosed")
                    if args.different_geometry:
                        # Keep the complete route and backend checks. Only the
                        # scene geometry is allowed to differ across builds.
                        same_size = [r for r in rows if r["resolution"] == row["resolution"]]
                        if same_size and any(row[k] != same_size[0][k] for k in ("camera", "warmup", "frames")):
                            raise SystemExit(f"Camera or timing mismatch for {row['variant']}")
                        reference = next((r for r in same_size if r["variant"] == row["variant"]), None)
                    else:
                        reference = group[0] if group else None
                    if reference and any(row[key] != reference[key] for key in keys):
                        raise SystemExit("Frame workload changed during comparison.")
                    rows.append(row)
                    group.append(row)
            summarize(group)
    with args.output.open("w", newline="", encoding="utf-8") as file:
        writer = csv.DictWriter(file, fieldnames=list(dict.fromkeys(key for row in rows for key in row)))
        writer.writeheader()
        writer.writerows(rows)
    print(f"Saved {args.output}")


if __name__ == "__main__":
    main()
