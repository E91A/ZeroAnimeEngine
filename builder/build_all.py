import importlib.util
import os
import shutil
import subprocess
import sys
from pathlib import Path

BUILDER_DIR = os.path.dirname(os.path.abspath(__file__))
ENGINE_ROOT = os.path.dirname(BUILDER_DIR)
sys.path.insert(0, BUILDER_DIR)

from za_export import verify_struct_sizes
from anime_textures import build_all_textures
from anime_char_builder import build_all_characters
from anime_city_builder import build_nagisa_town


def _run_textures(tex_dir):
    # Prefer system Python with PIL so Japanese typography renders cleanly on T_Signs.
    candidates = [
        os.environ.get("ZA_PYTHON"),
        os.path.expandvars(r"%LOCALAPPDATA%\Programs\Python\Python313\python.exe"),
        shutil.which("python"),
    ]
    for exe in candidates:
        if not exe or not os.path.exists(exe):
            continue
        if os.path.normcase(exe) == os.path.normcase(sys.executable):
            continue
        probe = subprocess.run([exe, "-c", "import PIL, numpy"], capture_output=True)
        if probe.returncode == 0:
            script = os.path.join(BUILDER_DIR, "anime_textures.py")
            subprocess.run([exe, "-B", script, tex_dir], check=True)
            return exe
    build_all_textures(tex_dir)
    return None


def main():
    verify_struct_sizes()
    tex_dir = os.path.join(ENGINE_ROOT, "assets", "textures")
    os.makedirs(tex_dir, exist_ok=True)
    python = _run_textures(tex_dir)
    build_all_characters(ENGINE_ROOT)
    build_nagisa_town(ENGINE_ROOT)
    if python:
        script = os.path.join(BUILDER_DIR, "build_asterfall.py")
        subprocess.run([python, "-B", script, "--root", ENGINE_ROOT], check=True)
    elif importlib.util.find_spec('PIL'):
        from build_asterfall import build
        build(Path(ENGINE_ROOT))
    else:
        print('[warning] Asterfall requires Pillow. Run Rebuild Asterfall.cmd with system Python.')
    print("ZeroAnimeEngine asset build complete!")


if __name__ == "__main__":
    main()
