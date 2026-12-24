"""Package a Windows build with only the files needed to play Shiomi."""
import argparse
from pathlib import Path
import shutil
import struct
import subprocess
from tempfile import TemporaryDirectory
from zipfile import ZipFile, ZIP_DEFLATED

import za_export as za
from asterfall_catalog import export_catalog

ROOT = Path(__file__).resolve().parents[1]
SCENE = Path("assets/scenes/asterfall.zascene")
ARCHIVE = ROOT / "build/city/Shiomi-Windows.zip"

LAUNCHER = r"""@echo off
setlocal
cd /d "%~dp0"
"build\ZeroAnimeEngine.exe" --scene assets/scenes/asterfall.zascene %*
exit /b %ERRORLEVEL%
"""

GUIDE = r"""SHIOMI  /  ZeroAnimeEngine

Extract the entire folder and open Play Interiors.cmd for the city directory.
Open Play Shiomi.cmd to see the skyline and start on Starwater Bridge.
Windows x64, AVX2 and Direct3D 12 are required. The game uses DXR when
available and automatically falls back to compute ray tracing.

Press E near a resident to talk. Press E again to advance or Esc to leave.
The score follows your location and the time of day. Use --no-sound to mute.
Set individual volumes from 0 to 100 with --music, --voices, --effects or --ambience.

Keep the build, shaders and assets folders together. The game ships with
precompiled shader bytecode. On first launch the graphics driver creates
its own pipeline cache in build\shader-cache when the folder is writable.
If you delete the cache, the next launch needs extra time to rebuild it.

CHOOSE A BUILDING
Select a roof on the map or a row in the list, or type the address number.
Backspace corrects a digit. Press Enter to start at that building's door.
Left and Right change districts. Up and Down or the mouse wheel change
addresses. Hold Shift to step by ten. Building-directory.csv lists the
address, host, entrance, lift floors and start command for every building.

While walking, press M and select another door to track it on foot. Select
the same one to clear the pin. The visit count lasts for this play session.
To start at a different door, press Esc to return to the title, then M.

GO INSIDE
Walk up to the door. It opens automatically and you can walk straight through.
Use V for a first-person view of the shelves, counters and stairways. E talks
to hosts and advances the conversation. Walk into a lift cab and use R or F
to cycle floors. E takes you to the chosen floor, initially the top from the
lobby and the lobby from upstairs. Let the doors open before walking out.

WHERE TO START
001  Dawn Bakery            Meet Marin at the pastry counter.
006  The Lark Inn           Walk up the stairs to the guest suite.
008  Hearth House           Visit the fireplace, kitchen and sleeping loft.
019  Hearth House           Visit another loft, above the market on Astral Steps.
035  Hall of the Morning Star   Climb the royal dais and meet Regent Lio.
049  Nova Records           Take the lift to Studio B.
077  Meridian Observatory   Look out over the city from the upper deck.
223  Skyline Apartment      Find the arcade and the glass garden.

CONTROLS
Move with WASD, ZQSD or the arrow keys. Hold Shift to run. Space jumps.
Drag the mouse to look around. Scroll to zoom. C recenters the camera.
Change the light with 1, 2 or 3. Esc returns to the menu.
Press F2 for Photo Mode. Use Left and Right for scenic views, C for orbit,
Tab for the free camera and Enter to save a clean PNG inside build.
F1 shows help, F3 shows performance and F4 switches ray tracing on or off.

POWERSHELL
& '.\Play Interiors.cmd' --width 1920 --height 1080
& '.\Play Shiomi.cmd' --arrival palace
& '.\Play Shiomi.cmd' --arrival 049
"""


def runtime_files():
    yield Path("build/ZeroAnimeEngine.exe")
    for entry in ("cs_rt_shadow", "cs_rt_gi_refl"):
        yield Path(f"build/dxr/{entry}.v2.dxil")
    for file in sorted((ROOT / "shaders").glob("*.hlsl*")):
        if file.suffix in (".hlsl", ".hlsli"):
            yield file.relative_to(ROOT)
    yield Path('assets/audio/shiomi.zabank')
    yield Path('assets/audio/events.zabank')
    yield SCENE
    with open(ROOT / SCENE, "rb") as f:
        header = struct.unpack(za._FMT_SCENE_HDR, f.read(struct.calcsize(za._FMT_SCENE_HDR)))
        if header[:2] != (za.ZA_MAGIC_SCENE, za.ZA_ASSET_VERSION) or not header[11] & za.ZA_SCENE_ASTERFALL:
            raise ValueError("Invalid Shiomi scene")
        for _ in range(sum(header[2:6])):
            name, = struct.unpack(za._FMT_REF, f.read(struct.calcsize(za._FMT_REF)))
            path = Path(name.split(b"\0", 1)[0].decode("utf-8"))
            if not path.parts or path.parts[0] != "assets" or ".." in path.parts:
                raise ValueError(f"Unexpected reference {path}")
            yield path


