import math
import os
import struct
import numpy as np

ZA_MAGIC_MESH = 0x314D415A
ZA_MAGIC_RIG = 0x3152415A
ZA_MAGIC_ANIM = 0x3141415A
ZA_MAGIC_TEX = 0x3154415A
ZA_MAGIC_SCENE = 0x3153415A
ZA_ASSET_VERSION = 1
ZA_MAX_BONES = 128

ZA_MAT_DEFAULT = 0
ZA_MAT_WALL = 1
ZA_MAT_ROOF = 2
ZA_MAT_ROAD = 3
ZA_MAT_BRICK = 4
ZA_MAT_GLASS = 5
ZA_MAT_EMISSIVE = 6
ZA_MAT_FOLIAGE = 7
ZA_MAT_WATER = 8
ZA_MAT_SIGN = 9
ZA_MAT_METAL = 10
ZA_MAT_PROP = 11
ZA_MAT_TERRAIN = 12
ZA_MAT_FACADE = 13
ZA_MAT_ARC = 14
ZA_MAT_NEON = 15
ZA_MAT_CURTAIN = 16

ZA_PART_SKIN = 0
ZA_PART_FACE = 1
ZA_PART_EYE = 2
ZA_PART_BROW_LASH = 3
ZA_PART_MOUTH = 4
ZA_PART_HAIR = 5
ZA_PART_CLOTH_MAIN = 6
ZA_PART_CLOTH_TRIM = 7
ZA_PART_CLOTH_BOTTOM = 8
ZA_PART_SHOE = 9
ZA_PART_ACCESSORY = 10

ZA_ANIM_FLAG_LOOP = 1 << 0
ZA_ANIM_FLAG_HAS_FACE = 1 << 1

ZA_TEX_SRGB = 1 << 0
ZA_TEX_CLAMP = 1 << 1
ZA_TEX_CUTOUT = 1 << 2
ZA_TEX_NO_MIPS = 1 << 3

ZA_INST_CAST_SHADOW = 1 << 0
ZA_INST_NO_OUTLINE = 1 << 1
ZA_INST_SWAY = 1 << 2
ZA_INST_WATER = 1 << 3
ZA_INST_SCENERY = 1 << 4
ZA_INST_RAIL = 1 << 5
ZA_INST_AIRSHIP = 1 << 6
ZA_INST_INTERIOR = 1 << 7
ZA_INST_DOORS = 1 << 8
ZA_INST_LIFT = 1 << 9
ZA_INST_FRONTAGE = 1 << 10
ZA_ROOM_LIFT = 1
ZA_ROOM_LOOKOUT = 2
ZA_ROOM_FRONT_WINDOW = 4
ZA_ROOM_MEZZANINE = 8
ZA_ROOM_TIMBER = 16
ZA_SCENE_ROOMS = 1 << 1

ZA_SCENE_ASTERFALL = 1 << 0
ZA_COLLIDER_PLAYER_ONLY = 1 << 0
ZA_COLLIDER_RAILING = 1 << 1

ZA_CHAR_PLAYER = 1 << 0
ZA_CHAR_NPC = 1 << 1
ZA_CHAR_RESIDENT = 1 << 3
ZA_CHAR_HOST = 1 << 4

ZA_INVALID_INDEX = 0xFFFFFFFF

_C_BL_TO_ENG = np.array([
    [1.0, 0.0, 0.0, 0.0],
    [0.0, 0.0, 1.0, 0.0],
    [0.0, -1.0, 0.0, 0.0],
    [0.0, 0.0, 0.0, 1.0],
], dtype=np.float32)

_FMT_MESH_HDR = "<6I6f16s"
_FMT_MESH_VERT = "<6f4h2f8B"
_FMT_SUBMESH = "<4I4f32s"
_FMT_RIG_PAL = "<24B"
_FMT_RIG_HDR = "<6I2fI6f24B11I"
_FMT_RIG_VERT = "<6f4h2f16B"
_FMT_RIG_BONE = "<32si10fI16f"
_FMT_ANIM_HDR = "<2I32sf5I"
_FMT_TRS = "<10f"
_FMT_FACE = "<4f"
_FMT_TEX_HDR = "<8I"
_FMT_REF = "<64s"
_FMT_SCENE_HDR = "<12I14f6I"
_FMT_INST = "<16f2I4BI"
_FMT_CHAR = "<32s6I4f2I128s2f2I"
_FMT_COLLIDER = "<6f2I"
_FMT_RAMP = "<8f4I"
_FMT_CAM = "<32s7fI"
_FMT_ROOM = "<32s13f2I2BH"


