# ZeroAnimeEngine Binary Formats (v1)

All multi-byte values are little-endian IEEE 754 floats or two's-complement integers, packed with zero padding (`#pragma pack(push, 1)`). No pointers are stored on disk.

## Coordinate & Rendering Conventions

- **Engine World Space**: Right-handed Y-up, 1 unit = 1 meter. `+X` right, `+Y` up, `-Z` forward/north (facing Mt. Fuji and the ocean). `yaw = 0` faces `-Z`; positive yaw rotates CCW around `+Y` (`fwd = (-sin(yaw), 0, -cos(yaw))`, `right = (cos(yaw), 0, -sin(yaw))`).
- **Blender Z-Up Conversion**: `(x, y, z)_blender -> (x, z, -y)_engine` (determinant `+1`, preserves CCW triangle winding).
- **Matrices**: Column-major `float m[16]` where element `(row, col)` is `m[col * 4 + row]`, column vectors (`M * v`), translation in `m[12..14]`. Matches HLSL SM5.0 default `float4x4` `cbuffer` layout with zero transpose.
- **Clip Space & Winding**: D3D12 depth `[0, 1]` (`RH_ZO`), front faces are CCW (`FrontCounterClockwise = TRUE`). Inverted-hull outlines cull front faces.
- **Texture UVs**: Origin `(0, 0)` at top-left, row-major top-to-bottom RGBA8 pixels. Flip `v = 1.0 - v_blender` during export.
- **Packed Smooth Normals**: `i16[4]` normalized signed 16-bit (`DXGI_FORMAT_R16G16B16A16_SNORM`), encoded as `round(clamp(v, -1, 1) * 32767)` with `w = 0`. Welded across split UV/material seams so outlines never crack.

## `.zamesh` (`ZAM1` = `0x314D415A`)

Static environment, prop, foliage, and water meshes.

| Section | Type | Size |
|---|---|---|
| Header | `za_mesh_header` | 64 bytes |
| Vertices | `za_mesh_vertex[vertex_count]` | 48 bytes each |
| Indices | `u32[index_count]` | 4 bytes each |
| Submeshes | `za_mesh_submesh[submesh_count]` | 64 bytes each |

- `za_mesh_header`: `u32 magic, version, vertex_count, index_count, submesh_count, flags; f32 aabb_min[3], aabb_max[3]; char level_name[16]`.
- `za_mesh_vertex` (48 B): `f32 pos[3]; f32 normal[3]; i16 smooth_normal[4]; f32 uv[2]; u8 color[4]; u8 mat_type, outline_w, ao, flags`.
- `za_mesh_submesh` (64 B): `u32 index_offset, index_count, mat_type, flags; f32 tint[4]; char tex_name[32]`.
- `mat_type` (`za_mat_type`): `0=default, 1=wall, 2=roof, 3=road, 4=brick, 5=glass, 6=emissive, 7=foliage, 8=water, 9=sign, 10=metal, 11=prop, 12=terrain, 13=facade, 14=arc, 15=neon, 16=curtain wall`. Facade and curtain wall textures use alpha to mark windows. Neon textures encode light intensity in alpha.
- `tex_name`: relative texture path stem/name inside `assets/textures/` (empty string if untextured).

## `.zarig` (`ZAR1` = `0x3152415A`)

Skinned anime character mesh with up to `ZA_MAX_BONES = 128` bones.

| Section | Type | Size |
|---|---|---|
| Header | `za_rig_header` | 128 bytes |
| Vertices | `za_rig_vertex[vertex_count]` | 56 bytes each |
| Indices | `u32[index_count]` | 4 bytes each |
| Bones | `za_rig_bone[bone_count]` | 144 bytes each |
| Submeshes | `za_mesh_submesh[submesh_count]` | 64 bytes each |

