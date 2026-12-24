"""Compare fixed-step RGB captures with a saved D3D12 build. Requires Pillow."""
import argparse
from pathlib import Path
import re
import subprocess
from tempfile import TemporaryDirectory

from PIL import Image, ImageChops

ROOT = Path(__file__).resolve().parents[1]
CASES = {
    "run": "--route --rt-backend compute --frames 126",
    "run_dxr": "--route --rt-backend dxr --frames 126",
    "turn": "--route --rt-backend compute --width 1920 --height 1080 --frames 264",
    "turn_dxr": "--route --rt-backend dxr --width 1920 --height 1080 --frames 264",
    "return": "--route --rt-backend compute --mood golden --rt balanced --width 903 --height 507 --frames 452",
    "return_dxr": "--route --rt-backend dxr --mood dusk --rt balanced --width 903 --height 507 --frames 452",
    "day": "--play --rt-backend compute --frames 360",
    "moving": "--rt-backend compute --frames 51",
    "golden": "--play --rt-backend dxr --mood golden --frames 120",
    "balanced": "--play --mood dusk --rt balanced --rt-backend compute --width 903 --height 507 --frames 81",
    "shadow_maps": "--rt off --frames 30",
    "compute1080": "--play --rt-backend compute --width 1920 --height 1080 --frames 96",
    "dxr1080": "--play --rt-backend dxr --width 1920 --height 1080 --frames 96",
}


def capture(exe, cwd, path, args):
    run = subprocess.run([exe, "--benchmark", "--shot", path, *args], cwd=cwd,
                         stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                         text=True, errors="replace", timeout=180)
    adapter = re.search(r"\[gfx\] adapter: (.+)", run.stdout)
    if run.returncode or not adapter or "[bench]" not in run.stdout or not path.is_file():
        raise SystemExit(f"Capture failed for {exe}\n{run.stdout}")
    if "--route" in args and "[route]" not in run.stdout:
        raise SystemExit(f"Build does not support --route: {exe}")
    with Image.open(path) as image:
        return adapter[1].strip(), image.convert("RGB")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--baseline", type=Path, default=ROOT / "build" / "motion-baseline")
    parser.add_argument("cases", nargs="*", help="Run selected cases. Default is all cases.")
    args = parser.parse_args()
    base = args.baseline.resolve()
    cases = args.cases or list(CASES)
    if any(name not in CASES for name in cases):
        parser.error("Choose from " + ", ".join(CASES))
    failed = False
    with TemporaryDirectory(dir=ROOT / "build") as directory:
        for index, name in enumerate(cases):
            flags = CASES[name].split()
            old_gpu, old = capture(base / "ZeroAnimeEngine.exe", base, Path(directory) / f"{index}-a.png", flags)
            new_gpu, new = capture(ROOT / "build" / "ZeroAnimeEngine.exe", ROOT, Path(directory) / f"{index}-b.png", flags)
            if old_gpu != new_gpu or old.size != new.size:
                raise SystemExit(f"{name} adapter or dimensions changed")
            diff = ImageChops.difference(old, new)
            if "--play" in flags or "--route" in flags:
                # The live FPS, frame time and RAM card (including its variable-width shadow).
                diff.paste((0, 0, 0), (diff.width - 620, 0, diff.width, 72))
            bounds = diff.getbbox()
            failed |= bounds is not None
            if bounds:
                bands = diff.split()
                errors = ImageChops.lighter(ImageChops.lighter(*bands[:2]), bands[2])
                changed = errors.width * errors.height - errors.histogram()[0]
                result = f"{changed} changed pixels in {bounds}, max {errors.getextrema()[1]}/255"
            else:
                result = "exact RGB match"
            print(f"{name} {new.width}x{new.height} {result}", flush=True)
    return int(failed)


if __name__ == "__main__":
    raise SystemExit(main())