def _enc_name(text, size):
    raw = str(text or "").encode("utf-8")[: size - 1]
    return raw + b"\x00" * (size - len(raw))


def bl_to_eng_pos(v):
    return (float(v[0]), float(v[2]), float(-v[1]))


def bl_to_eng_dir(v):
    x, y, z = float(v[0]), float(v[2]), float(-v[1])
    ln = math.sqrt(x * x + y * y + z * z)
    if ln < 1e-8:
        return (0.0, 1.0, 0.0)
    inv = 1.0 / ln
    return (x * inv, y * inv, z * inv)


def bl_to_eng_quat(q_wxyz):
    w, x, y, z = float(q_wxyz[0]), float(q_wxyz[1]), float(q_wxyz[2]), float(q_wxyz[3])
    ln = math.sqrt(w * w + x * x + y * y + z * z)
    if ln < 1e-8:
        return (0.0, 0.0, 0.0, 1.0)
    inv = 1.0 / ln
    return (x * inv, z * inv, -y * inv, w * inv)


def bl_mat4_to_eng(mat_bl):
    m = np.array(mat_bl, dtype=np.float32)
    eng = _C_BL_TO_ENG @ m @ _C_BL_TO_ENG.T
    return eng


def mat4_to_colmajor(mat4):
    return np.asarray(mat4, dtype=np.float32).T.reshape(16)


def eng_mat4_trs(pos, yaw=0.0, scale=(1.0, 1.0, 1.0)):
    c = math.cos(yaw)
    s = math.sin(yaw)
    sx, sy, sz = float(scale[0]), float(scale[1]), float(scale[2])
    m = np.array([
        [c * sx, 0.0, s * sz, float(pos[0])],
        [0.0, sy, 0.0, float(pos[1])],
        [-s * sx, 0.0, c * sz, float(pos[2])],
        [0.0, 0.0, 0.0, 1.0],
    ], dtype=np.float32)
    return mat4_to_colmajor(m)


def mat4_to_trs_eng(mat4):
    m = np.asarray(mat4, dtype=np.float32)
    pos = m[:3, 3].copy()
    sx = float(np.linalg.norm(m[:3, 0]))
    sy = float(np.linalg.norm(m[:3, 1]))
    sz = float(np.linalg.norm(m[:3, 2]))
    rot = np.eye(3, dtype=np.float32)
    if sx > 1e-6:
        rot[:, 0] = m[:3, 0] / sx
    if sy > 1e-6:
        rot[:, 1] = m[:3, 1] / sy
    if sz > 1e-6:
        rot[:, 2] = m[:3, 2] / sz
    if np.linalg.det(rot) < 0.0:
        sx = -sx
        rot[:, 0] = -rot[:, 0]
    tr = float(rot[0, 0] + rot[1, 1] + rot[2, 2])
    if tr > 0.0:
        s = math.sqrt(tr + 1.0) * 2.0
        qw = 0.25 * s
        qx = (rot[2, 1] - rot[1, 2]) / s
        qy = (rot[0, 2] - rot[2, 0]) / s
        qz = (rot[1, 0] - rot[0, 1]) / s
    elif rot[0, 0] > rot[1, 1] and rot[0, 0] > rot[2, 2]:
        s = math.sqrt(1.0 + rot[0, 0] - rot[1, 1] - rot[2, 2]) * 2.0
        qw = (rot[2, 1] - rot[1, 2]) / s
        qx = 0.25 * s
        qy = (rot[0, 1] + rot[1, 0]) / s
        qz = (rot[0, 2] + rot[2, 0]) / s
    elif rot[1, 1] > rot[2, 2]:
        s = math.sqrt(1.0 + rot[1, 1] - rot[0, 0] - rot[2, 2]) * 2.0
        qw = (rot[0, 2] - rot[2, 0]) / s
        qx = (rot[0, 1] + rot[1, 0]) / s
        qy = 0.25 * s
        qz = (rot[1, 2] + rot[2, 1]) / s
    else:
        s = math.sqrt(1.0 + rot[2, 2] - rot[0, 0] - rot[1, 1]) * 2.0
        qw = (rot[1, 0] - rot[0, 1]) / s
        qx = (rot[0, 2] + rot[2, 0]) / s
        qy = (rot[1, 2] + rot[2, 1]) / s
        qz = 0.25 * s
    ql = math.sqrt(qx * qx + qy * qy + qz * qz + qw * qw)
    if ql > 1e-8:
        inv = 1.0 / ql
        qx, qy, qz, qw = qx * inv, qy * inv, qz * inv, qw * inv
    return (
        (float(pos[0]), float(pos[1]), float(pos[2])),
        (float(qx), float(qy), float(qz), float(qw)),
        (sx, sy, sz),
    )