- `za_rig_header`: `u32 magic, version, vertex_count, index_count, bone_count, submesh_count; f32 garment_half_width, height; u32 flags; f32 aabb_min[3], aabb_max[3]; za_rig_palette palette; u32 hair_style, face_flags, eye_variant, reserved[8]`.
- `za_rig_palette` (24 B): six `u8[4]` RGBA8 colors (`hair_color`, `skin_color`, `cloth_color`, `trim_color`, `eye_color`, `shoe_color`).
- `za_rig_vertex` (56 B): `f32 pos[3]; f32 normal[3]; i16 smooth_normal[4]; f32 uv[2]; u8 color[4]; u8 bones[4]; u8 weights[4]; u8 part_id, outline_w, ao, flags`.
- `weights[4]` sum to `255`. Set `outline_w = 0` on inner eyes, brows, lashes, and mouth.
- `part_id` (`za_part_id`): `0=skin, 1=face, 2=eye, 3=brow_lash, 4=mouth, 5=hair, 6=cloth_main, 7=cloth_trim, 8=cloth_bottom, 9=shoe, 10=accessory`.
- `za_rig_bone` (144 B): `char name[32]; i32 parent; f32 bind_pos[3], bind_rot[4], bind_scale[3]; u32 flags; f32 inv_bind[16]`. `bind_rot` is `(x, y, z, w)`.

## `.zaanim` (`ZAA1` = `0x3141415A`)

Sampled skeletal animation clip with optional facial curves.

| Section | Type | Size |
|---|---|---|
| Header | `za_anim_header` | 64 bytes |
| Bone Names | `char[bone_count][32]` | 32 bytes each |
| Keyframes | `za_trs[frame_count * bone_count]` | 40 bytes each |
| Face Curves | `za_face_frame[frame_count]` | 16 bytes each (optional) |

- `za_anim_header`: `u32 magic, version; char name[32]; f32 fps; u32 frame_count, bone_count, flags, reserved[2]`.
- Keyframe index is `frame * bone_count + bone`.
- `za_trs` (40 B): `f32 pos[3], rot[4], scale[3]` (`rot` is `(x, y, z, w)`).
- `flags`: `1=LOOP`, `2=HAS_FACE`.
- `za_face_frame` (16 B): `f32 blink, smile, mouth_open, blush`.

## `.zatex` (`ZAT1` = `0x3154415A`)

Raw uncompressed RGBA8 texture ready for direct D3D12 upload and mip generation.

| Section | Type | Size |
|---|---|---|
| Header | `za_tex_header` | 32 bytes |
| Pixels | `u8[data_bytes]` | `width * height * 4` |

- `za_tex_header`: `u32 magic, version, width, height, flags, mip_count, data_bytes, reserved`.
- `flags`: `1=SRGB`, `2=CLAMP`, `4=CUTOUT`, `8=NO_MIPS`.

## `.zascene` (`ZAS1` = `0x3153415A`)

Playable town scene manifest and collision geometry.

| Section | Type | Size |
|---|---|---|
| Header | `za_scene_header` | 128 bytes |
| Mesh Refs | `za_asset_ref[mesh_count]` | 64 bytes each |
| Texture Refs | `za_asset_ref[tex_count]` | 64 bytes each |
| Rig Refs | `za_asset_ref[rig_count]` | 64 bytes each |
| Anim Refs | `za_asset_ref[anim_count]` | 64 bytes each |
| Instances | `za_scene_instance_desc[instance_count]` | 80 bytes each |
| Characters | `za_scene_char_desc[char_count]` | 224 bytes each |
| Colliders | `za_scene_collider[collider_count]` | 32 bytes each |
| Ramps | `za_scene_ramp[ramp_count]` | 48 bytes each |
| Cameras | `za_scene_camera_desc[camera_count]` | 64 bytes each |
| Optional building directory | `za_scene_room[room_count]` | 96 bytes each |

- `za_scene_header`: `u32 magic, version, mesh_count, tex_count, rig_count, anim_count, instance_count, char_count, collider_count, ramp_count, camera_count, flags; f32 sun_dir[3][3], spawn_pos[3], spawn_yaw, water_level; u32 mood_default, player_char_index, room_count, reserved[3]`.
- `za_asset_ref` (64 B): null-terminated UTF-8 path relative to engine root (e.g. `assets/meshes/school.zamesh`).
- `za_scene_instance_desc` (80 B): `f32 model[16]; u32 mesh_idx, tex_override_idx; u8 tint[4]; u32 flags`. `tex_override_idx = 0xFFFFFFFF` keeps submesh textures. Flags: `1=CAST_SHADOW`, `2=NO_OUTLINE`, `4=SWAY`, `8=WATER`, `16=SCENERY`, `32=RAIL`, `64=AIRSHIP`, `128=INTERIOR`, `256=DOORS`, `512=LIFT`, `1024=FRONTAGE`.
- `za_scene_char_desc` (224 B): `char name[32]; u32 rig_idx, idle_anim_idx, walk_anim_idx, run_anim_idx, wave_anim_idx, talk_anim_idx; f32 pos[3], yaw; u32 role_flags, archetype; char dialogue[128]; f32 walk_m, walk_mps; u32 hair_rgb, coat_rgb`. Missing anim slots use `0xFFFFFFFF`. Dialogue lines may be separated with `|`.
- `za_scene_collider` (32 B): `f32 min[3], max[3]; u32 flags, reserved`.
- `za_scene_ramp` (48 B): `f32 min_x, min_z, max_x, max_z, y00, y10, y01, y11; u32 flags, reserved[3]` (`y00` at `(min_x, min_z)`, `y10` at `(max_x, min_z)`, `y01` at `(min_x, max_z)`, `y11` at `(max_x, max_z)`).
- `za_scene_camera_desc` (64 B): `char name[32]; f32 eye[3], aim[3], fov_deg; u32 mood`.

