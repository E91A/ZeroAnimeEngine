import math
import os
import sys
from pathlib import Path
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from za_export import (
    ZA_INVALID_INDEX,
    ZA_PART_ACCESSORY,
    ZA_PART_BROW_LASH,
    ZA_PART_CLOTH_BOTTOM,
    ZA_PART_CLOTH_MAIN,
    ZA_PART_CLOTH_TRIM,
    ZA_PART_EYE,
    ZA_PART_FACE,
    ZA_PART_HAIR,
    ZA_PART_MOUTH,
    ZA_PART_SHOE,
    ZA_PART_SKIN,
    ZA_TEX_CLAMP,
    ZA_TEX_SRGB,
    bl_mat4_to_eng,
    bl_to_eng_dir,
    bl_to_eng_pos,
    compute_face_ellipsoid_normals,
    compute_mesh_ao,
    compute_smooth_normals,
    hex_to_rgb,
    hex_to_rgba8,
    mat4_to_trs_eng,
    pack_rgba8,
    pack_weights4,
    write_zaanim,
    write_zarig,
    write_zatex,
)
from anime_textures import _draw_eye_cell

def _character_sources():
    if os.environ.get("ZA_CHARACTER_DIR"):
        return Path(os.environ["ZA_CHARACTER_DIR"]).expanduser()
    folder = Path(__file__).resolve().parent
    override = folder / "characters.local.txt"
    if override.is_file():
        return (folder / override.read_text(encoding="utf-8-sig").strip()).resolve()
    return folder / "raw"


RAW_DIR = _character_sources()

CORE_BONES = [
    "J_Bip_C_Hips",
    "J_Bip_C_Spine",
    "J_Bip_C_Chest",
    "J_Bip_C_UpperChest",
    "J_Bip_C_Neck",
    "J_Bip_C_Head",
    "J_Bip_L_Shoulder",
    "J_Bip_L_UpperArm",
    "J_Bip_L_LowerArm",
    "J_Bip_L_Hand",
    "J_Bip_R_Shoulder",
    "J_Bip_R_UpperArm",
    "J_Bip_R_LowerArm",
    "J_Bip_R_Hand",
    "J_Bip_L_UpperLeg",
    "J_Bip_L_LowerLeg",
    "J_Bip_L_Foot",
    "J_Bip_L_ToeBase",
    "J_Bip_R_UpperLeg",
    "J_Bip_R_LowerLeg",
    "J_Bip_R_Foot",
    "J_Bip_R_ToeBase",
    "J_Bip_L_Thumb1",
    "J_Bip_L_Thumb2",
    "J_Bip_L_Index1",
    "J_Bip_L_Index2",
    "J_Bip_L_Middle1",
    "J_Bip_L_Middle2",
    "J_Bip_L_Ring1",
    "J_Bip_L_Ring2",
    "J_Bip_L_Little1",
    "J_Bip_L_Little2",
    "J_Bip_R_Thumb1",
    "J_Bip_R_Thumb2",
    "J_Bip_R_Index1",
    "J_Bip_R_Index2",
    "J_Bip_R_Middle1",
    "J_Bip_R_Middle2",
    "J_Bip_R_Ring1",
    "J_Bip_R_Ring2",
    "J_Bip_R_Little1",
    "J_Bip_R_Little2",
]
CORE_SET = set(CORE_BONES)

CHARACTER_SPECS = [
    {
        "id": "renji",
        "glb": "sakurada-fumiriya.glb",
        "target_height": 1.78,
        "garment_half_width": 0.21,
        "hair_style": 0,
        "eye_variant": 0,
        "bob_cut": False,
        "palette": {
            "hair_color": "#26283E",
            "skin_color": "#FDE4D3",
            "cloth_color": "#2A3552",
            "trim_color": "#A3424B",
            "bottom_color": "#3C4561",
            "eye_color": "#3B6EB8",
            "eye_deep": "#1F2B52",
            "eye_glow": "#9CDCF5",
            "shoe_color": "#3D2B2C",
        },
        "tint_strength": {
            ZA_PART_HAIR: 0.90,
            ZA_PART_CLOTH_MAIN: 0.72,
            ZA_PART_CLOTH_TRIM: 0.85,
            ZA_PART_CLOTH_BOTTOM: 0.80,
            ZA_PART_SHOE: 0.78,
        },
    },
    {
        "id": "haru",
        "glb": "hair-sample-male.glb",
        "target_height": 1.73,
        "garment_half_width": 0.23,
        "hair_style": 1,
        "eye_variant": 1,
        "bob_cut": False,
        "palette": {
            "hair_color": "#8C4D3B",
            "skin_color": "#F7D9C4",
            "cloth_color": "#C96A58",
            "trim_color": "#F5EFE6",
            "bottom_color": "#3E4354",
            "eye_color": "#B86E42",
            "eye_deep": "#47251D",
            "eye_glow": "#FFD796",
            "shoe_color": "#D97C68",
        },
        "tint_strength": {
            ZA_PART_HAIR: 0.88,
            ZA_PART_CLOTH_MAIN: 0.86,
            ZA_PART_CLOTH_TRIM: 0.68,
            ZA_PART_CLOTH_BOTTOM: 0.78,
            ZA_PART_SHOE: 0.80,
        },
    },
    {
        "id": "nao",
        "glb": "sendagaya-shino.glb",
        "target_height": 1.62,
        "garment_half_width": 0.22,
        "hair_style": 2,
        "eye_variant": 2,
        "bob_cut": False,
        "palette": {
            "hair_color": "#2E2740",
            "skin_color": "#FDE6D8",
            "cloth_color": "#F4EFE6",
            "trim_color": "#9E3E4C",
            "bottom_color": "#3C4561",
            "eye_color": "#5D4C82",
            "eye_deep": "#261E3B",
            "eye_glow": "#D6B8F2",
            "shoe_color": "#453030",
        },
        "tint_strength": {
            ZA_PART_HAIR: 0.88,
            ZA_PART_CLOTH_MAIN: 0.50,
            ZA_PART_CLOTH_TRIM: 0.86,
            ZA_PART_CLOTH_BOTTOM: 0.78,
            ZA_PART_SHOE: 0.75,
        },
    },
    {
        "id": "hana",
        "glb": "sendagaya-shino.glb",
        "target_height": 1.60,
        "garment_half_width": 0.23,
        "hair_style": 3,
        "eye_variant": 3,
        "bob_cut": True,
        "palette": {
            "hair_color": "#A67452",
            "skin_color": "#FCE0CD",
            "cloth_color": "#D5B89A",
            "trim_color": "#6D8C85",
            "bottom_color": "#5B7870",
            "eye_color": "#9A7548",
            "eye_deep": "#3B281E",
            "eye_glow": "#FCE1A6",
            "shoe_color": "#6B4737",
        },
        "tint_strength": {
            ZA_PART_HAIR: 0.90,
            ZA_PART_CLOTH_MAIN: 0.84,
            ZA_PART_CLOTH_TRIM: 0.82,
            ZA_PART_CLOTH_BOTTOM: 0.85,
            ZA_PART_SHOE: 0.78,
        },
    },
]