def pack_snorm16_normals(normals):
    n = np.asarray(normals, dtype=np.float32)
    lens = np.linalg.norm(n, axis=1, keepdims=True)
    n = np.where(lens > 1e-6, n / np.maximum(lens, 1e-6), np.array([0.0, 1.0, 0.0], dtype=np.float32))
    out = np.zeros((n.shape[0], 4), dtype=np.int16)
    out[:, :3] = np.rint(np.clip(n, -1.0, 1.0) * 32767.0).astype(np.int16)
    return out


def pack_rgba8(color):
    c = color if len(color) == 4 else (color[0], color[1], color[2], 1.0)
    return tuple(int(round(max(0.0, min(1.0, float(v))) * 255.0)) for v in c)


def hex_to_rgb(h):
    h = h.lstrip("#")
    return (int(h[0:2], 16) / 255.0, int(h[2:4], 16) / 255.0, int(h[4:6], 16) / 255.0)


def hex_to_rgba8(h, a=255):
    h = h.lstrip("#")
    return (int(h[0:2], 16), int(h[2:4], 16), int(h[4:6], 16), int(a))


def compute_smooth_normals(positions, normals, quant=2000.0):
    pos = np.asarray(positions, dtype=np.float32)
    nrm = np.asarray(normals, dtype=np.float32)
    if len(pos) == 0:
        return np.zeros((0, 3), dtype=np.float32)
    keys = np.rint(pos * quant).astype(np.int64)
    accum = {}
    for i in range(len(pos)):
        k = (int(keys[i, 0]), int(keys[i, 1]), int(keys[i, 2]))
        if k in accum:
            accum[k][0] += float(nrm[i, 0])
            accum[k][1] += float(nrm[i, 1])
            accum[k][2] += float(nrm[i, 2])
        else:
            accum[k] = [float(nrm[i, 0]), float(nrm[i, 1]), float(nrm[i, 2])]
    out = np.empty_like(nrm)
    for i in range(len(pos)):
        k = (int(keys[i, 0]), int(keys[i, 1]), int(keys[i, 2]))
        sx, sy, sz = accum[k]
        ln = math.sqrt(sx * sx + sy * sy + sz * sz)
        if ln > 1e-6:
            inv = 1.0 / ln
            out[i] = (sx * inv, sy * inv, sz * inv)
        else:
            out[i] = nrm[i]
    return out


def compute_face_ellipsoid_normals(positions, normals, part_ids, head_center, radii=(0.115, 0.135, 0.115), blend=0.82):
    pos = np.asarray(positions, dtype=np.float32)
    nrm = np.asarray(normals, dtype=np.float32).copy()
    hc = np.asarray(head_center, dtype=np.float32)
    inv_r = np.array([1.0 / (radii[0] ** 2), 1.0 / (radii[1] ** 2), 1.0 / (radii[2] ** 2)], dtype=np.float32)
    for i in range(len(pos)):
        if part_ids[i] != ZA_PART_FACE:
            continue
        d = (pos[i] - hc) * inv_r
        # Slight forward cheek bias keeps anime nose/cheek shading soft.
        d[2] -= 1.25
        ln = float(np.linalg.norm(d))
        if ln < 1e-6:
            continue
        en = d / ln
        blended = nrm[i] * (1.0 - blend) + en * blend
        bl = float(np.linalg.norm(blended))
        if bl > 1e-6:
            nrm[i] = blended / bl
    return nrm