def add_portable_stages(package):
    # Compile alongside a fresh executable. Cached files left by deleted shaders,
    # adapter-specific libraries and other local artifacts must never ship.
    with TemporaryDirectory(prefix="Shiomi shaders ", dir=ARCHIVE.parent) as temp:
        path = Path(temp)
        exe = path / "ZeroAnimeEngine.exe"
        shutil.copyfile(ROOT / "build" / exe.name, exe)
        run = subprocess.run([str(exe), "--bake-shaders"], cwd=ROOT, timeout=180,
                             text=True, errors="replace", stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        stages = sorted((path / "shader-cache").glob("*.bin"))
        if run.returncode or not stages or f"[bake] stages={len(stages)}" not in run.stdout.splitlines():
            raise RuntimeError(f"Unable to package all portable shaders\n{run.stdout}")
        for stage in stages:
            package.write(stage, f"Shiomi/build/shader-cache/{stage.name}")
        print(f"Precompiled {len(stages)} portable shader stages")


def check_playback(cwd, backend, name, *options, crossings=None):
    launcher = "Play Interiors.cmd" if name == "directory" else "Play Shiomi.cmd"
    shot = f"build/{name}.png"
    command = ["cmd.exe", "/d", "/c", launcher, "--benchmark", "--rt-backend", backend,
               "--shot", shot, *options]
    run = subprocess.run(command, cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                         text=True, errors="replace", timeout=180)
    expected = "compute" if backend == "auto" else backend
    if run.returncode or f"backend={expected}" not in run.stdout or not (cwd / shot).is_file():
        raise RuntimeError(run.stdout)
    if crossings:
        entries, exits = crossings
        if f"[interior] entered={entries} exited={exits}" not in run.stdout:
            raise RuntimeError(run.stdout)
    if "--visit-route" in options and f"[visit] route={name}" not in run.stdout:
        raise RuntimeError(run.stdout)
    print(f"Verified {name} on {expected} in a clean extraction")


def verify(archive):
    with ZipFile(archive) as package:
        for name in ("shiomi", "events"):
            item = f"Shiomi/assets/audio/{name}.zabank"
            if package.read(item) != (ROOT / "assets/audio" / (name+".zabank")).read_bytes():
                raise RuntimeError(f"Damaged audio bank {name}")
        print("Verified both runtime audio banks")
    # First check automatic fallback without the optional hardware bytecode.
    with TemporaryDirectory(prefix="Shiomi test ", dir=archive.parent) as temp:
        dest = Path(temp)
        cwd = dest / "Shiomi"
        with ZipFile(archive) as package:
            kernels = [n for n in package.namelist() if n.endswith(".dxil")]
            package.extractall(dest, [n for n in package.namelist() if n not in kernels])
            cache = cwd / "build/shader-cache"
            if list(cache.glob("*.psolib")):
                raise RuntimeError("Driver pipeline libraries cannot be distributed")
            records = {p.name: p.read_bytes() for p in cache.glob("*.bin")}
            check_playback(cwd, "auto", "fallback", "--view", "studio", "--no-hud", "--frames", "36")
            if not records or records != {p.name: p.read_bytes() for p in cache.glob("*.bin")}:
                raise RuntimeError("Portable shaders changed on first launch after extraction")
            print(f"Verified {len(records)} shader records in a different installation directory")
            package.extractall(dest, kernels)
        check_playback(cwd, "dxr", "directory", "--frames", "36")
        check_playback(cwd, "compute", "gate", "--view", "gate", "--no-hud", "--frames", "36")
        for backend, name in (("dxr", "bakery"), ("compute", "house")):
            check_playback(cwd, backend, name, "--interior-route", "--arrival", name,
                           "--frames", "600", crossings=(1, 1))
        for backend, name in (("dxr", "observatory"), ("compute", "palace"), ("dxr", "bridge")):
            check_playback(cwd, backend, name, "--visit-route", "--arrival", name,
                           crossings=(3, 2) if name == "bridge" else (1, 0))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--verify", action="store_true",
                        help="Run both packaged render paths. Requires DXR hardware.")
    args = parser.parse_args()
    ARCHIVE.parent.mkdir(parents=True, exist_ok=True)
    temp = ARCHIVE.with_suffix(".partial.zip")
    catalog = ROOT / "build/doors/Building-directory.csv"
    export_catalog(ROOT/SCENE, catalog)
    with ZipFile(temp, "w", ZIP_DEFLATED, compresslevel=6) as package:
        for path in dict.fromkeys(runtime_files()):
            package.write(ROOT / path, "Shiomi/" + path.as_posix())
        add_portable_stages(package)
        package.writestr("Shiomi/Play Shiomi.cmd", LAUNCHER.replace("\n", "\r\n"))
        package.write(ROOT / "Play Interiors.cmd", "Shiomi/Play Interiors.cmd")
        package.write(catalog, "Shiomi/" + catalog.name)
        package.writestr("Shiomi/Read me.txt", GUIDE.replace("\n", "\r\n"))
    if args.verify:
        verify(temp)
    temp.replace(ARCHIVE)
    print(f"Packaged {ARCHIVE.name} ({ARCHIVE.stat().st_size/1048576:.1f} MiB)")


if __name__ == "__main__":
    main()
