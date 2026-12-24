"""Exercise portable shaders and adapter-local pipeline recovery in disposable installs."""
import argparse
from pathlib import Path
import re
import shutil
import struct
import subprocess
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build"
ENGINE = BUILD / "ZeroAnimeEngine.exe"


def execute(exe, args, cwd=ROOT, success=True):
    run = subprocess.run([str(exe), *args], cwd=cwd, stdout=subprocess.PIPE,
                         stderr=subprocess.STDOUT, text=True, errors="replace", timeout=180)
    if (run.returncode == 0) != success:
        raise RuntimeError(run.stdout)
    return run.stdout


def install(path, kernels=True):
    exe = path / ENGINE.name
    shutil.copyfile(ENGINE, exe)
    if kernels and (BUILD / "dxr").is_dir():
        shutil.copytree(BUILD / "dxr", path / "dxr")
    return exe


def portable():
    with TemporaryDirectory(prefix="Shader test ", dir=BUILD) as temp:
        path = Path(temp)
        exe = install(path, kernels=False)
        shutil.copytree(ROOT / "shaders", path / "shaders")
        cache = path / "shader-cache"

        def bake(success=True):
            log = execute(exe, ["--bake-shaders"], cwd=path, success=success)
            if not success:
                assert "HLSL failed" in log, log
                return None
            files = {f.name: f.read_bytes() for f in cache.glob("*.bin")}
            assert files and f"[bake] stages={len(files)}" in log.splitlines(), log
            assert not list(cache.glob("*.tmp"))
            return files

        expected = bake()
        assert bake() == expected
        # Reusing the same stages from another installation must not even
        # touch the records. The shader compiler emits absolute #line paths.
        times = {f.name: f.stat().st_mtime_ns for f in cache.glob("*.bin")}
        execute(exe, ["--bake-shaders"], cwd=ROOT)
        assert times == {f.name: f.stat().st_mtime_ns for f in cache.glob("*.bin")}
        # Invalid size, checksum, header, key and trailing bytes are all misses.
        records = [cache / name for name in sorted(expected)]
        for file, corrupt in zip(records, (
                lambda b: b[:16] + struct.pack("<Q", 2**63) + b[24:],
                lambda b: b[:-1] + bytes([b[-1] ^ 1]),
                lambda b: b[:8], lambda b: b"\0"*8 + b[8:], lambda b: b + b"\0")):
            file.write_bytes(corrupt(expected[file.name]))
        assert bake() == expected
        print(f"Recovered damaged shader records. All {len(expected)} bytecode files match.", flush=True)

        # A change in the leaf of the include graph must invalidate dependent stages.
        common = path / "shaders/common.hlsli"
        old = common.read_bytes()
        nested = common.with_name("test_dependency.hlsli")
        nested.write_text("float test_value() { return 1.0; }\n")
        common.write_bytes(old + b'\n#include "test_dependency.hlsli"\n')
        one = bake()
        nested.write_text("float test_value() { return 0.25; }\n")
        two = bake()
        changed = sum(one[name] != two[name] for name in one)
        assert changed, "Nested include edits did not invalidate portable records"
        nested.write_text("#error Deliberate invalid shader\n")
        bake(success=False)
        assert two == {f.name: f.read_bytes() for f in cache.glob("*.bin")}
        common.write_bytes(old)
        assert bake() == expected
        print(f"Include change invalidated {changed} stages. Failed compilation preserved the prior data.", flush=True)


def play(exe, args, backend, expected=None):
    cmd = ["--scene", args.scene, "--rt", "full", "--rt-backend", backend, "--gpu", args.gpu,
           "--width", "640", "--height", "360", "--profile", "--play", "--frames", "40"]
    log = execute(exe, cmd)
    assert f"rt=full backend={expected or backend} " in log, log
    stats = re.search(r"\[pipelines\] reused=(\d+) total=(\d+) cache=(\w+)", log)
    return (int(stats[1]), int(stats[2]), stats[3]) if stats else None


def driver(args):
    with TemporaryDirectory(prefix="PSO test ", dir=BUILD) as temp:
        path = Path(temp)
        exe = install(path)
        cache = path / "shader-cache"
        result = play(exe, args, args.backend)
        if result is None or result[2] == "uncached":
            print("Adapter has no usable pipeline library. Verified normal compilation.")
        else:
            assert result[0] == 0 and result[2] == "saved", result
            count = result[1]
            assert play(exe, args, args.backend) == (count, count, "hit")
            library, = cache.glob("*.psolib")
            data = library.read_bytes()
            for broken in (data[:31], b"\0"*8 + data[8:]):
                library.write_bytes(broken)
                assert play(exe, args, args.backend) == (0, count, "saved")
                assert play(exe, args, args.backend) == (count, count, "hit")
            assert not list(cache.glob("*.tmp"))
            print(f"Pipeline library recovered from truncation and stale key. Reused {count}/{count} pipelines.")
    with TemporaryDirectory(prefix="No cache ", dir=BUILD) as temp:
        path = Path(temp)
        exe = install(path, kernels=False)
        # A file occupies the intended cache directory. Playback must still work.
        sentinel = path / "shader-cache"
        sentinel.write_bytes(b"keep")
        stats = play(exe, args, "auto", expected="compute")
        assert stats is None or stats[2] == "uncached", stats
        assert sentinel.read_bytes() == b"keep"
        print("Played on compute with no DXIL or writable cache directory.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--scene", default="assets/scenes/asterfall.zascene")
    parser.add_argument("--backend", choices=("dxr", "compute"), default="compute")
    parser.add_argument("--gpu", choices=("high", "system"), default="high")
    parser.add_argument("--driver-only", action="store_true")
    args = parser.parse_args()
    if not args.driver_only:
        portable()
    driver(args)