def _rot_axis_angle(axis, angle):
    x, y, z = axis
    ln = math.sqrt(x * x + y * y + z * z)
    if ln < 1e-8 or abs(angle) < 1e-8:
        return np.eye(3, dtype=np.float32)
    x, y, z = x / ln, y / ln, z / ln
    c = math.cos(angle)
    s = math.sin(angle)
    t = 1.0 - c
    return np.array([
        [t * x * x + c, t * x * y - s * z, t * x * z + s * y],
        [t * x * y + s * z, t * y * y + c, t * y * z - s * x],
        [t * x * z - s * y, t * y * z + s * x, t * z * z + c],
    ], dtype=np.float32)


def _rot_xyz(rx, ry, rz):
    return _rot_axis_angle((0.0, 1.0, 0.0), ry) @ _rot_axis_angle((1.0, 0.0, 0.0), rx) @ _rot_axis_angle((0.0, 0.0, 1.0), rz)


def _classify_material(mat_name):
    n = (mat_name or "").lower()
    if "eyehighlight" in n or "eyeextra" in n:
        return None, 0, False
    if "eyewhite" in n:
        return ZA_PART_FACE, 0, False
    if "eyeiris" in n:
        return ZA_PART_EYE, 0, False
    if "facebrow" in n or "faceeyelash" in n or "faceeyeline" in n:
        return ZA_PART_BROW_LASH, 0, True
    if "facemouth" in n:
        return ZA_PART_MOUTH, 0, True
    if "face_00_skin" in n or "face" in n:
        return ZA_PART_FACE, 130, False
    if "body_00_skin" in n or "_skin" in n:
        return ZA_PART_SKIN, 120, False
    if "hair" in n:
        return ZA_PART_HAIR, 175, False
    if "accessory" in n or "tie" in n or "ribbon" in n:
        return ZA_PART_CLOTH_TRIM, 115, False
    if "tops" in n:
        return ZA_PART_CLOTH_MAIN, 195, False
    if "bottoms" in n:
        return ZA_PART_CLOTH_BOTTOM, 190, False
    if "shoes" in n:
        return ZA_PART_SHOE, 185, False
    return ZA_PART_ACCESSORY, 140, False


