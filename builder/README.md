# ZeroAnimeEngine Blender 5.2 Anime Asset Studio

Reusable parametric pipeline exporting anime-ready binary assets (`.zamesh`, `.zarig`, `.zaanim`, `.zatex`, `.zascene`) matching `docs/FORMATS.md` and `include/za_asset.h`.

## Scripts

- `za_export.py`: Exact packed binary writers, Blender Z-up to engine RH Y-up conversion, position-welded `smooth_normal` baking for crack-free outlines, ellipsoidal anime face normal smoothing, vertex AO, and 4-bone weight normalization.
- `anime_textures.py`: Painterly Horimiya `.zatex` generator (`T_Eyes`, `T_Foliage`, `T_Signs`, `T_Wall`, `T_Roof`, `T_Road`, `T_Asphalt_Lane`, `T_Sidewalk`, `T_Wood`, `T_Brick`, `T_Window`, `T_White`). Uses `PIL` + `YuGothB.ttc` when run under system Python, with a pure-NumPy fallback inside Blender.
- `anime_char_builder.py`: Exports 4 rigged Horimiya characters (`renji`, `haru`, `nao`, `hana`) from local CC0 VRoid GLB sources with compact restyled 1024×1024 texture atlases, centered jewel eye textures, reduced canonical humanoid rigs (<= 42 bones), and per-character `.zaanim` clips (`idle`, `walk`, `run`, `wave`, `talk`).
- `anime_city_builder.py`: Exports walkable **Nagisa Town** (`nagisa_town.zascene` + modular `.zamesh` files): Nagisa Academy courtyard and glass rotunda, brick entrance gate, Shiozaka sloped lane, Café Yunagi, Umikaze Ramen with glowing lanterns, vending machine, postbox, utility poles with catenary cables, seaside promenade railing, stylized ocean, harbor Ferris wheel silhouette, and misty Mt. Fuji.
- `build_all.py`: Entry point invoked by `Rebuild Assets.cmd`.

## Asterfall

Run `Rebuild Asterfall.cmd` from the engine root with Python, NumPy and Pillow. The city builder derives four city rigs with wearable accessories from the shipped characters and reuses their clips and textures. The [city guide](../docs/ASTERFALL.md) describes the project structure, example views and output formats.

- `build_asterfall.py` assembles the street plan, residents and cameras. The `asterfall_*.py` modules model the two districts, build painted surfaces and bake light and sky data.
- [Rooms and furnishings](../docs/ASTERFALL_INTERIORS.md) are shared by address and floor. The directory is rebuilt from the deployed scene. Run `python -B tools/check_buildings.py --step .08` for the clearance and connectivity checks.
- `Export Asterfall.cmd` converts the current mesh files to GLB, creates a packed Blender project with Blender 5.2 when available and verifies it by reopening it. Copy any edits out of `build/city` before regenerating these outputs.
- `python -B builder/package_asterfall.py --verify` packages the release executable, scene dependencies and shaders. Validation starts both backends in a clean extraction and requires a DXR-capable GPU.

## Usage

The repository includes both playable scenes and their runtime assets. To rebuild Asterfall only, run `Rebuild Asterfall.cmd` with Python, NumPy and Pillow. No source character models are needed for that step.

The full Blender rebuild below also imports three external GLBs. Put `sakurada-fumiriya.glb`, `hair-sample-male.glb` and `sendagaya-shino.glb` in `builder/raw/`, or set `ZA_CHARACTER_DIR` to the directory containing them. You can also put a path relative to `builder/` in `builder/characters.local.txt`. Git ignores both local paths. Set `ZA_PYTHON` if Blender needs a specific Python executable for Pillow and NumPy.

```cmd
"Rebuild Assets.cmd"
```

Verify packed struct sizes without running Blender:

```cmd
python builder\za_export.py
```