def compute_mesh_ao(positions, normals, min_y=None, max_y=None):
    pos = np.asarray(positions, dtype=np.float32)
    nrm = np.asarray(normals, dtype=np.float32)
    if len(pos) == 0:
        return np.zeros((0,), dtype=np.uint8)
    y0 = float(pos[:, 1].min()) if min_y is None else float(min_y)
    y1 = float(pos[:, 1].max()) if max_y is None else float(max_y)
    span = max(y1 - y0, 1e-4)
    h_t = np.clip((pos[:, 1] - y0) / span, 0.0, 1.0)
    sky = np.clip(nrm[:, 1] * 0.5 + 0.5, 0.0, 1.0)
    ao = 0.62 + 0.24 * np.sqrt(h_t) + 0.14 * sky
    return np.rint(np.clip(ao, 0.40, 1.0) * 255.0).astype(np.uint8)


def pack_weights4(pairs):
    if not pairs:
        return (0, 0, 0, 0), (255, 0, 0, 0)
    top = sorted(((int(bi), max(0.0, float(w))) for bi, w in pairs if w > 1e-6), key=lambda x: x[1], reverse=True)[:4]
    if not top:
        return (0, 0, 0, 0), (255, 0, 0, 0)
    total = sum(w for _, w in top)
    if total <= 1e-8:
        return (0, 0, 0, 0), (255, 0, 0, 0)
    scaled = [w * 255.0 / total for _, w in top]
    iw = [int(math.floor(v)) for v in scaled]
    rem = 255 - sum(iw)
    fracs = sorted(((scaled[i] - iw[i], i) for i in range(len(iw))), reverse=True)
    for k in range(rem):
        iw[fracs[k % len(fracs)][1]] += 1
    bones = [b for b, _ in top]
    while len(bones) < 4:
        bones.append(0)
        iw.append(0)
    return tuple(bones[:4]), tuple(iw[:4])


def _aabb(positions):
    if len(positions) == 0:
        return (0.0, 0.0, 0.0), (0.0, 0.0, 0.0)
    p = np.asarray(positions, dtype=np.float32)
    mn = p.min(axis=0)
    mx = p.max(axis=0)
    return (float(mn[0]), float(mn[1]), float(mn[2])), (float(mx[0]), float(mx[1]), float(mx[2]))


def _pack_submesh(sub):
    tint = sub.get("tint", (1.0, 1.0, 1.0, 1.0))
    return struct.pack(
        _FMT_SUBMESH,
        int(sub["index_offset"]),
        int(sub["index_count"]),
        int(sub.get("mat_type", 0)),
        int(sub.get("flags", 0)),
        float(tint[0]), float(tint[1]), float(tint[2]), float(tint[3]),
        _enc_name(sub.get("tex_name", ""), 32),
    )


_MESH_VERTEX = np.dtype([
    ("position", "<f4", 3), ("normal", "<f4", 3), ("tangent", "<i2", 4),
    ("uv", "<f4", 2), ("color", "u1", 4), ("material", "u1"),
    ("outline", "u1"), ("ao", "u1"), ("flags", "u1"),
])
assert _MESH_VERTEX.itemsize == struct.calcsize(_FMT_MESH_VERT)


def _weld_vertices(vertices, indices):
    """Weld complete records only. A UV seam, crease, door motion, tint or
    lighting difference keeps the split. Order the VB by first index fetch."""
    keys = vertices.view(np.dtype(("V", _MESH_VERTEX.itemsize)))
    _, groups = np.unique(keys, return_inverse=True)
    _, first, inverse = np.unique(groups.reshape(-1)[indices], return_index=True, return_inverse=True)
    order = np.argsort(first)
    remap = np.empty(len(order), dtype="<u4")
    remap[order] = np.arange(len(order), dtype="<u4")
    return vertices[indices[first[order]]], remap[inverse.reshape(-1)]


def write_zamesh(path, positions, normals, smooth_normals, uvs, colors, mat_types, outline_ws,
                 aos, indices, submeshes, vert_flags=None, header_flags=0, packed_tangents=None, weld=False,
                 level_name=""):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    a_min, a_max = _aabb(positions)
    data = np.empty(len(positions), dtype=_MESH_VERTEX)
    data["position"], data["normal"] = positions, normals
    data["tangent"] = pack_snorm16_normals(smooth_normals) if packed_tangents is None else packed_tangents
    data["uv"], data["color"] = uvs, colors
    data["material"], data["outline"], data["ao"] = mat_types, outline_ws, aos
    data["flags"] = vert_flags if vert_flags is not None else 0
    indices = np.asarray(indices, dtype="<u4")
    if weld:
        data, indices = _weld_vertices(data, indices)
    with open(path, "wb") as f:
        f.write(struct.pack(
            _FMT_MESH_HDR,
            ZA_MAGIC_MESH, ZA_ASSET_VERSION, len(data), len(indices), len(submeshes), int(header_flags),
            *a_min, *a_max, _enc_name(level_name, 16),
        ))
        f.write(data)
        f.write(indices)
        for sub in submeshes:
            f.write(_pack_submesh(sub))