def _extract_image_rgba(mat, max_size=256):
    if not mat or not getattr(mat, "node_tree", None):
        return None
    img = None
    for node in mat.node_tree.nodes:
        if node.type == "TEX_IMAGE" and node.image is not None:
            img = node.image
            break
    if img is None:
        return None
    w, h = int(img.size[0]), int(img.size[1])
    if w <= 0 or h <= 0:
        return None
    raw = np.empty(w * h * 4, dtype=np.float32)
    img.pixels.foreach_get(raw)
    arr = raw.reshape((h, w, 4))[::-1].copy()
    if max(w, h) > max_size:
        step_y = max(1, h // max_size)
        step_x = max(1, w // max_size)
        arr = arr[::step_y, ::step_x]
        h, w, _ = arr.shape
    return np.clip(arr, 0.0, 1.0)


def _resize_nn_or_box(arr, out_h, out_w):
    ih, iw, c = arr.shape
    if ih == out_h and iw == out_w:
        return arr.copy()
    ys = np.linspace(0, ih - 1, out_h).astype(np.int32)
    xs = np.linspace(0, iw - 1, out_w).astype(np.int32)
    return arr[ys[:, None], xs[None, :], :].copy()


def _restyle_tile(rgba, part_id, spec):
    out = rgba.copy()
    if part_id in (ZA_PART_BROW_LASH, ZA_PART_MOUTH, ZA_PART_EYE):
        return out
    pal = spec["palette"]
    strength = spec["tint_strength"].get(part_id, 0.0)
    if strength > 0.0:
        key_map = {
            ZA_PART_HAIR: "hair_color",
            ZA_PART_CLOTH_MAIN: "cloth_color",
            ZA_PART_CLOTH_TRIM: "trim_color",
            ZA_PART_CLOTH_BOTTOM: "bottom_color",
            ZA_PART_SHOE: "shoe_color",
        }
        target = np.array(hex_to_rgb(pal[key_map[part_id]]), dtype=np.float32)
        luma = (out[:, :, 0] * 0.2126 + out[:, :, 1] * 0.7152 + out[:, :, 2] * 0.0722)[:, :, None]
        # Lift dark VRoid base textures so cel shading retains painted seams.
        detail = np.clip(0.68 + (luma - luma.mean()) * 0.55, 0.52, 1.18)
        recolored = np.clip(target * detail, 0.0, 1.0)
        out[:, :, :3] = out[:, :, :3] * (1.0 - strength) + recolored * strength
    if part_id in (ZA_PART_SKIN, ZA_PART_FACE):
        skin_t = np.array(hex_to_rgb(pal["skin_color"]), dtype=np.float32)
        out[:, :, :3] = np.clip(out[:, :, :3] * 0.55 + skin_t * 0.45, 0.0, 1.0)
    return out


def _build_bone_table(arm_obj, scale, raw_min_z=0.0):
    arm_data = arm_obj.data
    kept = []
    name_to_idx = {}
    def visit(bone):
        if bone.name in CORE_SET and bone.name not in name_to_idx:
            parent_idx = -1
            p = bone.parent
            while p is not None:
                if p.name in name_to_idx:
                    parent_idx = name_to_idx[p.name]
                    break
                p = p.parent
            name_to_idx[bone.name] = len(kept)
            kept.append((bone, parent_idx))
        for ch in bone.children:
            visit(ch)

    for root in arm_data.bones:
        if root.parent is None:
            visit(root)

    bones = []
    global_mats = []
    for bone, parent_idx in kept:
        g_bl = np.array(arm_obj.matrix_world @ bone.matrix_local, dtype=np.float32)
        g_bl[2, 3] -= raw_min_z
        g_eng = bl_mat4_to_eng(g_bl)
        g_eng[:3, 3] *= scale
        # Orthonormalize rotation columns so scale only lives in vertex positions.
        for col in range(3):
            ln = float(np.linalg.norm(g_eng[:3, col]))
            if ln > 1e-6:
                g_eng[:3, col] /= ln
        global_mats.append(g_eng)
        l_eng = g_eng if parent_idx < 0 else (np.linalg.inv(global_mats[parent_idx]) @ g_eng)
        bp, br, bs = mat4_to_trs_eng(l_eng)
        bones.append({
            "name": bone.name,
            "parent": parent_idx,
            "bind_pos": bp,
            "bind_rot": br,
            "bind_scale": (1.0, 1.0, 1.0),
            "inv_bind": np.linalg.inv(g_eng).astype(np.float32),
            "global_bind": g_eng,
            "local_bind": l_eng,
        })

    remap = {}
    for bone in arm_data.bones:
        if bone.name in name_to_idx:
            remap[bone.name] = name_to_idx[bone.name]
        else:
            p = bone.parent
            found = 0
            while p is not None:
                if p.name in name_to_idx:
                    found = name_to_idx[p.name]
                    break
                p = p.parent
            remap[bone.name] = found
    return bones, name_to_idx, remap


def _build_pose_frame(bones, name_to_idx, rot_deltas, hip_offset=(0.0, 0.0, 0.0)):
    n = len(bones)
    g_pose = [None] * n
    frame_trs = []
    for i, b in enumerate(bones):
        p = b["parent"]
        if p < 0:
            gm = b["local_bind"].copy()
            gm[:3, 3] += np.array(hip_offset, dtype=np.float32)
        else:
            gm = g_pose[p] @ b["local_bind"]
        delta = rot_deltas.get(b["name"])
        if delta is not None:
            pivot = gm[:3, 3].copy()
            gm[:3, :3] = delta @ gm[:3, :3]
            gm[:3, 3] = pivot
        g_pose[i] = gm
        lm = gm if p < 0 else (np.linalg.inv(g_pose[p]) @ gm)
        frame_trs.append(mat4_to_trs_eng(lm))
    return frame_trs


def _export_anim_clips(bones, name_to_idx, out_dir, prefix=""):
    fps = 30.0
    bnames = [b["name"] for b in bones]
    pfix = f"{prefix}_" if prefix else ""

    def relax_arms(d, extra_l=(0.0, 0.0, 0.0), extra_r=(0.0, 0.0, 0.0), elbow_l=0.28, elbow_r=0.24):
        d["J_Bip_L_Shoulder"] = _rot_xyz(0.0, 0.0, 0.09)
        d["J_Bip_R_Shoulder"] = _rot_xyz(0.0, 0.0, -0.09)
        d["J_Bip_L_UpperArm"] = _rot_xyz(extra_l[0], extra_l[1], 1.35 + extra_l[2])
        d["J_Bip_R_UpperArm"] = _rot_xyz(extra_r[0], extra_r[1], -1.35 + extra_r[2])
        d["J_Bip_L_LowerArm"] = _rot_xyz(elbow_l, -0.10, 0.02)
        d["J_Bip_R_LowerArm"] = _rot_xyz(elbow_r, 0.10, -0.02)
        for side, sgn in (("L", 1.0), ("R", -1.0)):
            for fn in ("Index", "Middle", "Ring", "Little"):
                d[f"J_Bip_{side}_{fn}1"] = _rot_xyz(0.0, 0.0, sgn * 0.24)
                d[f"J_Bip_{side}_{fn}2"] = _rot_xyz(0.0, 0.0, sgn * 0.28)

    foot_l_i = name_to_idx.get("J_Bip_L_Foot")
    foot_r_i = name_to_idx.get("J_Bip_R_Foot")
    rest_foot_y = 0.09
    if foot_l_i is not None and foot_r_i is not None:
        rest_foot_y = min(float(bones[foot_l_i]["global_bind"][1, 3]), float(bones[foot_r_i]["global_bind"][1, 3]))

    def ground_frame(d, hip_off=(0.0, 0.0, 0.0)):
        fr = _build_pose_frame(bones, name_to_idx, d, hip_offset=hip_off)
        if foot_l_i is None or foot_r_i is None:
            return fr
        n = len(bones)
        mp = [None] * n
        mr = [None] * n
        for i, b in enumerate(bones):
            lp, lr, _ = fr[i]
            p = b["parent"]
            if p < 0:
                mp[i] = np.array(lp, dtype=np.float32)
                mr[i] = np.array(lr, dtype=np.float32)
            else:
                qx, qy, qz, qw = mr[p]
                vx, vy, vz = lp
                tx = 2.0 * (qy * vz - qz * vy)
                ty = 2.0 * (qz * vx - qx * vz)
                tz = 2.0 * (qx * vy - qy * vx)
                mp[i] = mp[p] + np.array((
                    vx + qw * tx + (qy * tz - qz * ty),
                    vy + qw * ty + (qz * tx - qx * tz),
                    vz + qw * tz + (qx * ty - qy * tx),
                ), dtype=np.float32)
                ax, ay, az, aw = mr[p]
                bx, by, bz, bw = lr
                mr[i] = np.array((
                    aw * bx + ax * bw + ay * bz - az * by,
                    aw * by - ax * bz + ay * bw + az * bx,
                    aw * bz + ax * by - ay * bx + az * bw,
                    aw * bw - ax * bx - ay * by - az * bz,
                ), dtype=np.float32)
        min_fy = min(float(mp[foot_l_i][1]), float(mp[foot_r_i][1]))
        shift = rest_foot_y - min_fy
        rp, rr, rs = fr[0]
        fr[0] = ((rp[0], rp[1] + shift, rp[2]), rr, rs)
        return fr

    nf = 120
    frames, faces = [], []
    for f in range(nf):
        ph = (f / nf) * math.tau
        breath = math.sin(ph)
        sway = math.sin(ph * 0.5)
        d = {
            "J_Bip_C_Hips": _rot_xyz(0.0, 0.05 + 0.02 * sway, 0.0),
            "J_Bip_C_Spine": _rot_xyz(0.015 + 0.010 * breath, -0.025, 0.012 - 0.006 * sway),
            "J_Bip_C_Chest": _rot_xyz(0.014 * breath, -0.015, 0.008),
            "J_Bip_C_UpperChest": _rot_xyz(0.008 * breath, -0.01, 0.0),
            "J_Bip_C_Neck": _rot_xyz(0.01, 0.015, -0.008),
            "J_Bip_C_Head": _rot_xyz(-0.012 + 0.012 * math.sin(ph - 0.6), 0.02 + 0.02 * sway, -0.014),
            "J_Bip_L_UpperLeg": _rot_xyz(0.04, -0.05, -0.025),
            "J_Bip_L_LowerLeg": _rot_xyz(-0.07, 0.0, 0.0),
            "J_Bip_L_Foot": _rot_xyz(0.03, 0.0, 0.0),
            "J_Bip_R_UpperLeg": _rot_xyz(-0.02, 0.06, 0.025),
            "J_Bip_R_LowerLeg": _rot_xyz(-0.02, 0.0, 0.0),
        }
        relax_arms(d, extra_l=(0.06, 0.0, 0.02 * breath), extra_r=(-0.03, 0.0, -0.02 * breath), elbow_l=0.28, elbow_r=0.22)
        frames.append(ground_frame(d, hip_off=(0.006 * sway, 0.004 * breath, 0.0)))
        blink = 1.0 if (f in (46, 47, 48, 102, 103)) else 0.0
        faces.append((blink, 0.25, 0.0, 0.06))
    write_zaanim(os.path.join(out_dir, f"{pfix}idle.zaanim"), "idle", fps, bnames, frames, faces, loop=True)

    nf = 30
    frames, faces = [], []
    for f in range(nf):
        ph = (f / nf) * math.tau
        s = math.sin(ph)
        c = math.cos(ph)
        d = {
            "J_Bip_C_Hips": _rot_xyz(0.04, 0.10 * s, 0.0),
            "J_Bip_C_Spine": _rot_xyz(0.04, -0.08 * s, 0.0),
            "J_Bip_C_Chest": _rot_xyz(0.025, -0.07 * s, 0.0),
            "J_Bip_C_Head": _rot_xyz(-0.035 + 0.02 * math.sin(ph * 2.0), 0.03 * s, 0.0),
            "J_Bip_L_UpperLeg": _rot_xyz(0.50 * s, 0.0, -0.025),
            "J_Bip_L_LowerLeg": _rot_xyz(-max(0.0, -c) * 0.78 - 0.06, 0.0, 0.0),
            "J_Bip_L_Foot": _rot_xyz(-0.14 * s + 0.14 * max(0.0, -c), 0.0, 0.0),
            "J_Bip_R_UpperLeg": _rot_xyz(-0.50 * s, 0.0, 0.025),
            "J_Bip_R_LowerLeg": _rot_xyz(-max(0.0, c) * 0.78 - 0.06, 0.0, 0.0),
            "J_Bip_R_Foot": _rot_xyz(0.14 * s + 0.14 * max(0.0, c), 0.0, 0.0),
        }
        relax_arms(d, extra_l=(-0.50 * s, 0.0, 0.02), extra_r=(0.50 * s, 0.0, -0.02), elbow_l=0.34 + 0.24 * max(0.0, -s), elbow_r=0.34 + 0.24 * max(0.0, s))
        frames.append(ground_frame(d))
        faces.append((0.0, 0.20, 0.0, 0.05))
    write_zaanim(os.path.join(out_dir, f"{pfix}walk.zaanim"), "walk", fps, bnames, frames, faces, loop=True)

    nf = 20
    frames, faces = [], []
    for f in range(nf):
        ph = (f / nf) * math.tau
        s = math.sin(ph)
        c = math.cos(ph)
        # Bend both leading knee (swing/contact) and trailing knee so run never looks straight-legged.
        l_knee = -0.34 - 0.56 * max(0.0, s) - 0.72 * max(0.0, -c)
        r_knee = -0.34 - 0.56 * max(0.0, -s) - 0.72 * max(0.0, c)
        d = {
            "J_Bip_C_Hips": _rot_xyz(0.18, 0.14 * s, 0.0),
            "J_Bip_C_Spine": _rot_xyz(0.12, -0.12 * s, 0.0),
            "J_Bip_C_Chest": _rot_xyz(0.08, -0.10 * s, 0.0),
            "J_Bip_C_Head": _rot_xyz(-0.20, 0.04 * s, 0.0),
            "J_Bip_L_UpperLeg": _rot_xyz(0.68 * s + 0.12, 0.0, -0.025),
            "J_Bip_L_LowerLeg": _rot_xyz(l_knee, 0.0, 0.0),
            "J_Bip_L_Foot": _rot_xyz(-0.14 * s + 0.18 * max(0.0, s), 0.0, 0.0),
            "J_Bip_R_UpperLeg": _rot_xyz(-0.68 * s + 0.12, 0.0, 0.025),
            "J_Bip_R_LowerLeg": _rot_xyz(r_knee, 0.0, 0.0),
            "J_Bip_R_Foot": _rot_xyz(0.14 * s + 0.18 * max(0.0, -s), 0.0, 0.0),
        }
        relax_arms(d, extra_l=(-0.78 * s, 0.0, 0.05), extra_r=(0.78 * s, 0.0, -0.05), elbow_l=1.28, elbow_r=1.28)
        frames.append(ground_frame(d))
        faces.append((0.0, 0.30, 0.10, 0.18))
    write_zaanim(os.path.join(out_dir, f"{pfix}run.zaanim"), "run", fps, bnames, frames, faces, loop=True)

    nf = 60
    frames, faces = [], []
    for f in range(nf):
        t = f / (nf - 1)
        lift = math.sin(min(1.0, t / 0.25) * math.pi * 0.5) if t < 0.25 else (math.sin(max(0.0, (1.0 - t) / 0.25) * math.pi * 0.5) if t > 0.75 else 1.0)
        osc = math.sin(t * math.tau * 3.0) * lift
        d = {
            "J_Bip_C_Hips": _rot_xyz(0.0, 0.04, 0.0),
            "J_Bip_C_Spine": _rot_xyz(0.02, -0.02, 0.015 + 0.02 * osc),
            "J_Bip_C_Head": _rot_xyz(-0.04, 0.04, -0.05 * lift),
            "J_Bip_L_UpperLeg": _rot_xyz(0.03, -0.04, -0.02),
            "J_Bip_R_UpperLeg": _rot_xyz(-0.02, 0.05, 0.02),
        }
        relax_arms(d, extra_l=(0.06, 0.0, 0.0), elbow_l=0.28)
        d["J_Bip_R_UpperArm"] = _rot_xyz(0.18 * lift, 0.0, -1.35 + 1.98 * lift)
        d["J_Bip_R_LowerArm"] = _rot_xyz(0.24 * (1.0 - lift), 0.15 * lift, 1.08 * lift + 0.36 * osc)
        d["J_Bip_R_Hand"] = _rot_xyz(0.0, 0.0, 0.22 * osc)
        frames.append(ground_frame(d))
        faces.append((1.0 if f in (28, 29) else 0.0, 0.85, 0.35 * lift, 0.26 * lift))
    write_zaanim(os.path.join(out_dir, f"{pfix}wave.zaanim"), "wave", fps, bnames, frames, faces, loop=True)

    nf = 90
    frames, faces = [], []
    for f in range(nf):
        ph = (f / nf) * math.tau
        nod = math.sin(ph * 2.0) * 0.045
        gest = math.sin(ph)
        d = {
            "J_Bip_C_Hips": _rot_xyz(0.0, 0.03, 0.0),
            "J_Bip_C_Spine": _rot_xyz(0.025 + 0.018 * math.sin(ph), -0.02, 0.01),
            "J_Bip_C_Head": _rot_xyz(nod, 0.05 * math.sin(ph * 0.5), -0.035 * math.cos(ph)),
            "J_Bip_L_UpperLeg": _rot_xyz(0.03, -0.04, -0.02),
            "J_Bip_R_UpperLeg": _rot_xyz(-0.02, 0.05, 0.02),
        }
        relax_arms(
            d,
            extra_l=(0.24 + 0.14 * gest, 0.10, 0.04),
            extra_r=(0.18 - 0.10 * gest, -0.08, -0.04),
            elbow_l=0.68 + 0.22 * gest,
            elbow_r=0.52 - 0.18 * gest,
        )
        frames.append(ground_frame(d))
        mouth = max(0.0, math.sin(ph * 6.0) * 0.5 + 0.32 * math.sin(ph * 11.0))
        blink = 1.0 if f in (52, 53) else 0.0
        faces.append((blink, 0.55, min(1.0, mouth), 0.14))
    write_zaanim(os.path.join(out_dir, f"{pfix}talk.zaanim"), "talk", fps, bnames, frames, faces, loop=True)

    print(f"  anims exported: {pfix}{{idle,walk,run,wave,talk}}.zaanim (rest_foot_y={rest_foot_y:.3f})")


def _pack_atlas(tiles, atlas_size=1024):
    atlas = np.zeros((atlas_size, atlas_size, 4), dtype=np.uint8)
    count = len(tiles)
    grid = max(1, math.ceil(math.sqrt(count)))
    cell = atlas_size // grid
    uv_boxes = {}
    for idx, (key, arr_f32) in enumerate(tiles):
        r = idx // grid
        c = idx % grid
        x0 = c * cell
        y0 = r * cell
        resized = _resize_nn_or_box(arr_f32, cell, cell)
        atlas[y0:y0 + cell, x0:x0 + cell] = np.rint(np.clip(resized, 0.0, 1.0) * 255.0).astype(np.uint8)
        pad = 4.0 / atlas_size
        uv_boxes[key] = (
            x0 / atlas_size + pad,
            y0 / atlas_size + pad,
            (x0 + cell) / atlas_size - pad,
            (y0 + cell) / atlas_size - pad,
        )
    return atlas, uv_boxes


def _build_character(spec, rigs_dir, tex_dir, anims_dir, export_anims=False):
    import bpy
    import bmesh
    from mathutils import Matrix

    cid = spec["id"]
    glb_path = os.path.join(RAW_DIR, spec["glb"])
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=glb_path)

    arm_obj = next((o for o in bpy.data.objects if o.type == "ARMATURE"), None)
    if arm_obj is None:
        raise RuntimeError(f"no armature in {glb_path}")

    # Keep native glTF orientation so VRoid front (+Y in Blender) faces -Z in engine space.
    bpy.context.view_layer.update()

    meshes = [o for o in bpy.data.objects if o.type == "MESH" and o.name != "Icosphere" and len(o.data.polygons) > 10]
    for obj in meshes:
        if "hair" not in obj.name.lower() or obj.data.shape_keys is not None:
            continue
        if len(obj.data.polygons) > 6000:
            mod = obj.modifiers.new(name="za_opt", type="DECIMATE")
            mod.decimate_type = "COLLAPSE"
            mod.ratio = 0.45
            bpy.context.view_layer.objects.active = obj
            obj.select_set(True)
            bpy.ops.object.modifier_move_to_index(modifier=mod.name, index=0)
            bpy.ops.object.modifier_apply(modifier=mod.name)
            obj.select_set(False)
    bpy.context.view_layer.update()
    raw_max_z = max((o.matrix_world @ v.co).z for o in meshes for v in o.data.vertices)
    raw_min_z = min((o.matrix_world @ v.co).z for o in meshes for v in o.data.vertices)
    scale = spec["target_height"] / max(raw_max_z - raw_min_z, 0.5)

    bones, name_to_idx, remap = _build_bone_table(arm_obj, scale, raw_min_z=raw_min_z)
    head_bone = bones[name_to_idx["J_Bip_C_Head"]]
    head_center = head_bone["global_bind"][:3, 3].copy()
    head_center[1] += 0.085

    tile_list = []
    tile_map = {}
    eye_tex_name = f"T_Eye_{cid}.zatex"
    char_tex_name = f"T_Char_{cid}.zatex"

    eye_img = np.ones((128, 128, 4), dtype=np.float32)
    pal = spec["palette"]
    _draw_eye_cell(eye_img, pal["eye_color"], pal["eye_deep"], pal["eye_glow"])
    write_zatex(
        os.path.join(tex_dir, eye_tex_name),
        np.rint(np.clip(eye_img, 0.0, 1.0) * 255.0).astype(np.uint8),
        ZA_TEX_SRGB | ZA_TEX_CLAMP,
    )

    # Collect unique materials mapped into the compact character atlas.
    mat_info = {}
    for obj in meshes:
        for mat in obj.data.materials:
            if not mat or mat.name in mat_info:
                continue
            part_id, ow, is_cutout = _classify_material(mat.name)
            if part_id is None:
                mat_info[mat.name] = None
                continue
            if part_id == ZA_PART_EYE:
                mat_info[mat.name] = (part_id, ow, is_cutout, None)
                continue
            if part_id == ZA_PART_FACE and "eyewhite" in mat.name.lower():
                mat_info[mat.name] = (part_id, 0, False, None)
                continue
            rgba = _extract_image_rgba(mat, max_size=256)
            if rgba is not None:
                rgba = _restyle_tile(rgba, part_id, spec)
                tile_map[mat.name] = len(tile_list)
                tile_list.append((mat.name, rgba))
            mat_info[mat.name] = (part_id, ow, is_cutout, mat.name if rgba is not None else None)

    atlas_u8, uv_boxes = _pack_atlas(tile_list, atlas_size=1024)
    write_zatex(os.path.join(tex_dir, char_tex_name), atlas_u8, ZA_TEX_SRGB | ZA_TEX_CLAMP)

    pos_list = []
    nrm_list = []
    uv_list = []
    col_list = []
    bone_list = []
    wgt_list = []
    part_list = []
    ow_list = []
    vert_dedup = {}
    buckets = {}

    # Compute eye iris bounds to center each iris tightly on [0, 1] UVs.
    eye_uv_centers = []
    for obj in meshes:
        me = obj.data
        if not me.uv_layers:
            continue
        uvd = me.uv_layers.active.data
        for poly in me.polygons:
            mat = me.materials[poly.material_index] if poly.material_index < len(me.materials) else None
            if mat and "eyeiris" in mat.name.lower():
                u_avg = sum(uvd[li].uv.x for li in poly.loop_indices) / len(poly.loop_indices)
                v_avg = sum(1.0 - uvd[li].uv.y for li in poly.loop_indices) / len(poly.loop_indices)
                p_avg = bl_to_eng_pos(obj.matrix_world @ me.vertices[poly.vertices[0]].co)
                eye_uv_centers.append((p_avg[0] < 0.0, u_avg, v_avg))

    eye_bounds = {}
    for side in (False, True):
        pts = [(u, v) for s, u, v in eye_uv_centers if s == side]
        if pts:
            us = [p[0] for p in pts]
            vs = [p[1] for p in pts]
            eye_bounds[side] = (min(us), max(us), min(vs), max(vs))

    for obj_idx, obj in enumerate(meshes):
        me = obj.data
        vg_names = [vg.name for vg in obj.vertex_groups]
        bm = bmesh.new()
        bm.from_mesh(me)
        bmesh.ops.triangulate(bm, faces=bm.faces[:], quad_method="BEAUTY", ngon_method="EAR_CLIP")
        uv_layer = bm.loops.layers.uv.active
        deform_layer = bm.verts.layers.deform.active

        for face in bm.faces:
            mi = face.material_index
            mat = me.materials[mi] if mi < len(me.materials) else None
            if mat is None:
                continue
            info = mat_info.get(mat.name)
            if info is None:
                continue
            part_id, ow, is_cutout, tile_key = info

            if spec["bob_cut"] and part_id == ZA_PART_HAIR:
                z_avg = (sum((obj.matrix_world @ l.vert.co).z for l in face.loops) / 3.0 - raw_min_z) * scale
                if z_avg < head_center[1] - 0.16:
                    continue

            if part_id == ZA_PART_EYE:
                bkey = (part_id, eye_tex_name, 0)
            elif tile_key is not None and tile_key in uv_boxes:
                bkey = (part_id, char_tex_name, 1 if is_cutout else 0)
            else:
                bkey = (part_id, "T_White.zatex", 0)

            bucket = buckets.setdefault(bkey, [])
            is_white_eye = (part_id == ZA_PART_FACE and "eyewhite" in mat.name.lower())
            face_col = (250, 246, 244, 255) if is_white_eye else (
                hex_to_rgba8(pal["skin_color"]) if part_id in (ZA_PART_SKIN, ZA_PART_FACE) and tile_key is None
                else (255, 255, 255, 255)
            )
            if part_id == ZA_PART_EYE:
                avg_x = sum(bl_to_eng_pos(obj.matrix_world @ l.vert.co)[0] for l in face.loops) / 3.0
                eb = eye_bounds.get(avg_x < 0.0)
            else:
                eb = None

            for loop in face.loops:
                v = loop.vert
                if uv_layer is not None:
                    u = float(loop[uv_layer].uv.x)
                    vv = 1.0 - float(loop[uv_layer].uv.y)
                else:
                    u, vv = 0.5, 0.5

                if part_id == ZA_PART_EYE and eb is not None:
                    u0, u1, v0, v1 = eb
                    u = (u - u0) / max(u1 - u0, 1e-4)
                    vv = (vv - v0) / max(v1 - v0, 1e-4)
                    u = max(0.02, min(0.98, u))
                    vv = max(0.02, min(0.98, vv))
                elif tile_key is not None and tile_key in uv_boxes:
                    bx0, by0, bx1, by1 = uv_boxes[tile_key]
                    u = bx0 + (max(0.0, min(1.0, u)) * (bx1 - bx0))
                    vv = by0 + (max(0.0, min(1.0, vv)) * (by1 - by0))

                dkey = (obj_idx, v.index, mi, int(round(u * 4096.0)), int(round(vv * 4096.0)))
                existing = vert_dedup.get(dkey)
                if existing is not None:
                    bucket.append(existing)
                    continue

                wp = obj.matrix_world @ v.co
                ep = bl_to_eng_pos((wp.x * scale, wp.y * scale, (wp.z - raw_min_z) * scale))
                wn = obj.matrix_world.to_3x3() @ (v.normal if face.smooth else face.normal)
                en = bl_to_eng_dir(wn)

                pairs = []
                if deform_layer is not None:
                    dvert = v[deform_layer]
                    agg = {}
                    for gi, gw in dvert.items():
                        if gi < len(vg_names) and gw > 1e-5:
                            ti = remap.get(vg_names[gi], 0)
                            agg[ti] = agg.get(ti, 0.0) + float(gw)
                    pairs = list(agg.items())
                bi, wi = pack_weights4(pairs)

                idx_out = len(pos_list)
                vert_dedup[dkey] = idx_out
                pos_list.append(ep)
                nrm_list.append(en)
                uv_list.append((u, vv))
                col_list.append(face_col)
                bone_list.append(bi)
                wgt_list.append(wi)
                part_list.append(part_id)
                ow_list.append(ow)
                bucket.append(idx_out)
        bm.free()

    positions = np.asarray(pos_list, dtype=np.float32)
    normals = np.asarray(nrm_list, dtype=np.float32)
    uvs = np.asarray(uv_list, dtype=np.float32)
    colors = np.asarray(col_list, dtype=np.uint8)
    bones_idx = np.asarray(bone_list, dtype=np.uint8)
    weights = np.asarray(wgt_list, dtype=np.uint8)
    part_ids = np.asarray(part_list, dtype=np.uint8)
    outline_ws = np.asarray(ow_list, dtype=np.uint8)

    normals = compute_face_ellipsoid_normals(positions, normals, part_ids, head_center, blend=0.80)
    smooth_normals = compute_smooth_normals(positions, normals, quant=2500.0)
    aos = compute_mesh_ao(positions, normals, min_y=0.0, max_y=spec["target_height"])

    indices = []
    submeshes = []
    for (part_id, tex_name, sub_flags), idxs in buckets.items():
        if not idxs:
            continue
        off = len(indices)
        indices.extend(idxs)
        submeshes.append({
            "index_offset": off,
            "index_count": len(idxs),
            "mat_type": part_id,
            "flags": sub_flags,
            "tint": (1.0, 1.0, 1.0, 1.0),
            "tex_name": tex_name,
        })

    rig_pal = {
        "hair_color": hex_to_rgba8(pal["hair_color"]),
        "skin_color": hex_to_rgba8(pal["skin_color"]),
        "cloth_color": hex_to_rgba8(pal["cloth_color"]),
        "trim_color": hex_to_rgba8(pal["trim_color"]),
        "eye_color": hex_to_rgba8(pal["eye_color"]),
        "shoe_color": hex_to_rgba8(pal["shoe_color"]),
    }

    hip_y = float(bones[name_to_idx["J_Bip_C_Hips"]]["global_bind"][1, 3])
    hip_xs = np.abs(positions[(positions[:, 1] > hip_y - 0.14) & (positions[:, 1] < hip_y + 0.08) & (np.abs(positions[:, 2]) < 0.14) & (np.abs(positions[:, 0]) < 0.185), 0])
    measured_hw = float(np.clip(np.percentile(hip_xs, 95) if len(hip_xs) > 16 else 0.145, 0.125, 0.175))

    rig_path = os.path.join(rigs_dir, f"{cid}.zarig")
    write_zarig(
        rig_path,
        positions, normals, smooth_normals, uvs, colors,
        bones_idx, weights, part_ids, outline_ws, aos,
        np.asarray(indices, dtype=np.uint32), bones, submeshes,
        rig_pal, measured_hw, spec["target_height"],
        hair_style=spec["hair_style"], face_flags=0, eye_variant=spec["eye_variant"],
    )
    if export_anims:
        _export_anim_clips(bones, name_to_idx, anims_dir, prefix=cid)
    print(f"anime_char_builder exported {cid}.zarig ({len(positions)} verts, {len(indices)//3} tris, {len(bones)} bones, hw={measured_hw:.3f}m, {len(submeshes)} subs)")


def build_all_characters(root_dir):
    rigs_dir = os.path.join(root_dir, "assets", "rigs")
    tex_dir = os.path.join(root_dir, "assets", "textures")
    anims_dir = os.path.join(root_dir, "assets", "anims")
    os.makedirs(rigs_dir, exist_ok=True)
    os.makedirs(tex_dir, exist_ok=True)
    os.makedirs(anims_dir, exist_ok=True)
    for spec in CHARACTER_SPECS:
        _build_character(spec, rigs_dir, tex_dir, anims_dir, export_anims=True)


if __name__ == "__main__":
    engine_root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    build_all_characters(engine_root)