### Asterfall and version 1 compatibility

All original records retain their offsets and sizes. Scene and mesh headers now use previously reserved space for the building count and optional lift destination labels. Older scenes with zero rooms end after their camera array.

- Scene flag `1=ASTERFALL` activates the city lighting, sky, street light map and named arrival choices. An `arrival_` camera supplies the horizontal spawn position and heading for its mood. The scenic camera selector skips these markers.
- The renderer draws `SCENERY` instances normally and leaves their triangles out of both static ray acceleration structures. `RAIL` and `AIRSHIP` pair with `SCENERY`. Their animated translations are relative to the stored model and move their culling bounds.
- Character role flags are `1=PLAYER`, `2=NPC`, `4=POSE_LOCK`, `8=RESIDENT` and `16=HOST`. Residents and hosts use the last 16 bytes formerly reserved. Movement follows the initial yaw for `walk_m` metres at `walk_mps` metres per second before reversing. Hair and coat use integer `0xRRGGBB` overrides. Other characters keep the rig palette.
- Collider flag `1=PLAYER_ONLY` blocks the player while allowing the camera boom to pass across low props. Flag `2=RAILING` lifts the orbit above bridge and canal railings as the camera approaches them.

### Building data

Scene flag `2=ROOMS` enables a directory immediately after the cameras. The room count is limited to 1024. The builder writes little-endian records with Python format `<32s13f2I2BH`. The user-facing address is the zero-based record index plus one.

| Field | Data | Meaning |
| --- | --- | --- |
| name | char[32] | Display name |
| min, max | 2 × f32[3] | Occupied world bounds in metres |
| door | f32[3] | Midpoint of the sill at street height |
| half_width, height | 2 × f32 | Clear opening from center to edge and from sill to lintel |
| nx, nz | 2 × f32 | Outward horizontal normal |
| first_instance, instance_count | 2 × u32 | Contiguous span of interior instances |
| flags, district | 2 × u8 | Building features and zero-based map district |
| wall_height_cm | u16 | Height of opaque exterior above the base in centimetres |

Exterior instances precede the sorted room spans. Flag `1=LIFT` orders the floors by ascending elevation with a moving cabin as the last instance. The last 16 bytes of a mesh header hold a null-terminated floor name where applicable. Flags `2=LOOKOUT`, `4=FRONT_WINDOW` and `8=MEZZANINE` identify a panoramic upper deck, a street-facing window and a loft in the ground mesh. Flag `16=TIMBER` selects wooden footsteps and enables an entrance chime at staffed wooden venues. The collider bit `4=CAMERA_ONLY` marks overhead clearances. Ramp bit `1=UPPER` keeps a stair or loft out of street-level ground queries.

The interpretation of the signed 16-bit `smooth_normal` field depends on the instance. For the shared door mesh, XYZ stores world travel divided by eight as signed normalized values. W stores the raw room index. For cabins, XYZ is the local travel vector. Floor and rug vertices use XY for normalized light atlas coordinates. Positive Z selects RG, negative selects BA and zero disables sampling. Attribute tables built at upload time preserve all 48 original vertex bytes.

The host and character masks in bits 8 to 15 of `role_flags` select matching wearable submeshes on the four Asterfall rigs. Submesh flags use the same mask. Eyelid coordinates are encoded in vertex color RG on marked eye surfaces. The original character assets and animation format are unchanged.