def write_zarig(
    path,
    positions,
    normals,
    smooth_normals,
    uvs,
    colors,
    bones_idx,
    weights,
    part_ids,
    outline_ws,
    aos,
    indices,
    bones,
    submeshes,
    palette,
    garment_half_width,
    height,
    hair_style=0,
    face_flags=0,
    eye_variant=0,
    header_flags=0,
    vert_flags=None,
):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    vc = len(positions)
    ic = len(indices)
    bc = len(bones)
    sc = len(submeshes)
    if bc > ZA_MAX_BONES:
        raise ValueError(f"bone count {bc} exceeds ZA_MAX_BONES={ZA_MAX_BONES}")
    a_min, a_max = _aabb(positions)
    sn16 = pack_snorm16_normals(smooth_normals)
    vf = vert_flags if vert_flags is not None else np.zeros(vc, dtype=np.uint8)
    pal_bytes = []
    for k in ("hair_color", "skin_color", "cloth_color", "trim_color", "eye_color", "shoe_color"):
        pal_bytes.extend(int(v) & 0xFF for v in palette[k])
    with open(path, "wb") as f:
        f.write(struct.pack(
            _FMT_RIG_HDR,
            ZA_MAGIC_RIG, ZA_ASSET_VERSION, vc, ic, bc, sc,
            float(garment_half_width), float(height), int(header_flags),
            a_min[0], a_min[1], a_min[2], a_max[0], a_max[1], a_max[2],
            *pal_bytes,
            int(hair_style), int(face_flags), int(eye_variant),
            0, 0, 0, 0, 0, 0, 0, 0,
        ))
        buf = bytearray(vc * 56)
        for i in range(vc):
            struct.pack_into(
                _FMT_RIG_VERT, buf, i * 56,
                float(positions[i, 0]), float(positions[i, 1]), float(positions[i, 2]),
                float(normals[i, 0]), float(normals[i, 1]), float(normals[i, 2]),
                int(sn16[i, 0]), int(sn16[i, 1]), int(sn16[i, 2]), 0,
                float(uvs[i, 0]), float(uvs[i, 1]),
                int(colors[i, 0]), int(colors[i, 1]), int(colors[i, 2]), int(colors[i, 3]),
                int(bones_idx[i, 0]), int(bones_idx[i, 1]), int(bones_idx[i, 2]), int(bones_idx[i, 3]),
                int(weights[i, 0]), int(weights[i, 1]), int(weights[i, 2]), int(weights[i, 3]),
                int(part_ids[i]), int(outline_ws[i]), int(aos[i]), int(vf[i]),
            )
        f.write(buf)
        f.write(np.asarray(indices, dtype="<u4").tobytes())
        for b in bones:
            bp = b["bind_pos"]
            br = b["bind_rot"]
            bs = b["bind_scale"]
            ib = mat4_to_colmajor(b["inv_bind"])
            f.write(struct.pack(
                _FMT_RIG_BONE,
                _enc_name(b["name"], 32),
                int(b["parent"]),
                float(bp[0]), float(bp[1]), float(bp[2]),
                float(br[0]), float(br[1]), float(br[2]), float(br[3]),
                float(bs[0]), float(bs[1]), float(bs[2]),
                int(b.get("flags", 0)),
                *[float(x) for x in ib],
            ))
        for sub in submeshes:
            f.write(_pack_submesh(sub))


def write_zaanim(path, name, fps, bone_names, frames_trs, face_frames=None, loop=True):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    frame_count = len(frames_trs)
    bone_count = len(bone_names)
    flags = ZA_ANIM_FLAG_LOOP if loop else 0
    if face_frames is not None:
        flags |= ZA_ANIM_FLAG_HAS_FACE
    with open(path, "wb") as f:
        f.write(struct.pack(
            _FMT_ANIM_HDR,
            ZA_MAGIC_ANIM, ZA_ASSET_VERSION, _enc_name(name, 32),
            float(fps), frame_count, bone_count, flags, 0, 0,
        ))
        for bn in bone_names:
            f.write(_enc_name(bn, 32))
        buf = bytearray(frame_count * bone_count * 40)
        off = 0
        for fr in frames_trs:
            for pos, rot, sc in fr:
                struct.pack_into(
                    _FMT_TRS, buf, off,
                    float(pos[0]), float(pos[1]), float(pos[2]),
                    float(rot[0]), float(rot[1]), float(rot[2]), float(rot[3]),
                    float(sc[0]), float(sc[1]), float(sc[2]),
                )
                off += 40
        f.write(buf)
        if face_frames is not None:
            fbuf = bytearray(frame_count * 16)
            for i, ff in enumerate(face_frames):
                struct.pack_into(_FMT_FACE, fbuf, i * 16, float(ff[0]), float(ff[1]), float(ff[2]), float(ff[3]))
            f.write(fbuf)


def write_zatex(path, rgba_u8, flags=ZA_TEX_SRGB):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    arr = np.ascontiguousarray(rgba_u8, dtype=np.uint8)
    h, w, c = arr.shape
    if c != 4:
        raise ValueError("zatex expects RGBA8 (H, W, 4)")
    raw = arr.tobytes()
    mip_count = 1 if (flags & ZA_TEX_NO_MIPS) else int(math.floor(math.log2(max(w, h)))) + 1
    with open(path, "wb") as f:
        f.write(struct.pack(
            _FMT_TEX_HDR,
            ZA_MAGIC_TEX, ZA_ASSET_VERSION, w, h, int(flags), mip_count, len(raw), 0,
        ))
        f.write(raw)


def write_zascene(
    path,
    mesh_refs,
    tex_refs,
    rig_refs,
    anim_refs,
    instances,
    chars,
    colliders,
    ramps,
    cameras,
    sun_dirs,
    spawn_pos,
    spawn_yaw,
    water_level=0.0,
    mood_default=0,
    player_char_index=0,
    flags=0,
    rooms=(),
):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    flat_sun = []
    for m in range(3):
        d = sun_dirs[m]
        ln = math.sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]) or 1.0
        flat_sun.extend((float(d[0] / ln), float(d[1] / ln), float(d[2] / ln)))
    with open(path, "wb") as f:
        f.write(struct.pack(
            _FMT_SCENE_HDR,
            ZA_MAGIC_SCENE, ZA_ASSET_VERSION,
            len(mesh_refs), len(tex_refs), len(rig_refs), len(anim_refs),
            len(instances), len(chars), len(colliders), len(ramps), len(cameras),
            int(flags) | (ZA_SCENE_ROOMS if rooms else 0),
            *flat_sun,
            float(spawn_pos[0]), float(spawn_pos[1]), float(spawn_pos[2]),
            float(spawn_yaw), float(water_level),
            int(mood_default), int(player_char_index),
            len(rooms), 0, 0, 0,
        ))
        for group in (mesh_refs, tex_refs, rig_refs, anim_refs):
            for p in group:
                f.write(struct.pack(_FMT_REF, _enc_name(p, 64)))
        for inst in instances:
            model = inst["model"]
            tint = inst.get("tint", (255, 255, 255, 255))
            f.write(struct.pack(
                _FMT_INST,
                *[float(x) for x in model],
                int(inst["mesh_idx"]),
                int(inst.get("tex_override_idx", ZA_INVALID_INDEX)),
                int(tint[0]), int(tint[1]), int(tint[2]), int(tint[3]),
                int(inst.get("flags", ZA_INST_CAST_SHADOW)),
            ))
        for ch in chars:
            p = ch["pos"]
            f.write(struct.pack(
                _FMT_CHAR,
                _enc_name(ch["name"], 32),
                int(ch["rig_idx"]),
                int(ch.get("idle_anim_idx", ZA_INVALID_INDEX)),
                int(ch.get("walk_anim_idx", ZA_INVALID_INDEX)),
                int(ch.get("run_anim_idx", ZA_INVALID_INDEX)),
                int(ch.get("wave_anim_idx", ZA_INVALID_INDEX)),
                int(ch.get("talk_anim_idx", ZA_INVALID_INDEX)),
                float(p[0]), float(p[1]), float(p[2]), float(ch.get("yaw", 0.0)),
                int(ch.get("role_flags", ZA_CHAR_NPC)),
                int(ch.get("archetype", 0)),
                _enc_name(ch.get("dialogue", ""), 128),
                float(ch.get("walk_m", 0)), float(ch.get("walk_mps", 0)),
                int(ch.get("hair_rgb", 0)), int(ch.get("coat_rgb", 0)),
            ))
        for col in colliders:
            mn, mx = col["min"], col["max"]
            f.write(struct.pack(
                _FMT_COLLIDER,
                float(mn[0]), float(mn[1]), float(mn[2]),
                float(mx[0]), float(mx[1]), float(mx[2]),
                int(col.get("flags", 0)), 0,
            ))
        for rp in ramps:
            f.write(struct.pack(
                _FMT_RAMP,
                float(rp["min_x"]), float(rp["min_z"]), float(rp["max_x"]), float(rp["max_z"]),
                float(rp["y00"]), float(rp["y10"]), float(rp["y01"]), float(rp["y11"]),
                int(rp.get("flags", 0)), 0, 0, 0,
            ))
        for cam in cameras:
            e, a = cam["eye"], cam["aim"]
            f.write(struct.pack(
                _FMT_CAM,
                _enc_name(cam["name"], 32),
                float(e[0]), float(e[1]), float(e[2]),
                float(a[0]), float(a[1]), float(a[2]),
                float(cam.get("fov_deg", 44.0)),
                int(cam.get("mood", 0)),
            ))
        for r in rooms:
            f.write(struct.pack(
                _FMT_ROOM, _enc_name(r["name"], 32), *r["min"], *r["max"],
                *r["door"], r["half_width"], r["height"], *r["normal"],
                r["first_instance"], r["instance_count"], r.get("flags", 0),
                r.get("district", 0), r.get("wall_height_cm", 0),
            ))


def extract_mesh_object(obj, mat_meta, default_outline=160, min_y=None, max_y=None):
    import bpy
    import bmesh

    me = obj.data
    bm = bmesh.new()
    bm.from_mesh(me)
    bmesh.ops.transform(bm, matrix=obj.matrix_world, verts=bm.verts)
    bmesh.ops.triangulate(bm, faces=bm.faces[:], quad_method="BEAUTY", ngon_method="EAR_CLIP")
    uv_layer = bm.loops.layers.uv.active
    col_layer = bm.loops.layers.color.active

    buckets = {}
    for face in bm.faces:
        mi = face.material_index
        mat = me.materials[mi] if mi < len(me.materials) else None
        key = mat.name if mat else "__default__"
        buckets.setdefault(key, []).append(face)

    pos_list = []
    nrm_list = []
    uv_list = []
    col_list = []
    mt_list = []
    ow_list = []
    idx_list = []
    submeshes = []

    for key, faces in buckets.items():
        meta = mat_meta.get(key, {})
        mat_type = int(meta.get("mat_type", ZA_MAT_DEFAULT))
        tex_name = str(meta.get("tex_name", ""))
        tint = meta.get("tint", (1.0, 1.0, 1.0, 1.0))
        sub_flags = int(meta.get("flags", 0))
        ow = int(meta.get("outline_w", default_outline))
        base_col = meta.get("color", (1.0, 1.0, 1.0, 1.0))
        offset = len(idx_list)
        for face in faces:
            fn = face.normal
            for loop in face.loops:
                v = loop.vert
                pos_list.append(bl_to_eng_pos(v.co))
                ln = fn if face.smooth is False else v.normal
                nrm_list.append(bl_to_eng_dir(ln))
                if uv_layer is not None:
                    uv = loop[uv_layer].uv
                    uv_list.append((float(uv.x), 1.0 - float(uv.y)))
                else:
                    uv_list.append((0.0, 0.0))
                if col_layer is not None:
                    vc = loop[col_layer]
                    col_list.append(pack_rgba8((vc[0] * base_col[0], vc[1] * base_col[1], vc[2] * base_col[2], vc[3] * base_col[3])))
                else:
                    col_list.append(pack_rgba8(base_col))
                mt_list.append(mat_type)
                ow_list.append(ow)
                idx_list.append(len(pos_list) - 1)
        submeshes.append({
            "index_offset": offset,
            "index_count": len(idx_list) - offset,
            "mat_type": mat_type,
            "flags": sub_flags,
            "tint": tint,
            "tex_name": tex_name,
        })

    bm.free()
    positions = np.asarray(pos_list, dtype=np.float32) if pos_list else np.zeros((0, 3), dtype=np.float32)
    normals = np.asarray(nrm_list, dtype=np.float32) if nrm_list else np.zeros((0, 3), dtype=np.float32)
    uvs = np.asarray(uv_list, dtype=np.float32) if uv_list else np.zeros((0, 2), dtype=np.float32)
    colors = np.asarray(col_list, dtype=np.uint8) if col_list else np.zeros((0, 4), dtype=np.uint8)
    mat_types = np.asarray(mt_list, dtype=np.uint8) if mt_list else np.zeros((0,), dtype=np.uint8)
    outline_ws = np.asarray(ow_list, dtype=np.uint8) if ow_list else np.zeros((0,), dtype=np.uint8)
    smooth_normals = compute_smooth_normals(positions, normals)
    aos = compute_mesh_ao(positions, normals, min_y=min_y, max_y=max_y)
    indices = np.asarray(idx_list, dtype=np.uint32)
    return positions, normals, smooth_normals, uvs, colors, mat_types, outline_ws, aos, indices, submeshes


def extract_combined_zamesh(path, objects, mat_meta, default_outline=150, min_y=None, max_y=None, header_flags=0):
    merged_pos = []
    merged_nrm = []
    merged_uv = []
    merged_col = []
    merged_mt = []
    merged_ow = []
    bucket_idx = {}
    bucket_meta = {}
    v_cursor = 0
    for obj in objects:
        p, n, _, u, c, mt, ow, _, idx, subs = extract_mesh_object(obj, mat_meta, default_outline=default_outline)
        if len(p) == 0:
            continue
        merged_pos.append(p)
        merged_nrm.append(n)
        merged_uv.append(u)
        merged_col.append(c)
        merged_mt.append(mt)
        merged_ow.append(ow)
        for sub in subs:
            key = (sub["mat_type"], sub["flags"], sub["tex_name"], tuple(sub["tint"]))
            bucket_idx.setdefault(key, [])
            bucket_meta[key] = sub
            s0 = sub["index_offset"]
            s1 = s0 + sub["index_count"]
            bucket_idx[key].extend((idx[s0:s1] + v_cursor).tolist())
        v_cursor += len(p)

    if not merged_pos:
        raise ValueError(f"no geometry to export for {path}")
    positions = np.concatenate(merged_pos, axis=0)
    normals = np.concatenate(merged_nrm, axis=0)
    uvs = np.concatenate(merged_uv, axis=0)
    colors = np.concatenate(merged_col, axis=0)
    mat_types = np.concatenate(merged_mt, axis=0)
    outline_ws = np.concatenate(merged_ow, axis=0)
    idx_all = []
    submeshes = []
    for key, idxs in bucket_idx.items():
        if not idxs:
            continue
        meta = bucket_meta[key]
        off = len(idx_all)
        idx_all.extend(idxs)
        submeshes.append({
            "index_offset": off,
            "index_count": len(idxs),
            "mat_type": meta["mat_type"],
            "flags": meta["flags"],
            "tint": meta["tint"],
            "tex_name": meta["tex_name"],
        })
    smooth_normals = compute_smooth_normals(positions, normals)
    aos = compute_mesh_ao(positions, normals, min_y=min_y, max_y=max_y)
    write_zamesh(
        path, positions, normals, smooth_normals, uvs, colors,
        mat_types, outline_ws, aos, np.asarray(idx_all, dtype=np.uint32),
        submeshes, header_flags=header_flags,
    )


def verify_struct_sizes():
    checks = [
        (_FMT_MESH_HDR, 64),
        (_FMT_MESH_VERT, 48),
        (_FMT_SUBMESH, 64),
        (_FMT_RIG_PAL, 24),
        (_FMT_RIG_HDR, 128),
        (_FMT_RIG_VERT, 56),
        (_FMT_RIG_BONE, 144),
        (_FMT_ANIM_HDR, 64),
        (_FMT_TRS, 40),
        (_FMT_FACE, 16),
        (_FMT_TEX_HDR, 32),
        (_FMT_REF, 64),
        (_FMT_SCENE_HDR, 128),
        (_FMT_INST, 80),
        (_FMT_CHAR, 224),
        (_FMT_COLLIDER, 32),
        (_FMT_RAMP, 48),
        (_FMT_CAM, 64),
    ]
    for fmt, expected in checks:
        got = struct.calcsize(fmt)
        if got != expected:
            raise AssertionError(f"struct {fmt}: got {got} != {expected}")
    return True


if __name__ == "__main__":
    verify_struct_sizes()
    print("za_export struct sizes OK (18/18)")
