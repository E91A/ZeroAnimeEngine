import math
import os
import sys
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from za_export import (
    ZA_CHAR_NPC,
    ZA_CHAR_PLAYER,
    ZA_INST_CAST_SHADOW,
    ZA_INST_NO_OUTLINE,
    ZA_INST_SWAY,
    ZA_INST_WATER,
    ZA_MAT_BRICK,
    ZA_MAT_DEFAULT,
    ZA_MAT_EMISSIVE,
    ZA_MAT_FOLIAGE,
    ZA_MAT_GLASS,
    ZA_MAT_METAL,
    ZA_MAT_PROP,
    ZA_MAT_ROAD,
    ZA_MAT_ROOF,
    ZA_MAT_SIGN,
    ZA_MAT_TERRAIN,
    ZA_MAT_WALL,
    ZA_MAT_WATER,
    compute_mesh_ao,
    compute_smooth_normals,
    eng_mat4_trs,
    hex_to_rgba8,
    write_zamesh,
    write_zascene,
)

SLOPE_Z_MIN = -14.0
SLOPE_Z_MAX = 4.0
TERRACE_Y = 2.40
WATER_Y = -1.65


def slope_y(z):
    if z <= SLOPE_Z_MIN:
        return 0.0
    if z >= SLOPE_Z_MAX:
        return TERRACE_Y
    return TERRACE_Y * (z - SLOPE_Z_MIN) / (SLOPE_Z_MAX - SLOPE_Z_MIN)


def _norm3(v):
    ln = math.sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2])
    if ln < 1e-8:
        return (0.0, 1.0, 0.0)
    return (v[0] / ln, v[1] / ln, v[2] / ln)


def _cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def _sub(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def _dot(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


class MeshBuf:
    def __init__(self):
        self.pos = []
        self.nrm = []
        self.uv = []
        self.col = []
        self.mt = []
        self.ow = []
        self.buckets = {}

    def _bkey(self, mat_type, tex_name, sub_flags=0):
        return (int(mat_type), str(tex_name), int(sub_flags))

    def quad(self, p0, p1, p2, p3, uvs, color_rgba, mat_type, tex_name="T_White.zatex", outline_w=135, normal=None, sub_flags=0, doublesided=False):
        if normal is None:
            normal = _norm3(_cross(_sub(p1, p0), _sub(p2, p0)))
        else:
            normal = _norm3(normal)
            if _dot(_cross(_sub(p1, p0), _sub(p2, p0)), normal) < 0.0:
                p1, p3 = p3, p1
                uvs = (uvs[0], uvs[3], uvs[2], uvs[1])
        c = hex_to_rgba8(color_rgba) if isinstance(color_rgba, str) else color_rgba
        base = len(self.pos)
        for p, uv in zip((p0, p1, p2, p3), uvs):
            self.pos.append((float(p[0]), float(p[1]), float(p[2])))
            self.nrm.append(normal)
            self.uv.append((float(uv[0]), float(uv[1])))
            self.col.append(c)
            self.mt.append(int(mat_type))
            self.ow.append(int(outline_w))
        bk = self.buckets.setdefault(self._bkey(mat_type, tex_name, sub_flags), [])
        bk.extend((base, base + 1, base + 2, base, base + 2, base + 3))
        if doublesided:
            base2 = len(self.pos)
            rn = (-normal[0], -normal[1], -normal[2])
            for p, uv in zip((p0, p3, p2, p1), (uvs[0], uvs[3], uvs[2], uvs[1])):
                self.pos.append((float(p[0]), float(p[1]), float(p[2])))
                self.nrm.append(rn)
                self.uv.append((float(uv[0]), float(uv[1])))
                self.col.append(c)
                self.mt.append(int(mat_type))
                self.ow.append(int(outline_w))
            bk.extend((base2, base2 + 1, base2 + 2, base2, base2 + 2, base2 + 3))

    def tri(self, p0, p1, p2, uvs, cols, mat_type, tex_name="T_White.zatex", outline_w=0, normal=None, sub_flags=0):
        n = _norm3(_cross(_sub(p1, p0), _sub(p2, p0))) if normal is None else _norm3(normal)
        if _dot(_cross(_sub(p1, p0), _sub(p2, p0)), n) < 0.0:
            p1, p2 = p2, p1
            uvs = (uvs[0], uvs[2], uvs[1])
            cols = (cols[0], cols[2], cols[1])
        base = len(self.pos)
        for p, uv, c in zip((p0, p1, p2), uvs, cols):
            cc = hex_to_rgba8(c) if isinstance(c, str) else c
            self.pos.append((float(p[0]), float(p[1]), float(p[2])))
            self.nrm.append(n)
            self.uv.append((float(uv[0]), float(uv[1])))
            self.col.append(cc)
            self.mt.append(int(mat_type))
            self.ow.append(int(outline_w))
        self.buckets.setdefault(self._bkey(mat_type, tex_name, sub_flags), []).extend((base, base + 1, base + 2))

    def box(self, cx, y0, cz, sx, sy, sz, color, mat_type, tex_name="T_White.zatex", outline_w=125, uv_scale=0.35):
        hx, hz = sx * 0.5, sz * 0.5
        x0, x1 = cx - hx, cx + hx
        z0, z1 = cz - hz, cz + hz
        y1 = y0 + sy
        su, sv, sw = sx * uv_scale, sy * uv_scale, sz * uv_scale
        self.quad((x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1), ((0, sv), (su, sv), (su, 0), (0, 0)), color, mat_type, tex_name, outline_w, (0, 0, 1))
        self.quad((x1, y0, z0), (x0, y0, z0), (x0, y1, z0), (x1, y1, z0), ((0, sv), (su, sv), (su, 0), (0, 0)), color, mat_type, tex_name, outline_w, (0, 0, -1))
        self.quad((x1, y0, z1), (x1, y0, z0), (x1, y1, z0), (x1, y1, z1), ((0, sv), (sw, sv), (sw, 0), (0, 0)), color, mat_type, tex_name, outline_w, (1, 0, 0))
        self.quad((x0, y0, z0), (x0, y0, z1), (x0, y1, z1), (x0, y1, z0), ((0, sv), (sw, sv), (sw, 0), (0, 0)), color, mat_type, tex_name, outline_w, (-1, 0, 0))
        self.quad((x0, y1, z1), (x1, y1, z1), (x1, y1, z0), (x0, y1, z0), ((0, sw), (su, sw), (su, 0), (0, 0)), color, mat_type, tex_name, outline_w, (0, 1, 0))
        self.quad((x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1), ((0, sw), (su, sw), (su, 0), (0, 0)), color, mat_type, tex_name, outline_w, (0, -1, 0))

    def gable_roof(self, cx, y0, cz, sx, sz, ridge_h, eave, color, ridge_along_x=True, outline_w=140):
        hx, hz = sx * 0.5 + eave, sz * 0.5 + eave
        x0, x1 = cx - hx, cx + hx
        z0, z1 = cz - hz, cz + hz
        yr = y0 + ridge_h
        if ridge_along_x:
            self.quad((x0, y0, z1), (x1, y0, z1), (x1, yr, cz), (x0, yr, cz), ((0, 2), (sx * 0.45, 2), (sx * 0.45, 0), (0, 0)), color, ZA_MAT_ROOF, "T_Roof.zatex", outline_w, (0, hz, ridge_h), doublesided=True)
            self.quad((x1, y0, z0), (x0, y0, z0), (x0, yr, cz), (x1, yr, cz), ((0, 2), (sx * 0.45, 2), (sx * 0.45, 0), (0, 0)), color, ZA_MAT_ROOF, "T_Roof.zatex", outline_w, (0, hz, -ridge_h), doublesided=True)
            self.tri((x0, y0, z0), (x0, y0, z1), (x0, yr, cz), ((0, 1), (1, 1), (0.5, 0)), ("#EFE6D8", "#EFE6D8", "#EFE6D8"), ZA_MAT_WALL, "T_Wall.zatex", outline_w, (-1, 0, 0))
            self.tri((x1, y0, z1), (x1, y0, z0), (x1, yr, cz), ((0, 1), (1, 1), (0.5, 0)), ("#EFE6D8", "#EFE6D8", "#EFE6D8"), ZA_MAT_WALL, "T_Wall.zatex", outline_w, (1, 0, 0))
            self.box(cx, yr - 0.08, cz, hx * 2.0 + 0.14, 0.24, 0.30, "#475063", ZA_MAT_METAL, "T_White.zatex", outline_w)
            self.box(cx, y0 - 0.14, z0, hx * 2.0 + 0.04, 0.16, 0.10, "#5C3E2E", ZA_MAT_PROP, "T_Wood.zatex", 80)
            self.box(cx, y0 - 0.14, z1, hx * 2.0 + 0.04, 0.16, 0.10, "#5C3E2E", ZA_MAT_PROP, "T_Wood.zatex", 80)
            for rx in np.linspace(x0 + 0.35, x1 - 0.35, max(4, int(sx * 0.9))):
                self.box(float(rx), y0 - 0.14, z0 + 0.32, 0.10, 0.14, 0.72, "#543728", ZA_MAT_PROP, "T_White.zatex", 40)
                self.box(float(rx), y0 - 0.14, z1 - 0.32, 0.10, 0.14, 0.72, "#543728", ZA_MAT_PROP, "T_White.zatex", 40)
        else:
            self.quad((x1, y0, z1), (x1, y0, z0), (cx, yr, z0), (cx, yr, z1), ((0, 2), (sz * 0.45, 2), (sz * 0.45, 0), (0, 0)), color, ZA_MAT_ROOF, "T_Roof.zatex", outline_w, (ridge_h, hx, 0), doublesided=True)
            self.quad((x0, y0, z0), (x0, y0, z1), (cx, yr, z1), (cx, yr, z0), ((0, 2), (sz * 0.45, 2), (sz * 0.45, 0), (0, 0)), color, ZA_MAT_ROOF, "T_Roof.zatex", outline_w, (-ridge_h, hx, 0), doublesided=True)
            self.tri((x0, y0, z1), (x1, y0, z1), (cx, yr, z1), ((0, 1), (1, 1), (0.5, 0)), ("#EFE6D8", "#EFE6D8", "#EFE6D8"), ZA_MAT_WALL, "T_Wall.zatex", outline_w, (0, 0, 1))
            self.tri((x1, y0, z0), (x0, y0, z0), (cx, yr, z0), ((0, 1), (1, 1), (0.5, 0)), ("#EFE6D8", "#EFE6D8", "#EFE6D8"), ZA_MAT_WALL, "T_Wall.zatex", outline_w, (0, 0, -1))
            self.box(cx, yr - 0.08, cz, 0.30, 0.24, hz * 2.0 + 0.14, "#475063", ZA_MAT_METAL, "T_White.zatex", outline_w)
            self.box(x0, y0 - 0.14, cz, 0.10, 0.16, hz * 2.0 + 0.04, "#5C3E2E", ZA_MAT_PROP, "T_Wood.zatex", 80)
            self.box(x1, y0 - 0.14, cz, 0.10, 0.16, hz * 2.0 + 0.04, "#5C3E2E", ZA_MAT_PROP, "T_Wood.zatex", 80)
            for rz in np.linspace(z0 + 0.35, z1 - 0.35, max(4, int(sz * 0.9))):
                self.box(x0 + 0.32, y0 - 0.14, float(rz), 0.72, 0.14, 0.10, "#543728", ZA_MAT_PROP, "T_White.zatex", 40)
                self.box(x1 - 0.32, y0 - 0.14, float(rz), 0.72, 0.14, 0.10, "#543728", ZA_MAT_PROP, "T_White.zatex", 40)

    def cylinder(self, cx, y0, cz, r0, r1, h, segs, color, mat_type, tex_name="T_White.zatex", outline_w=100, cap_top=True):
        c = hex_to_rgba8(color) if isinstance(color, str) else color
        for i in range(segs):
            a0 = (i / segs) * math.tau
            a1 = ((i + 1) / segs) * math.tau
            ca0, sa0 = math.cos(a0), math.sin(a0)
            ca1, sa1 = math.cos(a1), math.sin(a1)
            p0 = (cx + ca0 * r0, y0, cz + sa0 * r0)
            p1 = (cx + ca1 * r0, y0, cz + sa1 * r0)
            p2 = (cx + ca1 * r1, y0 + h, cz + sa1 * r1)
            p3 = (cx + ca0 * r1, y0 + h, cz + sa0 * r1)
            n = ((ca0 + ca1) * 0.5, (r0 - r1) / max(h, 0.1), (sa0 + sa1) * 0.5)
            self.quad(p0, p1, p2, p3, ((i / segs, 1.0), ((i + 1) / segs, 1.0), ((i + 1) / segs, 0.0), (i / segs, 0.0)), c, mat_type, tex_name, outline_w, n)
            if cap_top and r1 > 0.01:
                self.tri((cx, y0 + h, cz), p2, p3, ((0.5, 0.5), (1.0, 0.5), (0.5, 1.0)), (c, c, c), mat_type, tex_name, outline_w, (0, 1, 0))

    def tube_seg(self, p0, p1, r, segs, color, mat_type=ZA_MAT_METAL, outline_w=35):
        d = _sub(p1, p0)
        ln = math.sqrt(_dot(d, d))
        if ln < 1e-4:
            return
        t = (d[0] / ln, d[1] / ln, d[2] / ln)
        up = (0.0, 1.0, 0.0) if abs(t[1]) < 0.9 else (1.0, 0.0, 0.0)
        u = _norm3(_cross(t, up))
        v = _cross(t, u)
        for i in range(segs):
            a0 = (i / segs) * math.tau
            a1 = ((i + 1) / segs) * math.tau
            n0 = (u[0] * math.cos(a0) + v[0] * math.sin(a0), u[1] * math.cos(a0) + v[1] * math.sin(a0), u[2] * math.cos(a0) + v[2] * math.sin(a0))
            n1 = (u[0] * math.cos(a1) + v[0] * math.sin(a1), u[1] * math.cos(a1) + v[1] * math.sin(a1), u[2] * math.cos(a1) + v[2] * math.sin(a1))
            q0 = (p0[0] + n0[0] * r, p0[1] + n0[1] * r, p0[2] + n0[2] * r)
            q1 = (p0[0] + n1[0] * r, p0[1] + n1[1] * r, p0[2] + n1[2] * r)
            q2 = (p1[0] + n1[0] * r, p1[1] + n1[1] * r, p1[2] + n1[2] * r)
            q3 = (p1[0] + n0[0] * r, p1[1] + n0[1] * r, p1[2] + n0[2] * r)
            n = ((n0[0] + n1[0]) * 0.5, (n0[1] + n1[1]) * 0.5, (n0[2] + n1[2]) * 0.5)
            self.quad(q0, q1, q2, q3, ((0, 0), (1, 0), (1, 1), (0, 1)), color, mat_type, "T_White.zatex", outline_w, n)

    def sign_quad(self, center, width, height, face_dir, uv_rect, outline_w=45):
        u0, v0, u1, v1 = uv_rect
        hw, hh = width * 0.5, height * 0.5
        cx, cy, cz = center
        if face_dir == "-z":
            self.quad((cx + hw, cy - hh, cz), (cx - hw, cy - hh, cz), (cx - hw, cy + hh, cz), (cx + hw, cy + hh, cz), ((u0, v1), (u1, v1), (u1, v0), (u0, v0)), "#FFFFFF", ZA_MAT_SIGN, "T_Signs.zatex", outline_w, (0, 0, -1))
        elif face_dir == "+z":
            self.quad((cx - hw, cy - hh, cz), (cx + hw, cy - hh, cz), (cx + hw, cy + hh, cz), (cx - hw, cy + hh, cz), ((u0, v1), (u1, v1), (u1, v0), (u0, v0)), "#FFFFFF", ZA_MAT_SIGN, "T_Signs.zatex", outline_w, (0, 0, 1))
        elif face_dir == "+x":
            self.quad((cx, cy - hh, cz + hw), (cx, cy - hh, cz - hw), (cx, cy + hh, cz - hw), (cx, cy + hh, cz + hw), ((u0, v1), (u1, v1), (u1, v0), (u0, v0)), "#FFFFFF", ZA_MAT_SIGN, "T_Signs.zatex", outline_w, (1, 0, 0))
        elif face_dir == "-x":
            self.quad((cx, cy - hh, cz - hw), (cx, cy - hh, cz + hw), (cx, cy + hh, cz + hw), (cx, cy + hh, cz - hw), ((u0, v1), (u1, v1), (u1, v0), (u0, v0)), "#FFFFFF", ZA_MAT_SIGN, "T_Signs.zatex", outline_w, (-1, 0, 0))

    def save(self, path, min_y=None, max_y=None, header_flags=0, *, smooth_outline=True, weld=False):
        pos = np.asarray(self.pos, dtype=np.float32)
        nrm = np.asarray(self.nrm, dtype=np.float32)
        uv = np.asarray(self.uv, dtype=np.float32)
        col = np.asarray(self.col, dtype=np.uint8)
        mt = np.asarray(self.mt, dtype=np.uint8)
        ow = np.asarray(self.ow, dtype=np.uint8)
        sn = compute_smooth_normals(pos, nrm, quant=1000.0) if smooth_outline else nrm
        ao = self.ambient if hasattr(self, "ambient") else compute_mesh_ao(pos, nrm, min_y=min_y, max_y=max_y)
        indices = []
        submeshes = []
        for (mat_type, tex_name, sub_flags), idxs in self.buckets.items():
            if not idxs:
                continue
            off = len(indices)
            indices.extend(idxs)
            submeshes.append({
                "index_offset": off,
                "index_count": len(idxs),
                "mat_type": mat_type,
                "flags": sub_flags,
                "tint": (1.0, 1.0, 1.0, 1.0),
                "tex_name": tex_name,
            })
        write_zamesh(path, pos, nrm, sn, uv, col, mt, ow, ao, np.asarray(indices, dtype=np.uint32), submeshes, header_flags=header_flags,
                     packed_tangents=getattr(self, "packed_tangents", None), weld=weld,
                     level_name=getattr(self, "level_name", ""))


def _add_window_row(mb, y, zs, xs, w, h, face_dir, flowerbox=False):
    for cx, cz in zip(xs, zs):
        hw, hh = w * 0.5, h * 0.5
        if face_dir == "-z":
            mb.quad((cx + hw, y, cz), (cx - hw, y, cz), (cx - hw, y + h, cz), (cx + hw, y + h, cz), ((0, 1), (1, 1), (1, 0), (0, 0)), "#FFFFFF", ZA_MAT_GLASS, "T_Window.zatex", 60, (0, 0, -1))
            mb.box(cx, y - 0.11, cz - 0.10, w + 0.24, 0.11, 0.24, "#DFD8CE", ZA_MAT_WALL, "T_White.zatex", 80)
            mb.box(cx, y + h, cz - 0.09, w + 0.22, 0.10, 0.20, "#DFD8CE", ZA_MAT_WALL, "T_White.zatex", 75)
            mb.box(cx - hw - 0.05, y, cz - 0.05, 0.09, h, 0.12, "#F2EDE6", ZA_MAT_WALL, "T_White.zatex", 55)
            mb.box(cx + hw + 0.05, y, cz - 0.05, 0.09, h, 0.12, "#F2EDE6", ZA_MAT_WALL, "T_White.zatex", 55)
        elif face_dir == "+z":
            mb.quad((cx - hw, y, cz), (cx + hw, y, cz), (cx + hw, y + h, cz), (cx - hw, y + h, cz), ((0, 1), (1, 1), (1, 0), (0, 0)), "#FFFFFF", ZA_MAT_GLASS, "T_Window.zatex", 60, (0, 0, 1))
            mb.box(cx, y - 0.11, cz + 0.10, w + 0.24, 0.11, 0.24, "#DFD8CE", ZA_MAT_WALL, "T_White.zatex", 80)
            mb.box(cx, y + h, cz + 0.09, w + 0.22, 0.10, 0.20, "#DFD8CE", ZA_MAT_WALL, "T_White.zatex", 75)
            mb.box(cx - hw - 0.05, y, cz + 0.05, 0.09, h, 0.12, "#F2EDE6", ZA_MAT_WALL, "T_White.zatex", 55)
            mb.box(cx + hw + 0.05, y, cz + 0.05, 0.09, h, 0.12, "#F2EDE6", ZA_MAT_WALL, "T_White.zatex", 55)
            if flowerbox:
                mb.box(cx, y - 0.05, cz + 0.24, w * 0.85, 0.20, 0.24, "#8F6044", ZA_MAT_PROP, "T_Wood.zatex", 60)
                for ox, fc in ((-0.32, "#F2A8BD"), (0.0, "#A8A6DB"), (0.32, "#F5B89E")):
                    mb.box(cx + ox, y + 0.15, cz + 0.24, 0.24, 0.18, 0.20, fc, ZA_MAT_PROP, "T_White.zatex", 40)
        elif face_dir == "+x":
            mb.quad((cx, y, cz + hw), (cx, y, cz - hw), (cx, y + h, cz - hw), (cx, y + h, cz + hw), ((0, 1), (1, 1), (1, 0), (0, 0)), "#FFFFFF", ZA_MAT_GLASS, "T_Window.zatex", 60, (1, 0, 0))
            mb.box(cx + 0.10, y - 0.11, cz, 0.24, 0.11, w + 0.24, "#DFD8CE", ZA_MAT_WALL, "T_White.zatex", 80)
            mb.box(cx + 0.09, y + h, cz, 0.20, 0.10, w + 0.22, "#DFD8CE", ZA_MAT_WALL, "T_White.zatex", 75)
            if flowerbox:
                mb.box(cx + 0.24, y - 0.05, cz, 0.24, 0.20, w * 0.85, "#8F6044", ZA_MAT_PROP, "T_Wood.zatex", 60)
                for oz, fc in ((-0.32, "#F2A8BD"), (0.0, "#7AA87E"), (0.32, "#E8A2B8")):
                    mb.box(cx + 0.24, y + 0.15, cz + oz, 0.20, 0.18, 0.24, fc, ZA_MAT_PROP, "T_White.zatex", 40)
        elif face_dir == "-x":
            mb.quad((cx, y, cz - hw), (cx, y, cz + hw), (cx, y + h, cz + hw), (cx, y + h, cz - hw), ((0, 1), (1, 1), (1, 0), (0, 0)), "#FFFFFF", ZA_MAT_GLASS, "T_Window.zatex", 60, (-1, 0, 0))
            mb.box(cx - 0.10, y - 0.11, cz, 0.24, 0.11, w + 0.24, "#DFD8CE", ZA_MAT_WALL, "T_White.zatex", 80)
            mb.box(cx - 0.09, y + h, cz, 0.20, 0.10, w + 0.22, "#DFD8CE", ZA_MAT_WALL, "T_White.zatex", 75)
            if flowerbox:
                mb.box(cx - 0.24, y - 0.05, cz, 0.24, 0.20, w * 0.85, "#8F6044", ZA_MAT_PROP, "T_Wood.zatex", 60)
                for oz, fc in ((-0.32, "#A8A6DB"), (0.0, "#7AA87E"), (0.32, "#F2B0C0")):
                    mb.box(cx - 0.24, y + 0.15, cz + oz, 0.20, 0.18, 0.24, fc, ZA_MAT_PROP, "T_White.zatex", 40)


def _add_bicycle(mb, cx, y0, cz, yaw=0.0, frame_hex="#5B869C", on_slope=False):
    c, s = math.cos(yaw), math.sin(yaw)

    def pt(lx, ly, lz):
        wx = cx + lx * c + lz * s
        wz = cz - lx * s + lz * c
        wy = (slope_y(wz) + 0.14 + ly) if on_slope else (y0 + ly)
        return (wx, wy, wz)

    wr = 0.30
    for wz in (-0.48, 0.48):
        segs = 10
        for i in range(segs):
            a0 = (i / segs) * math.tau
            a1 = ((i + 1) / segs) * math.tau
            mb.tube_seg(pt(0.0, wr + math.sin(a0) * wr, wz + math.cos(a0) * wr), pt(0.0, wr + math.sin(a1) * wr, wz + math.cos(a1) * wr), 0.025, 4, "#303542", ZA_MAT_METAL, 20)
        for sp in range(0, segs, 2):
            a = (sp / segs) * math.tau
            mb.tube_seg(pt(0.0, wr, wz), pt(0.0, wr + math.sin(a) * wr, wz + math.cos(a) * wr), 0.008, 3, "#B8C0CF", ZA_MAT_METAL, 0)
    mb.tube_seg(pt(0.0, wr, -0.48), pt(0.0, wr + 0.04, 0.05), 0.020, 4, frame_hex, ZA_MAT_METAL, 20)
    mb.tube_seg(pt(0.0, wr + 0.04, 0.05), pt(0.0, wr + 0.46, 0.32), 0.022, 4, frame_hex, ZA_MAT_METAL, 20)
    mb.tube_seg(pt(0.0, wr + 0.04, 0.05), pt(0.0, wr + 0.44, -0.10), 0.020, 4, frame_hex, ZA_MAT_METAL, 20)
    mb.tube_seg(pt(0.0, wr, 0.48), pt(0.0, wr + 0.56, 0.34), 0.018, 4, frame_hex, ZA_MAT_METAL, 20)
    mb.tube_seg(pt(-0.22, wr + 0.58, 0.34), pt(0.22, wr + 0.58, 0.34), 0.016, 4, "#C5CCD9", ZA_MAT_METAL, 0)
    mb.box(pt(0.0, wr + 0.46, -0.10)[0], pt(0.0, wr + 0.46, -0.10)[1], pt(0.0, wr + 0.46, -0.10)[2], 0.14, 0.05, 0.22, "#634131", ZA_MAT_PROP, "T_White.zatex", 30)
    mb.box(pt(0.0, wr + 0.36, 0.46)[0], pt(0.0, wr + 0.36, 0.46)[1], pt(0.0, wr + 0.36, 0.46)[2], 0.26, 0.18, 0.20, "#9FA8BA", ZA_MAT_METAL, "T_White.zatex", 30)


def _add_potted_plant(mb, cx, y0, cz, flower_hex="#A8A6DB"):
    mb.cylinder(cx, y0, cz, 0.19, 0.25, 0.34, 10, "#B56E55", ZA_MAT_PROP, "T_White.zatex", 55)
    mb.cylinder(cx, y0 + 0.30, cz, 0.23, 0.23, 0.04, 10, "#4A362C", ZA_MAT_PROP, "T_White.zatex", 0)
    mb.cylinder(cx, y0 + 0.32, cz, 0.26, 0.26, 0.05, 10, "#A05E47", ZA_MAT_PROP, "T_White.zatex", 40)
    _add_canopy_cluster(mb, cx, y0 + 0.50, cz, 0.34, (0.52, 0.52, 0.98, 0.98), "#4D825D", "#90BA7C", int(abs(cx * 17 + cz * 31)) + 5)
    _add_canopy_cluster(mb, cx, y0 + 0.58, cz, 0.22, (0.02, 0.52, 0.48, 0.98), flower_hex, "#FCE8F0", int(abs(cx * 23 + cz * 13)) + 9)


def _build_ground(meshes_dir):
    mb = MeshBuf()
    # Elevated Nagisa Academy courtyard plaza.
    mb.quad((-24, TERRACE_Y, 33), (24, TERRACE_Y, 33), (24, TERRACE_Y, 4), (-24, TERRACE_Y, 4), ((0, 12), (18, 12), (18, 0), (0, 0)), "#ECE5DA", ZA_MAT_ROAD, "T_Sidewalk.zatex", 0, (0, 1, 0))
    mb.box(-15.1, 0.0, 4.3, 17.8, TERRACE_Y, 0.65, "#CFCBC6", ZA_MAT_WALL, "T_Wall.zatex", 100)
    mb.box(15.1, 0.0, 4.3, 17.8, TERRACE_Y, 0.65, "#CFCBC6", ZA_MAT_WALL, "T_Wall.zatex", 100)
    mb.box(-24.2, -0.4, 18.5, 0.8, TERRACE_Y + 0.4, 29.5, "#CFCBC6", ZA_MAT_WALL, "T_Wall.zatex", 100)
    mb.box(24.2, -0.4, 18.5, 0.8, TERRACE_Y + 0.4, 29.5, "#CFCBC6", ZA_MAT_WALL, "T_Wall.zatex", 100)
    mb.quad((-3.4, TERRACE_Y + 0.015, 22), (3.4, TERRACE_Y + 0.015, 22), (3.4, TERRACE_Y + 0.015, 4), (-3.4, TERRACE_Y + 0.015, 4), ((0, 6), (2, 6), (2, 0), (0, 0)), "#F4EFE6", ZA_MAT_ROAD, "T_Road.zatex", 0, (0, 1, 0))

    # Shiozaka Japanese sloped street: asphalt carriageway + raised sidewalks + curbs + crosswalk.
    segs = 12
    for i in range(segs):
        t0 = i / segs
        t1 = (i + 1) / segs
        za = SLOPE_Z_MIN + (SLOPE_Z_MAX - SLOPE_Z_MIN) * t0
        zb = SLOPE_Z_MIN + (SLOPE_Z_MAX - SLOPE_Z_MIN) * t1
        ya = slope_y(za)
        yb = slope_y(zb)
        nz = -(yb - ya) / (zb - za)
        mb.quad((-3.4, ya, za), (-3.4, yb, zb), (3.4, yb, zb), (3.4, ya, za), ((0, t0 * 3.0), (0, t1 * 3.0), (1, t1 * 3.0), (1, t0 * 3.0)), "#FFFFFF", ZA_MAT_ROAD, "T_Asphalt_Lane.zatex", 0, (0, 1.0, nz))
        # Raised sidewalks on both sides with vertical curb riser.
        for sgn in (-1.0, 1.0):
            x_in, x_out = sgn * 3.4, sgn * 6.5
            xa, xb = (x_out, x_in) if sgn < 0 else (x_in, x_out)
            mb.quad((xa, ya + 0.14, za), (xa, yb + 0.14, zb), (xb, yb + 0.14, zb), (xb, ya + 0.14, za), ((0, t0 * 5.0), (0, t1 * 5.0), (1.5, t1 * 5.0), (1.5, t0 * 5.0)), "#EFEAE1", ZA_MAT_ROAD, "T_Sidewalk.zatex", 0, (0, 1.0, nz))
            curb_n = (1.0, 0.0, 0.0) if sgn < 0 else (-1.0, 0.0, 0.0)
            mb.quad((x_in, ya, za), (x_in, yb, zb), (x_in, yb + 0.14, zb), (x_in, ya + 0.14, za), ((0, 0), (1, 0), (1, 0.2), (0, 0.2)), "#BEB8B0", ZA_MAT_WALL, "T_White.zatex", 55, curb_n)
            # Outer hillside grass banks.
            gx0, gx1 = (-38.0, -6.5) if sgn < 0 else (6.5, 38.0)
            mb.quad((gx0, ya, za), (gx0, yb, zb), (gx1, yb, zb), (gx1, ya, za), ((0, 0), (0, 4), (8, 4), (8, 0)), "#7A9E74", ZA_MAT_TERRAIN, "T_Wall.zatex", 0, (0, 1.0, nz))

    # Crisp pedestrian zebra crosswalk at bottom of Shiozaka lane.
    for cx in np.linspace(-2.5, 2.5, 6):
        z0, z1 = -13.5, -11.9
        y0, y1 = slope_y(z0) + 0.015, slope_y(z1) + 0.015
        mb.quad((float(cx) - 0.26, y0, z0), (float(cx) - 0.26, y1, z1), (float(cx) + 0.26, y1, z1), (float(cx) + 0.26, y0, z0), ((0, 0), (0, 1), (1, 1), (1, 0)), "#F7F4EE", ZA_MAT_ROAD, "T_White.zatex", 0, (0, 1, 0))
    # Slope-aligned manhole disc & drainage grates matching Shiozaka pitch cleanly.
    mcx, mcz, mr = 0.85, -5.2, 0.36
    m_nrm = _norm3((0.0, 1.0, -TERRACE_Y / (SLOPE_Z_MAX - SLOPE_Z_MIN)))
    for i in range(14):
        a0 = (i / 14.0) * math.tau
        a1 = ((i + 1) / 14.0) * math.tau
        z0 = mcz + math.sin(a0) * mr
        z1 = mcz + math.sin(a1) * mr
        mb.tri(
            (mcx, slope_y(mcz) + 0.016, mcz),
            (mcx + math.cos(a1) * mr, slope_y(z1) + 0.016, z1),
            (mcx + math.cos(a0) * mr, slope_y(z0) + 0.016, z0),
            ((0.5, 0.5), (1, 0.5), (0.5, 1)),
            ("#464E5E", "#464E5E", "#464E5E"), ZA_MAT_METAL, "T_White.zatex", 20, m_nrm,
        )
    for gz in (-10.0, -3.0, 2.0):
        za, zb = gz - 0.28, gz + 0.28
        ya, yb = slope_y(za) + 0.015, slope_y(zb) + 0.015
        mb.quad((-3.32, ya, za), (-3.32, yb, zb), (-2.88, yb, zb), (-2.88, ya, za), ((0, 0), (0, 1), (1, 1), (1, 0)), "#4A5262", ZA_MAT_METAL, "T_White.zatex", 18, m_nrm)
        mb.quad((2.88, ya, za), (2.88, yb, zb), (3.32, yb, zb), (3.32, ya, za), ((0, 0), (0, 1), (1, 1), (1, 0)), "#4A5262", ZA_MAT_METAL, "T_White.zatex", 18, m_nrm)

    # White Japanese sidewalk guardrail segment on upper slope.
    for sgn in (-1.0, 1.0):
        gx = sgn * 3.55
        for rz in (-2.5, 0.0, 2.5):
            gy = slope_y(rz) + 0.14
            mb.box(gx, gy, rz, 0.08, 0.80, 0.08, "#F2EFE8", ZA_MAT_METAL, "T_White.zatex", 50)
        for i in range(2):
            za = -2.5 + i * 2.5
            zb = za + 2.5
            ya = slope_y(za) + 0.14
            yb = slope_y(zb) + 0.14
            mb.tube_seg((gx, ya + 0.72, za), (gx, yb + 0.72, zb), 0.04, 6, "#F2EFE8", ZA_MAT_METAL, 35)
            mb.tube_seg((gx, ya + 0.44, za), (gx, yb + 0.44, zb), 0.028, 6, "#E4E0D8", ZA_MAT_METAL, 25)

    mb.quad((-46, TERRACE_Y, 34), (-24, TERRACE_Y, 34), (-24, TERRACE_Y, 4), (-46, TERRACE_Y, 4), ((0, 6), (6, 6), (6, 0), (0, 0)), "#6F976C", ZA_MAT_TERRAIN, "T_Wall.zatex", 0, (0, 1, 0))
    mb.quad((24, TERRACE_Y, 34), (46, TERRACE_Y, 34), (46, TERRACE_Y, 4), (24, TERRACE_Y, 4), ((0, 6), (6, 6), (6, 0), (0, 0)), "#6F976C", ZA_MAT_TERRAIN, "T_Wall.zatex", 0, (0, 1, 0))

    # Coastal promenade esplanade + beveled seawall + harbor railing.
    mb.quad((-42, 0.0, -14.0), (42, 0.0, -14.0), (42, 0.0, -24.2), (-42, 0.0, -24.2), ((0, 4), (24, 4), (24, 0), (0, 0)), "#EAE2D7", ZA_MAT_ROAD, "T_Sidewalk.zatex", 0, (0, 1, 0))
    mb.box(0.0, WATER_Y - 1.2, -24.4, 84.0, 1.2 - WATER_Y, 0.78, "#BEB8BE", ZA_MAT_WALL, "T_Wall.zatex", 100)
    mb.box(0.0, 0.0, -24.15, 84.0, 0.42, 0.60, "#E5DED4", ZA_MAT_WALL, "T_White.zatex", 105)
    mb.box(0.0, 0.42, -24.15, 84.2, 0.08, 0.68, "#D4CCC2", ZA_MAT_WALL, "T_White.zatex", 90)
    for x in range(-38, 40, 4):
        mb.box(x, 0.50, -24.15, 0.12, 0.66, 0.12, "#404C66", ZA_MAT_METAL, "T_White.zatex", 65)
    mb.box(0.0, 1.12, -24.15, 76.4, 0.07, 0.10, "#404C66", ZA_MAT_METAL, "T_White.zatex", 75)
    mb.box(0.0, 0.80, -24.15, 76.4, 0.045, 0.06, "#5B667D", ZA_MAT_METAL, "T_White.zatex", 55)

    # 2 seaside wooden benches facing Mt. Fuji.
    for bx in (-14.0, 14.0):
        mb.box(bx, 0.42, -22.2, 2.2, 0.08, 0.54, "#B87E52", ZA_MAT_PROP, "T_Wood.zatex", 80)
        mb.box(bx, 0.68, -21.96, 2.2, 0.34, 0.07, "#B87E52", ZA_MAT_PROP, "T_Wood.zatex", 80)
        for lx in (bx - 0.88, bx + 0.88):
            mb.box(lx, 0.0, -22.2, 0.12, 0.44, 0.48, "#3F4B66", ZA_MAT_METAL, "T_White.zatex", 65)
            mb.box(lx, 0.44, -21.96, 0.08, 0.58, 0.08, "#3F4B66", ZA_MAT_METAL, "T_White.zatex", 55)

    mb.save(os.path.join(meshes_dir, "town_ground.zamesh"), min_y=-2.0, max_y=TERRACE_Y + 1.2)


def _build_academy(meshes_dir):
    mb = MeshBuf()
    y0 = TERRACE_Y
    mb.box(0.0, y0, 26.8, 36.0, 11.4, 9.2, "#FAF1E2", ZA_MAT_WALL, "T_Wall.zatex", 125, uv_scale=0.14)
    # Warm stone dado base & horizontal floor cornices.
    mb.box(0.0, y0, 22.18, 36.2, 0.92, 0.24, "#DFD5C8", ZA_MAT_WALL, "T_White.zatex", 80)
    for fy in (y0 + 3.8, y0 + 7.6, y0 + 11.2):
        mb.box(0.0, fy, 26.8, 36.5, 0.30, 9.65, "#E8DFD2", ZA_MAT_WALL, "T_White.zatex", 100)
    mb.box(0.0, y0 + 11.5, 26.8, 36.9, 0.92, 10.0, "#D6CEC6", ZA_MAT_WALL, "T_White.zatex", 110)
    # Rooftop safety fence.
    for rx in range(-18, 20, 3):
        mb.box(rx, y0 + 12.42, 21.95, 0.07, 1.05, 0.07, "#4D5870", ZA_MAT_METAL, "T_White.zatex", 35)
    mb.box(0.0, y0 + 13.42, 21.95, 36.2, 0.055, 0.06, "#4D5870", ZA_MAT_METAL, "T_White.zatex", 40)
    mb.box(0.0, y0 + 12.92, 21.95, 36.2, 0.04, 0.05, "#606B82", ZA_MAT_METAL, "T_White.zatex", 30)

    # Clock tower gable with brass-rimmed face & hands.
    mb.box(0.0, y0 + 12.3, 22.8, 7.2, 2.45, 2.4, "#FAF1E2", ZA_MAT_WALL, "T_Wall.zatex", 125)
    mb.gable_roof(0.0, y0 + 14.75, 22.8, 7.4, 2.6, 1.85, 0.50, "#4F617D", ridge_along_x=True)
    ccx, ccy, ccz, cr = 0.0, y0 + 13.55, 21.52, 0.80
    for i in range(16):
        a0 = (i / 16.0) * math.tau
        a1 = ((i + 1) / 16.0) * math.tau
        mb.tri((ccx, ccy, ccz), (ccx + math.cos(a1) * (cr + 0.09), ccy + math.sin(a1) * (cr + 0.09), ccz), (ccx + math.cos(a0) * (cr + 0.09), ccy + math.sin(a0) * (cr + 0.09), ccz), ((0.5, 0.5), (1, 0.5), (0.5, 1)), ("#C9A66B", "#C9A66B", "#C9A66B"), ZA_MAT_METAL, "T_White.zatex", 0, (0, 0, -1))
        mb.tri((ccx, ccy, ccz - 0.02), (ccx + math.cos(a1) * cr, ccy + math.sin(a1) * cr, ccz - 0.02), (ccx + math.cos(a0) * cr, ccy + math.sin(a0) * cr, ccz - 0.02), ((0.5, 0.5), (1, 0.5), (0.5, 1)), ("#FAF6EE", "#FAF6EE", "#FAF6EE"), ZA_MAT_SIGN, "T_White.zatex", 0, (0, 0, -1))
    mb.box(ccx, ccy, ccz - 0.05, 0.07, 0.52, 0.04, "#2A3552", ZA_MAT_METAL, "T_White.zatex", 35)
    mb.box(ccx + 0.16, ccy - 0.03, ccz - 0.05, 0.36, 0.07, 0.04, "#2A3552", ZA_MAT_METAL, "T_White.zatex", 35)

    # Curved glass rotunda + welcoming entrance canopy & twin columns.
    segs = 12
    rad = 3.8
    for i in range(segs):
        a0 = math.pi + (i / segs) * math.pi
        a1 = math.pi + ((i + 1) / segs) * math.pi
        x0, z0 = math.cos(a0) * rad, 22.2 + math.sin(a0) * rad
        x1, z1 = math.cos(a1) * rad, 22.2 + math.sin(a1) * rad
        n = (math.cos((a0 + a1) * 0.5), 0.0, math.sin((a0 + a1) * 0.5))
        for fy0, fy1 in ((y0 + 0.15, y0 + 3.55), (y0 + 3.85, y0 + 7.15)):
            mb.quad((x0, fy0, z0), (x1, fy0, z1), (x1, fy1, z1), (x0, fy1, z0), ((0, 1), (1, 1), (1, 0), (0, 0)), "#FFFFFF", ZA_MAT_GLASS, "T_Window.zatex", 55, n)
        mb.box(x0, y0, z0, 0.24, 7.4, 0.24, "#ECE4D8", ZA_MAT_WALL, "T_White.zatex", 70)
    mb.cylinder(0.0, y0 + 3.52, 22.2, rad + 0.14, rad + 0.14, 0.32, 16, "#E7DDD0", ZA_MAT_WALL, "T_White.zatex", 90)
    mb.cylinder(0.0, y0 + 7.2, 22.2, rad + 0.38, rad + 0.38, 0.42, 16, "#4F617D", ZA_MAT_ROOF, "T_Roof.zatex", 120)
    mb.box(0.0, y0 + 3.15, 17.8, 5.2, 0.22, 2.2, "#4F617D", ZA_MAT_ROOF, "T_White.zatex", 95)
    mb.box(-2.2, y0, 17.0, 0.22, 3.15, 0.22, "#ECE4D8", ZA_MAT_WALL, "T_White.zatex", 70)
    mb.box(2.2, y0, 17.0, 0.22, 3.15, 0.22, "#ECE4D8", ZA_MAT_WALL, "T_White.zatex", 70)

    win_xs = [-15.2, -11.4, -7.6, 7.6, 11.4, 15.2]
    for fy in (y0 + 1.15, y0 + 4.95, y0 + 8.65):
        _add_window_row(mb, fy, [22.14] * len(win_xs), win_xs, 2.5, 2.05, "-z")

    # Courtyard wall, brick piers with glowing gate lamps, wrought-iron gates tucked behind piers & clear plaque.
    for side in (-1.0, 1.0):
        mb.box(side * 13.6, y0, 4.6, 20.0, 1.35, 0.52, "#F2E9DB", ZA_MAT_WALL, "T_Wall.zatex", 110)
        mb.box(side * 13.6, y0 + 1.35, 4.6, 20.2, 0.16, 0.64, "#D6CEC6", ZA_MAT_WALL, "T_White.zatex", 90)
        px = side * 3.35
        mb.box(px, y0, 4.6, 0.96, 2.55, 0.96, "#FFFFFF", ZA_MAT_BRICK, "T_Brick.zatex", 125, uv_scale=0.55)
        mb.box(px, y0 + 2.55, 4.6, 1.14, 0.20, 1.14, "#E4DDD3", ZA_MAT_WALL, "T_White.zatex", 105)
        mb.box(px, y0 + 2.75, 4.6, 0.42, 0.40, 0.42, "#FFE1A8", ZA_MAT_EMISSIVE, "T_White.zatex", 0)
        mb.box(px, y0 + 3.15, 4.6, 0.54, 0.10, 0.54, "#354059", ZA_MAT_METAL, "T_White.zatex", 55)
        # Gate leaves tucked cleanly inward beside the garden wall (clear of plaque from approach).
        gx = px + side * 0.12
        gz0, gz1 = 5.18, 7.12
        mb.box(gx, y0 + 0.08, 5.14, 0.12, 1.48, 0.12, "#354059", ZA_MAT_METAL, "T_White.zatex", 70)
        mb.box(gx, y0 + 0.22, (gz0 + gz1) * 0.5, 0.06, 0.08, gz1 - gz0, "#354059", ZA_MAT_METAL, "T_White.zatex", 65)
        mb.box(gx, y0 + 1.38, (gz0 + gz1) * 0.5, 0.06, 0.08, gz1 - gz0, "#354059", ZA_MAT_METAL, "T_White.zatex", 65)
        for bi in range(8):
            bz = gz0 + (gz1 - gz0) * (bi / 7.0)
            mb.box(gx, y0 + 0.08, bz, 0.045, 1.50, 0.045, "#3E4B68", ZA_MAT_METAL, "T_White.zatex", 45)
            mb.box(gx, y0 + 1.60, bz, 0.075, 0.075, 0.075, "#C9A66B", ZA_MAT_METAL, "T_White.zatex", 35)

    # Raised Nagisa Academy brass-cream plaque (clear above iron gates from every angle).
    mb.sign_quad((3.35, y0 + 2.02, 4.08), 1.48, 0.74, "-z", (0.0, 0.0, 0.5, 0.5), 45)
    mb.sign_quad((3.35, y0 + 2.02, 5.12), 1.48, 0.74, "+z", (0.0, 0.0, 0.5, 0.5), 45)

    # Campus wooden bulletin noticeboard tucked cleanly near school wing (clear of title menu).
    mb.box(-7.6, y0, 17.8, 0.14, 1.95, 0.14, "#613F2F", ZA_MAT_PROP, "T_Wood.zatex", 70)
    mb.box(-6.0, y0, 17.8, 0.14, 1.95, 0.14, "#613F2F", ZA_MAT_PROP, "T_Wood.zatex", 70)
    mb.box(-6.8, y0 + 0.90, 17.8, 1.75, 1.05, 0.12, "#805840", ZA_MAT_PROP, "T_Wood.zatex", 70)
    mb.box(-6.8, y0 + 1.95, 17.8, 1.95, 0.14, 0.36, "#4F617D", ZA_MAT_ROOF, "T_White.zatex", 65)
    for fx, fc in ((-7.25, "#FAF4E6"), (-6.8, "#F6DCE0"), (-6.35, "#DCEBF5")):
        mb.box(fx, y0 + 1.15, 17.72, 0.36, 0.48, 0.03, fc, ZA_MAT_PROP, "T_White.zatex", 0)

    # Covered courtyard bicycle shelter + 3 parked mamachari bicycles.
    mb.box(-16.5, y0 + 2.15, 14.2, 4.6, 0.14, 2.4, "#5A6B88", ZA_MAT_ROOF, "T_White.zatex", 80)
    for px in (-18.5, -14.5):
        for pz in (13.2, 15.2):
            mb.box(px, y0, pz, 0.12, 2.15, 0.12, "#465169", ZA_MAT_METAL, "T_White.zatex", 55)
    for bi, (bx, col) in enumerate(((-17.7, "#5B869C"), (-16.5, "#C96A58"), (-15.3, "#6D8C85"))):
        _add_bicycle(mb, bx, y0, 14.2, yaw=0.05 * (bi - 1), frame_hex=col)

    # 4 cedar courtyard benches WITH vertical backrest support struts (zero floating!).
    for (bx, bz) in ((-8.2, 10.6), (8.2, 10.6), (-8.2, 16.4), (8.2, 16.4)):
        mb.box(bx, y0 + 0.42, bz, 2.1, 0.09, 0.56, "#B98054", ZA_MAT_PROP, "T_Wood.zatex", 85)
        mb.box(bx, y0 + 0.68, bz + 0.24, 2.1, 0.34, 0.07, "#B98054", ZA_MAT_PROP, "T_Wood.zatex", 85)
        for lx in (bx - 0.85, bx + 0.85):
            mb.box(lx, y0, bz, 0.12, 0.44, 0.46, "#3F4B66", ZA_MAT_METAL, "T_White.zatex", 70)
            mb.box(lx, y0 + 0.44, bz + 0.24, 0.08, 0.58, 0.08, "#3F4B66", ZA_MAT_METAL, "T_White.zatex", 60)

    # Brick planter beds filled solidly with rich dark soil up to rim.
    for side in (-1.0, 1.0):
        mb.box(side * 6.9, y0, 6.4, 3.2, 0.44, 1.6, "#FFFFFF", ZA_MAT_BRICK, "T_Brick.zatex", 105, uv_scale=0.6)
        mb.box(side * 6.9, y0 + 0.44, 6.4, 3.35, 0.09, 1.75, "#DDD6CE", ZA_MAT_WALL, "T_White.zatex", 90)
        mb.box(side * 6.9, y0 + 0.40, 6.4, 2.90, 0.10, 1.32, "#4B3B31", ZA_MAT_TERRAIN, "T_White.zatex", 0)

    mb.save(os.path.join(meshes_dir, "nagisa_academy.zamesh"), min_y=y0, max_y=y0 + 16.5)


def _add_balcony(mb, cx, by, cz, w, d, face_dir, laundry=False):
    mb.box(cx, by, cz, w, 0.16, d, "#DDD5CA", ZA_MAT_WALL, "T_White.zatex", 75)
    hx, hz = w * 0.5, d * 0.5
    if face_dir == "+x":
        mb.box(cx + hx - 0.05, by + 0.96, cz, 0.08, 0.07, d, "#465169", ZA_MAT_METAL, "T_White.zatex", 45)
        for bz in np.linspace(cz - hz + 0.1, cz + hz - 0.1, 8):
            mb.box(cx + hx - 0.05, by + 0.16, float(bz), 0.04, 0.80, 0.04, "#546078", ZA_MAT_METAL, "T_White.zatex", 20)
        if laundry:
            mb.tube_seg((cx + 0.12, by + 1.48, cz - hz + 0.25), (cx + 0.12, by + 1.48, cz + hz - 0.25), 0.025, 4, "#C5CCD9", ZA_MAT_METAL, 0)
            for oz, lc in ((-0.7, "#FAF4EE"), (0.0, "#A8CBE8"), (0.7, "#F2C4C4")):
                mb.quad((cx + 0.14, by + 0.72, cz + oz - 0.28), (cx + 0.14, by + 0.72, cz + oz + 0.28), (cx + 0.14, by + 1.48, cz + oz + 0.28), (cx + 0.14, by + 1.48, cz + oz - 0.28), ((0, 1), (1, 1), (1, 0), (0, 0)), lc, ZA_MAT_PROP, "T_White.zatex", 25, (1, 0, 0), doublesided=True)
    elif face_dir == "-x":
        mb.box(cx - hx + 0.05, by + 0.96, cz, 0.08, 0.07, d, "#465169", ZA_MAT_METAL, "T_White.zatex", 45)
        for bz in np.linspace(cz - hz + 0.1, cz + hz - 0.1, 8):
            mb.box(cx - hx + 0.05, by + 0.16, float(bz), 0.04, 0.80, 0.04, "#546078", ZA_MAT_METAL, "T_White.zatex", 20)
        if laundry:
            mb.tube_seg((cx - 0.12, by + 1.48, cz - hz + 0.25), (cx - 0.12, by + 1.48, cz + hz - 0.25), 0.025, 4, "#C5CCD9", ZA_MAT_METAL, 0)
            for oz, lc in ((-0.7, "#FAF4EE"), (0.0, "#E8D4C2"), (0.7, "#C8E0D4")):
                mb.quad((cx - 0.14, by + 0.72, cz + oz + 0.28), (cx - 0.14, by + 0.72, cz + oz - 0.28), (cx - 0.14, by + 1.48, cz + oz - 0.28), (cx - 0.14, by + 1.48, cz + oz + 0.28), ((0, 1), (1, 1), (1, 0), (0, 0)), lc, ZA_MAT_PROP, "T_White.zatex", 25, (-1, 0, 0), doublesided=True)


def _add_house(mb, cx, cz, w, d, h, wall_hex, roof_hex, face_dir, ridge_along_x=False, is_shop=False, laundry=False):
    by = slope_y(cz)
    mb.box(cx, by - 1.6, cz, w, h + 1.6, d, wall_hex, ZA_MAT_WALL, "T_Wall.zatex", 125, uv_scale=0.18)
    mb.box(cx, by - 0.1, cz, w + 0.16, 1.38, d + 0.16, "#B8845A", ZA_MAT_WALL, "T_Wood.zatex", 105, uv_scale=0.35)
    mb.gable_roof(cx, by + h, cz, w, d, 2.15, 0.74, roof_hex, ridge_along_x=ridge_along_x)
    mb.box(cx, by + 2.88, cz, w + 0.20, 0.18, d + 0.20, "#E2D9CE", ZA_MAT_WALL, "T_White.zatex", 80)
    # Corner rain downpipes.
    for sx in (-1.0, 1.0):
        px = cx + sx * (w * 0.5 + 0.06)
        mb.cylinder(px, by - 0.2, cz + d * 0.5 + 0.04, 0.04, 0.04, h + 0.1, 6, "#555D6E", ZA_MAT_METAL, "T_White.zatex", 0)
    # South/North windows with flowerboxes so no house face ever looks like a blank box.
    _add_window_row(mb, by + h - 2.35, [cz + d * 0.5 + 0.04] * 2, [cx - 1.6, cx + 1.6], 1.4, 1.25, "+z", flowerbox=True)
    _add_window_row(mb, by + h - 2.35, [cz - d * 0.5 - 0.04] * 2, [cx - 1.6, cx + 1.6], 1.4, 1.25, "-z")
    # Exterior white AC condenser unit on side wall.
    acx = cx + (w * 0.5 - 1.1 if face_dir == "+x" else -w * 0.5 + 1.1)
    mb.box(acx, by + 0.48, cz + d * 0.5 + 0.22, 0.78, 0.56, 0.34, "#ECEAE4", ZA_MAT_PROP, "T_White.zatex", 55)
    mb.cylinder(acx - 0.14, by + 0.56, cz + d * 0.5 + 0.40, 0.18, 0.18, 0.03, 10, "#4A5262", ZA_MAT_METAL, "T_White.zatex", 0)

    if face_dir == "+x":
        _add_window_row(mb, by + h - 2.35, [cz - 1.2, cz + 1.2], [cx + w * 0.5 + 0.04] * 2, 1.5, 1.35, "+x", flowerbox=(not is_shop))
        if not is_shop:
            _add_balcony(mb, cx + w * 0.5 + 0.52, by + 2.94, cz, 1.04, d * 0.72, "+x", laundry=laundry)
            # Wooden koshi privacy slats on ground floor facade.
            for kz in np.linspace(cz - 1.2, cz + 1.2, 8):
                mb.box(cx + w * 0.5 + 0.14, by + 0.1, float(kz), 0.05, 2.25, 0.06, "#7A5238", ZA_MAT_PROP, "T_Wood.zatex", 30)
    elif face_dir == "-x":
        _add_window_row(mb, by + h - 2.35, [cz - 1.2, cz + 1.2], [cx - w * 0.5 - 0.04] * 2, 1.5, 1.35, "-x", flowerbox=(not is_shop))
        if not is_shop:
            _add_balcony(mb, cx - w * 0.5 - 0.52, by + 2.94, cz, 1.04, d * 0.72, "-x", laundry=laundry)
            for kz in np.linspace(cz - 1.2, cz + 1.2, 8):
                mb.box(cx - w * 0.5 - 0.14, by + 0.1, float(kz), 0.05, 2.25, 0.06, "#7A5238", ZA_MAT_PROP, "T_Wood.zatex", 30)


def _add_striped_awning(mb, x_wall, y_top, cz, width, depth, face_dir, c1, c2):
    sgn = 1.0 if face_dir == "+x" else -1.0
    stripes = 7
    sw = width / stripes
    for i in range(stripes):
        z0 = cz - width * 0.5 + i * sw
        z1 = z0 + sw
        col = c1 if (i % 2 == 0) else c2
        x_out = x_wall + sgn * depth
        y_bot = y_top - 0.62
        n = (sgn * 0.40, 0.92, 0.0)
        mb.quad((x_wall, y_top, z0), (x_out, y_bot, z0), (x_out, y_bot, z1), (x_wall, y_top, z1), ((0, 0), (0, 1), (1, 1), (1, 0)), col, ZA_MAT_PROP, "T_White.zatex", 55, n, doublesided=True)
        # Scalloped valance flap.
        mb.quad((x_out, y_bot - 0.22, z0), (x_out, y_bot - 0.22, z1), (x_out, y_bot, z1), (x_out, y_bot, z0), ((0, 0), (1, 0), (1, 1), (0, 1)), col, ZA_MAT_PROP, "T_White.zatex", 40, (sgn, 0, 0), doublesided=True)
    for bz in (cz - width * 0.42, cz + width * 0.42):
        mb.tube_seg((x_wall, y_top - 0.78, bz), (x_wall + sgn * depth * 0.85, y_top - 0.52, bz), 0.03, 4, "#3A4050", ZA_MAT_METAL, 20)


def _add_chochin(mb, cx, top_y, cz):
    mb.cylinder(cx, top_y, cz, 0.015, 0.015, 0.34, 6, "#3D2B2C", ZA_MAT_METAL, "T_White.zatex", 0)
    mb.cylinder(cx, top_y - 0.06, cz, 0.13, 0.13, 0.06, 12, "#3D2B2C", ZA_MAT_METAL, "T_White.zatex", 35)
    mb.cylinder(cx, top_y - 0.22, cz, 0.22, 0.14, 0.16, 12, "#FFD296", ZA_MAT_EMISSIVE, "T_White.zatex", 50, cap_top=False)
    mb.cylinder(cx, top_y - 0.44, cz, 0.22, 0.22, 0.22, 12, "#FFC97D", ZA_MAT_EMISSIVE, "T_White.zatex", 50, cap_top=False)
    mb.cylinder(cx, top_y - 0.60, cz, 0.14, 0.22, 0.16, 12, "#FFD296", ZA_MAT_EMISSIVE, "T_White.zatex", 50, cap_top=False)
    mb.cylinder(cx, top_y - 0.66, cz, 0.13, 0.13, 0.06, 12, "#3D2B2C", ZA_MAT_METAL, "T_White.zatex", 35)


def _add_shop_window(mb, x_plane, y0, y1, z0, z1, face_dir, stools=True):
    n = (1, 0, 0) if face_dir == "+x" else (-1, 0, 0)
    mx = (z0 + z1) * 0.5
    ox = 0.04 if face_dir == "+x" else -0.04
    for za, zb in ((z0, mx), (mx, z1)):
        if face_dir == "+x":
            mb.quad((x_plane, y0, zb), (x_plane, y0, za), (x_plane, y1, za), (x_plane, y1, zb), ((0, 1), (1, 1), (1, 0), (0, 0)), "#FFE9BF", ZA_MAT_EMISSIVE, "T_Window.zatex", 35, n)
        else:
            mb.quad((x_plane, y0, za), (x_plane, y0, zb), (x_plane, y1, zb), (x_plane, y1, za), ((0, 1), (1, 1), (1, 0), (0, 0)), "#FFE9BF", ZA_MAT_EMISSIVE, "T_Window.zatex", 35, n)
    # Cozy wooden interior counter & red/walnut stools behind glass.
    mb.box(x_plane + ox * 0.4, y0, (z0 + z1) * 0.5, 0.03, 0.48, z1 - z0 - 0.10, "#8A5B3E", ZA_MAT_PROP, "T_Wood.zatex", 0)
    if stools:
        for k in range(4):
            sz = z0 + (z1 - z0) * (0.16 + 0.22 * k)
            mb.box(x_plane + ox * 0.55, y0 + 0.48, sz, 0.03, 0.24, 0.22, "#A63D4B", ZA_MAT_PROP, "T_White.zatex", 0)
    # Hanging pendant lamp silhouettes inside warm bay.
    for pz in (z0 + (z1 - z0) * 0.28, z0 + (z1 - z0) * 0.72):
        mb.box(x_plane + ox * 0.5, y1 - 0.42, pz, 0.03, 0.18, 0.24, "#FFD796", ZA_MAT_EMISSIVE, "T_White.zatex", 0)
    for zm in (z0, mx, z1):
        mb.box(x_plane + ox, y0, zm, 0.07, y1 - y0 + 0.06, 0.08, "#5A3B2B", ZA_MAT_PROP, "T_Wood.zatex", 55)
    for ym in (y0, (y0 + y1) * 0.5, y1):
        mb.box(x_plane + ox, ym, (z0 + z1) * 0.5, 0.07, 0.08, z1 - z0 + 0.08, "#5A3B2B", ZA_MAT_PROP, "T_Wood.zatex", 55)


def _add_vending_machine(mb, x_center, z_center):
    vy = slope_y(z_center) + 0.14
    # Deep stepped concrete plinth grounded cleanly into sloped sidewalk.
    mb.box(x_center, vy - 0.90, z_center, 1.12, 0.98, 1.44, "#CFCBC4", ZA_MAT_WALL, "T_White.zatex", 80)
    # Main crisp sky-white body shell & side accent panels.
    mb.box(x_center, vy + 0.08, z_center, 0.86, 2.04, 1.24, "#EDF6FA", ZA_MAT_PROP, "T_White.zatex", 95)
    mb.box(x_center + 0.40, vy + 1.56, z_center, 0.12, 0.52, 1.16, "#4A8EE0", ZA_MAT_PROP, "T_White.zatex", 60)
    # Recessed showcase niche backing + 3D drink cans (3 rows x 5 cols).
    mb.box(x_center + 0.41, vy + 0.72, z_center, 0.06, 0.80, 1.08, "#28354C", ZA_MAT_WALL, "T_White.zatex", 0)
    can_cols = ("#E68A7B", "#6DB2F2", "#78B388", "#F2C46D", "#F5EFE6")
    for r in range(3):
        ry = vy + 0.78 + r * 0.25
        mb.box(x_center + 0.44, ry - 0.02, z_center, 0.10, 0.03, 1.04, "#CBD7E6", ZA_MAT_METAL, "T_White.zatex", 0)
        for c in range(5):
            cz_c = z_center - 0.42 + c * 0.21
            mb.cylinder(x_center + 0.44, ry + 0.01, cz_c, 0.045, 0.045, 0.14, 6, can_cols[(r * 2 + c) % 5], ZA_MAT_EMISSIVE, "T_White.zatex", 20)
    # Header logo + coin slot + recessed dark pickup chute.
    mb.sign_quad((x_center + 0.47, vy + 1.82, z_center), 1.04, 0.36, "+x", (0.505, 0.52, 0.745, 0.64), 30)
    mb.box(x_center + 0.44, vy + 0.16, z_center, 0.10, 0.34, 0.96, "#323D52", ZA_MAT_METAL, "T_White.zatex", 55)
    mb.box(x_center + 0.47, vy + 0.56, z_center + 0.32, 0.06, 0.10, 0.22, "#465169", ZA_MAT_METAL, "T_White.zatex", 30)
    # Matching Japanese PET/can recycling bin right beside machine.
    mb.box(x_center + 0.04, vy - 0.15, z_center - 0.96, 0.56, 1.02, 0.48, "#DDEEF8", ZA_MAT_PROP, "T_White.zatex", 80)
    mb.box(x_center + 0.04, vy + 0.70, z_center - 0.96, 0.58, 0.18, 0.50, "#4A8EE0", ZA_MAT_PROP, "T_White.zatex", 60)
    mb.cylinder(x_center + 0.34, vy + 0.56, z_center - 1.06, 0.06, 0.06, 0.04, 8, "#2A354C", ZA_MAT_METAL, "T_White.zatex", 0)
    mb.cylinder(x_center + 0.34, vy + 0.56, z_center - 0.86, 0.06, 0.06, 0.04, 8, "#2A354C", ZA_MAT_METAL, "T_White.zatex", 0)


def _add_postbox(mb, cx, cz):
    py = slope_y(cz) + 0.14
    mb.box(cx, py - 0.25, cz, 0.72, 0.32, 0.72, "#CFCBC4", ZA_MAT_WALL, "T_White.zatex", 60)
    mb.cylinder(cx, py + 0.07, cz, 0.18, 0.14, 0.44, 10, "#B83B3E", ZA_MAT_METAL, "T_White.zatex", 65)
    mb.box(cx, py + 0.51, cz, 0.52, 0.82, 0.52, "#CE4346", ZA_MAT_PROP, "T_White.zatex", 95)
    mb.box(cx, py + 1.33, cz, 0.60, 0.09, 0.60, "#A83235", ZA_MAT_PROP, "T_White.zatex", 85)
    mb.box(cx + 0.28, py + 1.12, cz, 0.08, 0.07, 0.32, "#352026", ZA_MAT_METAL, "T_White.zatex", 20)
    mb.sign_quad((cx + 0.275, py + 0.84, cz), 0.42, 0.52, "+x", (0.75, 0.5, 1.0, 1.0), 30)


def _build_street(meshes_dir):
    mb = MeshBuf()
    _add_house(mb, -10.8, 0.6, 7.6, 5.6, 6.2, "#F5EBDC", "#4F617D", "+x", is_shop=False, laundry=True)
    _add_house(mb, -11.0, -5.2, 7.6, 5.2, 5.8, "#F5DFD3", "#9E5B4C", "+x", is_shop=False, laundry=False)
    _add_house(mb, -10.4, -11.0, 6.8, 5.6, 5.6, "#F6EEE3", "#5B7D72", "+x", is_shop=True)
    cy = slope_y(-11.0) + 0.14
    mb.box(-6.94, cy - 0.3, -11.0, 0.28, 2.85, 4.6, "#613F2F", ZA_MAT_PROP, "T_Wood.zatex", 85)
    _add_shop_window(mb, -6.78, cy + 0.52, cy + 2.25, -12.6, -9.2, "+x", stools=True)
    _add_striped_awning(mb, -6.92, cy + 3.08, -11.0, 4.7, 1.55, "+x", "#E07D70", "#FAF4EA")
    mb.sign_quad((-6.70, cy + 3.92, -11.0), 2.8, 1.32, "+x", (0.0, 0.5, 0.5, 1.0), 50)
    # Cafe patio bistro table + 2 chairs + A-frame chalkboard + potted plant + bike.
    ty = slope_y(-10.8) + 0.14
    mb.cylinder(-5.35, ty, -10.8, 0.34, 0.34, 0.05, 12, "#464C5E", ZA_MAT_METAL, "T_White.zatex", 45)
    mb.cylinder(-5.35, ty + 0.68, -10.8, 0.44, 0.44, 0.05, 12, "#F6EFE4", ZA_MAT_PROP, "T_White.zatex", 65)
    mb.cylinder(-5.35, ty, -10.8, 0.04, 0.04, 0.68, 8, "#464C5E", ZA_MAT_METAL, "T_White.zatex", 35)
    for cz_ch in (-11.55, -10.05):
        chy = slope_y(cz_ch) + 0.14
        mb.box(-5.35, chy + 0.40, cz_ch, 0.38, 0.05, 0.38, "#9E6A44", ZA_MAT_PROP, "T_Wood.zatex", 45)
        mb.box(-5.35, chy, cz_ch, 0.32, 0.40, 0.32, "#464C5E", ZA_MAT_METAL, "T_White.zatex", 35)
    # Sidewalk wooden A-frame menu board.
    ay = slope_y(-8.55) + 0.14
    mb.quad((-5.35, ay, -8.3), (-5.35, ay, -8.8), (-5.50, ay + 0.88, -8.8), (-5.50, ay + 0.88, -8.3), ((0, 1), (1, 1), (1, 0), (0, 0)), "#33394A", ZA_MAT_PROP, "T_White.zatex", 55, (0.98, 0.18, 0), doublesided=True)
    mb.quad((-5.65, ay, -8.8), (-5.65, ay, -8.3), (-5.50, ay + 0.88, -8.3), (-5.50, ay + 0.88, -8.8), ((0, 1), (1, 1), (1, 0), (0, 0)), "#7C523A", ZA_MAT_PROP, "T_Wood.zatex", 45, (-0.98, 0.18, 0), doublesided=True)
    _add_potted_plant(mb, -6.15, slope_y(-8.25) + 0.14, -8.25, "#A8A6DB")
    _add_bicycle(mb, -4.55, slope_y(-9.7) + 0.14, -9.7, yaw=0.06, frame_hex="#D68372", on_slope=True)

    _add_house(mb, 10.8, 0.4, 7.6, 5.4, 6.0, "#E1ECE7", "#5B7D72", "-x", is_shop=False, laundry=True)
    _add_house(mb, 11.0, -5.0, 7.6, 5.2, 5.9, "#F5EBDC", "#4F617D", "-x", is_shop=False, laundry=False)
    _add_house(mb, 10.4, -10.8, 6.8, 5.6, 5.8, "#F2E7D8", "#9E5B4C", "-x", is_shop=True)
    ry = slope_y(-10.8) + 0.14
    mb.box(6.94, ry - 0.3, -10.8, 0.28, 2.85, 4.6, "#613F2F", ZA_MAT_PROP, "T_Wood.zatex", 85)
    _add_shop_window(mb, 6.78, ry + 0.52, ry + 2.25, -12.6, -9.2, "-x", stools=True)
    _add_striped_awning(mb, 6.92, ry + 3.08, -10.8, 4.7, 1.48, "-x", "#6E4736", "#543326")
    # 5-panel split cloth crimson noren curtain fluttering under eave.
    for ni in range(5):
        nz = -12.1 + ni * 0.65
        ny = slope_y(nz) + 0.14
        mb.quad((5.85, ny + 1.88, nz - 0.28), (5.85, ny + 1.88, nz + 0.28), (5.85, ny + 2.52, nz + 0.28), (5.85, ny + 2.52, nz - 0.28), ((0, 1), (1, 1), (1, 0), (0, 0)), "#A63E4D", ZA_MAT_PROP, "T_White.zatex", 35, (-1, 0, 0), doublesided=True)
    mb.tube_seg((5.85, ry + 2.54, -12.45), (5.85, ry + 2.54, -9.15), 0.025, 6, "#C9A66B", ZA_MAT_METAL, 0)
    mb.sign_quad((6.70, ry + 3.92, -10.8), 3.1, 1.38, "-x", (0.5, 0.0, 1.0, 0.5), 50)
    for lz in (-12.3, -10.8, -9.3):
        _add_chochin(mb, 5.55, slope_y(lz) + 0.14 + 2.40, lz)
    _add_potted_plant(mb, 6.15, slope_y(-8.9) + 0.14, -8.9, "#8AB37E")

    _add_vending_machine(mb, -5.55, -6.8)
    _add_postbox(mb, -4.45, -13.4)

    # Vertical circular orange Japanese convex safety mirror facing uphill (+Z).
    mbase = slope_y(-13.8) + 0.14
    mx, my, mz, mr = 3.85, mbase + 2.45, -13.8, 0.34
    mb.cylinder(mx, mbase - 0.2, mz, 0.055, 0.048, 2.55, 8, "#D4D2CC", ZA_MAT_METAL, "T_White.zatex", 45)
    mb.box(mx, my - 0.04, mz + 0.04, 0.10, 0.08, 0.16, "#555B6E", ZA_MAT_METAL, "T_White.zatex", 20)
    for i in range(16):
        a0 = (i / 16.0) * math.tau
        a1 = ((i + 1) / 16.0) * math.tau
        # Orange back housing & rim.
        mb.tri((mx, my, mz + 0.10), (mx + math.cos(a0) * mr, my + math.sin(a0) * mr, mz + 0.10), (mx + math.cos(a1) * mr, my + math.sin(a1) * mr, mz + 0.10), ((0.5, 0.5), (1, 0.5), (0.5, 1)), ("#E87E35", "#E87E35", "#E87E35"), ZA_MAT_PROP, "T_White.zatex", 35, (0, 0, -1))
        mb.tri((mx, my, mz + 0.11), (mx + math.cos(a1) * mr, my + math.sin(a1) * mr, mz + 0.11), (mx + math.cos(a0) * mr, my + math.sin(a0) * mr, mz + 0.11), ((0.5, 0.5), (1, 0.5), (0.5, 1)), ("#E87E35", "#E87E35", "#E87E35"), ZA_MAT_PROP, "T_White.zatex", 35, (0, 0, 1))
        # Reflective mirror glass disc on uphill side.
        mb.tri((mx, my, mz + 0.13), (mx + math.cos(a1) * (mr - 0.05), my + math.sin(a1) * (mr - 0.05), mz + 0.13), (mx + math.cos(a0) * (mr - 0.05), my + math.sin(a0) * (mr - 0.05), mz + 0.13), ((0.5, 0.5), (1, 0.5), (0.5, 1)), ("#DDEBF5", "#C8DAEA", "#EEF6FC"), ZA_MAT_GLASS, "T_White.zatex", 0, (0, 0, 1))

    pole_zs = [3.6, -7.8, -14.2]
    for side in (-1.0, 1.0):
        tops = []
        for pz in pole_zs:
            px = side * 6.08
            pbase = slope_y(pz) + 0.14
            mb.cylinder(px, pbase - 0.45, pz, 0.13, 0.095, 7.85, 8, "#6E5847", ZA_MAT_PROP, "T_Wood.zatex", 80)
            mb.box(px, pbase + 6.75, pz, 1.35, 0.14, 0.14, "#5A483B", ZA_MAT_PROP, "T_Wood.zatex", 70)
            tops.append((px, pbase + 6.82, pz))
        for i in range(len(tops) - 1):
            a, b = tops[i], tops[i + 1]
            for ox in (-0.48, 0.48):
                prev = (a[0] + ox, a[1], a[2])
                for s in range(1, 9):
                    t = s / 8.0
                    sag = -0.50 * 4.0 * t * (1.0 - t)
                    cur = (a[0] + (b[0] - a[0]) * t + ox, a[1] + (b[1] - a[1]) * t + sag, a[2] + (b[2] - a[2]) * t)
                    mb.tube_seg(prev, cur, 0.020, 4, "#353A4A", ZA_MAT_METAL, 0)
                    prev = cur

    for lx in (-30, -20, -10, 0, 10, 20, 30):
        mb.cylinder(lx, 0.50, -24.15, 0.085, 0.055, 3.74, 10, "#3B4760", ZA_MAT_METAL, "T_White.zatex", 65)
        mb.cylinder(lx, 4.18, -24.15, 0.12, 0.18, 0.12, 10, "#3B4760", ZA_MAT_METAL, "T_White.zatex", 45)
        mb.cylinder(lx, 4.30, -24.15, 0.21, 0.26, 0.16, 12, "#FFE1A8", ZA_MAT_EMISSIVE, "T_White.zatex", 0, cap_top=False)
        mb.cylinder(lx, 4.46, -24.15, 0.26, 0.21, 0.16, 12, "#FFE1A8", ZA_MAT_EMISSIVE, "T_White.zatex", 0, cap_top=False)
        mb.cylinder(lx, 4.62, -24.15, 0.30, 0.05, 0.20, 12, "#3B4760", ZA_MAT_METAL, "T_White.zatex", 45)

    mb.save(os.path.join(meshes_dir, "shiozaka_street.zamesh"), min_y=-1.6, max_y=12.0)


def _add_canopy_cluster(mb, cx, cy, cz, r, uv_rect, color_core, color_tip, seed):
    rng = np.random.default_rng(seed)
    u0, v0, u1, v1 = uv_rect
    cards = 14
    for i in range(cards):
        ang = (i / cards) * math.tau + rng.uniform(-0.18, 0.18)
        elev = rng.uniform(-0.35, 0.62)
        dist = r * rng.uniform(0.28, 0.68)
        ox = cx + math.cos(ang) * math.cos(elev) * dist
        oy = cy + math.sin(elev) * dist * 0.72
        oz = cz + math.sin(ang) * math.cos(elev) * dist
        sz = r * rng.uniform(0.58, 0.88)
        yaw = ang + rng.uniform(-0.5, 0.5)
        tx, tz = math.cos(yaw) * sz, math.sin(yaw) * sz
        ux, uy, uz = -tz * 0.22, sz * 0.92, tx * 0.22
        tcol = color_tip if elev > 0.18 else color_core
        p0 = (ox - tx, oy - uy * 0.5, oz - tz)
        p1 = (ox + tx, oy - uy * 0.5, oz + tz)
        p2 = (ox + tx + ux * 0.2, oy + uy * 0.6, oz + tz + uz * 0.2)
        p3 = (ox - tx + ux * 0.2, oy + uy * 0.6, oz - tz + uz * 0.2)
        mb.quad(p0, p1, p2, p3, ((u0, v1), (u1, v1), (u1, v0), (u0, v0)), tcol, ZA_MAT_FOLIAGE, "T_Foliage.zatex", 0, _norm3((ox - cx, oy - cy + 0.5, oz - cz)), sub_flags=1, doublesided=True)


def _build_tree(path, is_sakura=True, seed=1):
    mb = MeshBuf()
    bark = "#8A4D43" if is_sakura else "#7D4C40"
    mb.cylinder(0.0, -0.15, 0.0, 0.42, 0.26, 0.65, 10, bark, ZA_MAT_PROP, "T_White.zatex", 90)
    mb.cylinder(0.0, 0.45, 0.0, 0.26, 0.16, 2.35, 10, bark, ZA_MAT_PROP, "T_White.zatex", 80)
    mb.tube_seg((0.0, 2.2, 0.0), (0.85, 3.65, 0.55), 0.13, 6, bark, ZA_MAT_PROP, 75)
    mb.tube_seg((0.0, 2.3, 0.0), (-0.75, 3.80, -0.45), 0.13, 6, bark, ZA_MAT_PROP, 75)
    if is_sakura:
        uv_rect = (0.52, 0.02, 0.98, 0.48)
        core_c, tip_c = "#E3A7BD", "#FFF0F4"
    else:
        uv_rect = (0.02, 0.02, 0.48, 0.48)
        core_c, tip_c = "#4E825A", "#9DC46C"
    _add_canopy_cluster(mb, 0.0, 4.35, 0.0, 2.55, uv_rect, core_c, tip_c, seed)
    _add_canopy_cluster(mb, 1.15, 3.85, 0.65, 1.85, uv_rect, core_c, tip_c, seed + 17)
    _add_canopy_cluster(mb, -1.05, 4.00, -0.55, 1.95, uv_rect, core_c, tip_c, seed + 31)
    mb.save(path, min_y=0.0, max_y=6.8)


def _build_hydrangea(path, seed=7):
    mb = MeshBuf()
    # Grounded directly into planter soil (y spans -0.15..1.10, zero floating gap!).
    _add_canopy_cluster(mb, -0.82, 0.24, 0.0, 0.68, (0.02, 0.52, 0.48, 0.98), "#9E9ED4", "#E2A6BF", seed)
    _add_canopy_cluster(mb, 0.82, 0.26, 0.05, 0.70, (0.02, 0.52, 0.48, 0.98), "#9E9ED4", "#E2A6BF", seed + 9)
    _add_canopy_cluster(mb, 0.0, 0.34, -0.06, 0.78, (0.52, 0.52, 0.98, 0.98), "#4D825D", "#90BA7C", seed + 19)
    mb.save(path, min_y=-0.1, max_y=1.15)


def _build_water(meshes_dir):
    mb = MeshBuf()
    nx, nz = 24, 24
    x0, x1 = -260.0, 260.0
    z0, z1 = -360.0, -23.6
    for iz in range(nz):
        ta = iz / nz
        tb = (iz + 1) / nz
        za = z0 + (z1 - z0) * ta
        zb = z0 + (z1 - z0) * tb
        for ix in range(nx):
            sa = ix / nx
            sb = (ix + 1) / nx
            xa = x0 + (x1 - x0) * sa
            xb = x0 + (x1 - x0) * sb
            mb.quad((xa, WATER_Y, zb), (xb, WATER_Y, zb), (xb, WATER_Y, za), (xa, WATER_Y, za), ((sa * 8, tb * 8), (sb * 8, tb * 8), (sb * 8, ta * 8), (sa * 8, ta * 8)), "#FFFFFF", ZA_MAT_WATER, "T_White.zatex", 0, (0, 1, 0))
    mb.save(os.path.join(meshes_dir, "coastal_water.zamesh"), min_y=WATER_Y - 0.5, max_y=WATER_Y + 0.5)


def _build_horizon(meshes_dir):
    mb = MeshBuf()
    fx, fz = -22.0, -245.0
    rings = [
        (0.0, 128.0, "#6E85B3"),
        (16.0, 74.0, "#758CB8"),
        (30.0, 41.0, "#859AC2"),
        (38.0, 28.0, "#C9D8F0"),
        (46.0, 16.5, "#EEF4FF"),
        (54.0, 7.2, "#FFFFFF"),
        (53.0, 2.8, "#F2F7FF"),
    ]
    segs = 36

    def ring_scallop(ri, ang):
        return math.sin(ang * 7.0) * 1.8 if ri == 3 else 0.0

    for r_i in range(len(rings) - 1):
        y0, rad0, c0 = rings[r_i]
        y1, rad1, c1 = rings[r_i + 1]
        for s in range(segs):
            a0 = (s / segs) * math.tau
            a1 = ((s + 1) / segs) * math.tau
            p0 = (fx + math.cos(a0) * rad0, y0 - 2.0 + ring_scallop(r_i, a0), fz + math.sin(a0) * rad0)
            p1 = (fx + math.cos(a1) * rad0, y0 - 2.0 + ring_scallop(r_i, a1), fz + math.sin(a1) * rad0)
            p2 = (fx + math.cos(a1) * rad1, y1 - 2.0 + ring_scallop(r_i + 1, a1), fz + math.sin(a1) * rad1)
            p3 = (fx + math.cos(a0) * rad1, y1 - 2.0 + ring_scallop(r_i + 1, a0), fz + math.sin(a0) * rad1)
            n = _norm3((math.cos((a0 + a1) * 0.5), 0.72, math.sin((a0 + a1) * 0.5)))
            col_top = "#FFFFFF" if r_i >= 4 else c1
            mat_t = ZA_MAT_SIGN if r_i >= 4 else ZA_MAT_DEFAULT
            mb.tri(p0, p1, p2, ((0, 0), (1, 0), (1, 1)), (c0, c0, col_top), mat_t, "T_White.zatex", 0, n)
            mb.tri(p0, p2, p3, ((0, 0), (1, 1), (0, 1)), (c0, col_top, col_top), mat_t, "T_White.zatex", 0, n)

    for (hx, hz, hr, hh, col) in (
        (-138.0, -172.0, 66.0, 22.0, "#7690B2"),
        (132.0, -184.0, 76.0, 26.0, "#6E88AA"),
        (-86.0, -155.0, 42.0, 13.0, "#849EBC"),
    ):
        hsegs = 24
        hrings = [(0.0, 1.0), (0.38, 0.78), (0.72, 0.48), (0.94, 0.19), (1.0, 0.01)]
        for ri in range(len(hrings) - 1):
            yf0, rf0 = hrings[ri]
            yf1, rf1 = hrings[ri + 1]
            for s in range(hsegs):
                a0 = (s / hsegs) * math.tau
                a1 = ((s + 1) / hsegs) * math.tau
                p0 = (hx + math.cos(a0) * hr * rf0, WATER_Y - 1.0 + hh * yf0, hz + math.sin(a0) * hr * rf0)
                p1 = (hx + math.cos(a1) * hr * rf0, WATER_Y - 1.0 + hh * yf0, hz + math.sin(a1) * hr * rf0)
                p2 = (hx + math.cos(a1) * hr * rf1, WATER_Y - 1.0 + hh * yf1, hz + math.sin(a1) * hr * rf1)
                p3 = (hx + math.cos(a0) * hr * rf1, WATER_Y - 1.0 + hh * yf1, hz + math.sin(a0) * hr * rf1)
                n = _norm3((math.cos((a0 + a1) * 0.5) * 0.4, 0.9, math.sin((a0 + a1) * 0.5) * 0.4))
                mb.tri(p0, p1, p2, ((0, 0), (1, 0), (1, 1)), (col, col, col), ZA_MAT_DEFAULT, "T_White.zatex", 0, n)
                mb.tri(p0, p2, p3, ((0, 0), (1, 1), (0, 1)), (col, col, col), ZA_MAT_DEFAULT, "T_White.zatex", 0, n)

    # Ferris wheel + gondolas + gantry cranes + 2 distant white sailboats.
    wx, wz, wr = 74.0, -148.0, 15.5
    wy_c = 18.0
    mb.tube_seg((wx - 8.5, WATER_Y, wz), (wx, wy_c, wz), 0.58, 6, "#5C6D91", ZA_MAT_METAL, 0)
    mb.tube_seg((wx + 8.5, WATER_Y, wz), (wx, wy_c, wz), 0.58, 6, "#5C6D91", ZA_MAT_METAL, 0)
    wsegs = 24
    for i in range(wsegs):
        a0 = (i / wsegs) * math.tau
        a1 = ((i + 1) / wsegs) * math.tau
        q0 = (wx + math.cos(a0) * wr, wy_c + math.sin(a0) * wr, wz)
        q1 = (wx + math.cos(a1) * wr, wy_c + math.sin(a1) * wr, wz)
        mb.tube_seg(q0, q1, 0.64, 6, "#6D7FA6", ZA_MAT_METAL, 0)
        if i % 2 == 0:
            mb.tube_seg((wx, wy_c, wz), q0, 0.22, 4, "#67799E", ZA_MAT_METAL, 0)
            mb.box(q0[0], q0[1] - 0.72, q0[2], 1.45, 1.45, 1.45, "#FFD9A6", ZA_MAT_EMISSIVE, "T_White.zatex", 0)

    for cx_c in (98.0, 114.0):
        mb.box(cx_c, WATER_Y, -152.0, 2.2, 22.0, 2.2, "#627396", ZA_MAT_METAL, "T_White.zatex", 0)
        mb.box(cx_c - 6.0, 18.0, -152.0, 18.0, 1.4, 1.8, "#627396", ZA_MAT_METAL, "T_White.zatex", 0)

    for (bx, bz) in ((-38.0, -76.0), (26.0, -96.0)):
        mb.box(bx, WATER_Y + 0.05, bz, 5.4, 0.9, 1.6, "#FAF5EE", ZA_MAT_PROP, "T_White.zatex", 0)
        mb.cylinder(bx, WATER_Y + 0.9, bz, 0.08, 0.06, 6.2, 6, "#5C6D91", ZA_MAT_METAL, "T_White.zatex", 0)
        mb.tri((bx + 0.1, WATER_Y + 1.4, bz), (bx + 3.0, WATER_Y + 1.4, bz), (bx + 0.1, WATER_Y + 6.9, bz), ((0, 1), (1, 1), (0, 0)), ("#FFFFFF", "#FFF5EB", "#FFFFFF"), ZA_MAT_SIGN, "T_White.zatex", 0, (0, 0, 1))

    mb.save(os.path.join(meshes_dir, "horizon_vista.zamesh"), min_y=-3.0, max_y=58.0)


def build_nagisa_town(root_dir):
    meshes_dir = os.path.join(root_dir, "assets", "meshes")
    scenes_dir = os.path.join(root_dir, "assets", "scenes")
    os.makedirs(meshes_dir, exist_ok=True)
    os.makedirs(scenes_dir, exist_ok=True)

    _build_ground(meshes_dir)
    _build_academy(meshes_dir)
    _build_street(meshes_dir)
    _build_tree(os.path.join(meshes_dir, "tree_sakura.zamesh"), is_sakura=True, seed=11)
    _build_tree(os.path.join(meshes_dir, "tree_zelkova.zamesh"), is_sakura=False, seed=29)
    _build_hydrangea(os.path.join(meshes_dir, "hydrangea_bed.zamesh"), seed=43)
    _build_water(meshes_dir)
    _build_horizon(meshes_dir)

    mesh_refs = [
        "assets/meshes/town_ground.zamesh",
        "assets/meshes/nagisa_academy.zamesh",
        "assets/meshes/shiozaka_street.zamesh",
        "assets/meshes/tree_sakura.zamesh",
        "assets/meshes/tree_zelkova.zamesh",
        "assets/meshes/hydrangea_bed.zamesh",
        "assets/meshes/coastal_water.zamesh",
        "assets/meshes/horizon_vista.zamesh",
    ]
    tex_refs = [
        "assets/textures/T_White.zatex",
        "assets/textures/T_Wall.zatex",
        "assets/textures/T_Roof.zatex",
        "assets/textures/T_Road.zatex",
        "assets/textures/T_Wood.zatex",
        "assets/textures/T_Brick.zatex",
        "assets/textures/T_Window.zatex",
        "assets/textures/T_Foliage.zatex",
        "assets/textures/T_Signs.zatex",
        "assets/textures/T_Eyes.zatex",
        "assets/textures/T_Sidewalk.zatex",
        "assets/textures/T_Asphalt_Lane.zatex",
        "assets/textures/T_Char_renji.zatex",
        "assets/textures/T_Char_haru.zatex",
        "assets/textures/T_Char_nao.zatex",
        "assets/textures/T_Char_hana.zatex",
        "assets/textures/T_Eye_renji.zatex",
        "assets/textures/T_Eye_haru.zatex",
        "assets/textures/T_Eye_nao.zatex",
        "assets/textures/T_Eye_hana.zatex",
    ]
    rig_refs = [
        "assets/rigs/renji.zarig",
        "assets/rigs/haru.zarig",
        "assets/rigs/nao.zarig",
        "assets/rigs/hana.zarig",
    ]
    anim_refs = []
    for cid in ("renji", "haru", "nao", "hana"):
        for clip in ("idle", "walk", "run", "wave", "talk"):
            anim_refs.append(f"assets/anims/{cid}_{clip}.zaanim")

    instances = [
        {"model": eng_mat4_trs((0, 0, 0)), "mesh_idx": 0, "flags": ZA_INST_CAST_SHADOW},
        {"model": eng_mat4_trs((0, 0, 0)), "mesh_idx": 1, "flags": ZA_INST_CAST_SHADOW},
        {"model": eng_mat4_trs((0, 0, 0)), "mesh_idx": 2, "flags": ZA_INST_CAST_SHADOW},
        {"model": eng_mat4_trs((0, 0, 0)), "mesh_idx": 6, "flags": ZA_INST_WATER | ZA_INST_NO_OUTLINE},
        {"model": eng_mat4_trs((0, 0, 0)), "mesh_idx": 7, "flags": ZA_INST_NO_OUTLINE},
    ]

    sakura_spots = [
        (-11.2, TERRACE_Y, 10.6, 0.2, 1.05),
        (11.2, TERRACE_Y, 10.6, 1.4, 1.08),
        (-13.4, TERRACE_Y, 17.5, 2.2, 0.96),
        (13.4, TERRACE_Y, 17.5, 0.8, 1.00),
        (-18.5, 0.0, -17.8, 0.5, 1.12),
        (18.5, 0.0, -17.8, 2.1, 1.10),
    ]
    for (x, y, z, yaw, sc) in sakura_spots:
        instances.append({"model": eng_mat4_trs((x, y, z), yaw, (sc, sc, sc)), "mesh_idx": 3, "flags": ZA_INST_CAST_SHADOW | ZA_INST_SWAY | ZA_INST_NO_OUTLINE})

    zelkova_spots = [
        (-20.8, TERRACE_Y, 12.2, 0.4, 1.15),
        (20.8, TERRACE_Y, 12.2, 1.8, 1.18),
        (-29.0, 0.0, -18.5, 1.1, 1.22),
        (29.0, 0.0, -18.5, 2.6, 1.20),
        (-16.2, slope_y(-2.2), -2.2, 0.9, 1.06),
        (16.2, slope_y(-2.2), -2.2, 2.0, 1.04),
    ]
    for (x, y, z, yaw, sc) in zelkova_spots:
        instances.append({"model": eng_mat4_trs((x, y, z), yaw, (sc, sc, sc)), "mesh_idx": 4, "flags": ZA_INST_CAST_SHADOW | ZA_INST_SWAY | ZA_INST_NO_OUTLINE})

    hydra_spots = [
        (-6.9, TERRACE_Y + 0.50, 6.4, 0.0, 1.0),
        (6.9, TERRACE_Y + 0.50, 6.4, 3.14, 1.0),
        (-10.2, 0.0, -21.8, 0.4, 1.1),
        (10.2, 0.0, -21.8, 2.5, 1.1),
    ]
    for (x, y, z, yaw, sc) in hydra_spots:
        instances.append({"model": eng_mat4_trs((x, y, z), yaw, (sc, sc, sc)), "mesh_idx": 5, "flags": ZA_INST_SWAY | ZA_INST_NO_OUTLINE})

    def anim_base(char_i):
        return char_i * 5

    chars = [
        {
            "name": "Renji",
            "rig_idx": 0,
            "idle_anim_idx": anim_base(0) + 0,
            "walk_anim_idx": anim_base(0) + 1,
            "run_anim_idx": anim_base(0) + 2,
            "wave_anim_idx": anim_base(0) + 3,
            "talk_anim_idx": anim_base(0) + 4,
            "pos": (1.0, TERRACE_Y, 10.6),
            "yaw": 0.0,
            "role_flags": ZA_CHAR_PLAYER,
            "archetype": 0,
            "dialogue": "",
        },
        {
            "name": "Nao",
            "rig_idx": 2,
            "idle_anim_idx": anim_base(2) + 0,
            "walk_anim_idx": anim_base(2) + 1,
            "run_anim_idx": anim_base(2) + 2,
            "wave_anim_idx": anim_base(2) + 3,
            "talk_anim_idx": anim_base(2) + 4,
            "pos": (3.8, TERRACE_Y, 9.2),
            "yaw": 2.45,
            "role_flags": ZA_CHAR_NPC,
            "archetype": 1,
            "dialogue": "Salut Renji ! Tu descends vers la mer ?|Les cerisiers du portail sont splendides cet apres-midi.",
        },
        {
            "name": "Haru",
            "rig_idx": 1,
            "idle_anim_idx": anim_base(1) + 0,
            "walk_anim_idx": anim_base(1) + 1,
            "run_anim_idx": anim_base(1) + 2,
            "wave_anim_idx": anim_base(1) + 3,
            "talk_anim_idx": anim_base(1) + 4,
            "pos": (-2.4, slope_y(-6.8), -6.8),
            "yaw": -1.75,
            "role_flags": ZA_CHAR_NPC,
            "archetype": 2,
            "dialogue": "Un cidre Nagisa bien frais avant d'aller voir les vagues ?|Appuie sur 2 pour admirer l'heure doree sur la baie !",
        },
        {
            "name": "Hana",
            "rig_idx": 3,
            "idle_anim_idx": anim_base(3) + 0,
            "walk_anim_idx": anim_base(3) + 1,
            "run_anim_idx": anim_base(3) + 2,
            "wave_anim_idx": anim_base(3) + 3,
            "talk_anim_idx": anim_base(3) + 4,
            "pos": (-2.8, 0.0, -14.8),
            "yaw": 2.65,
            "role_flags": ZA_CHAR_NPC,
            "archetype": 3,
            "dialogue": "Bienvenue devant le cafe Yunagi !|Le soir, les lanternes de Umikaze Ramen illuminent toute la rue.",
        },
    ]

    colliders = [
        {"min": (-18.5, TERRACE_Y, 22.0), "max": (18.5, TERRACE_Y + 12.0, 32.0)},
        {"min": (-24.5, TERRACE_Y, 4.1), "max": (-2.9, TERRACE_Y + 2.5, 5.1)},
        {"min": (2.9, TERRACE_Y, 4.1), "max": (24.5, TERRACE_Y + 2.5, 5.1)},
        {"min": (-24.5, TERRACE_Y, 4.0), "max": (-23.6, TERRACE_Y + 3.0, 33.0)},
        {"min": (23.6, TERRACE_Y, 4.0), "max": (24.5, TERRACE_Y + 3.0, 33.0)},
        {"min": (-15.0, -1.0, -14.2), "max": (-6.6, 8.0, 4.0)},
        {"min": (6.6, -1.0, -14.2), "max": (15.0, 8.0, 4.0)},
        {"min": (-6.1, -0.5, -8.2), "max": (-4.9, 3.0, -6.1)},
        {"min": (-44.0, -1.0, -25.2), "max": (44.0, 2.0, -23.7)},
        {"min": (-44.0, -1.0, -24.5), "max": (-38.0, 3.0, -13.5)},
        {"min": (38.0, -1.0, -24.5), "max": (44.0, 3.0, -13.5)},
        {"min": (-9.3, TERRACE_Y, 10.2), "max": (-7.1, TERRACE_Y + 1.2, 11.0)},
        {"min": (7.1, TERRACE_Y, 10.2), "max": (9.3, TERRACE_Y + 1.2, 11.0)},
        {"min": (-18.8, TERRACE_Y, 13.0), "max": (-14.2, TERRACE_Y + 2.5, 15.4)},
    ]

    ramps = [
        {"min_x": -24.0, "min_z": 4.0, "max_x": 24.0, "max_z": 33.0, "y00": TERRACE_Y, "y10": TERRACE_Y, "y01": TERRACE_Y, "y11": TERRACE_Y},
        {"min_x": -6.6, "min_z": SLOPE_Z_MIN, "max_x": 6.6, "max_z": SLOPE_Z_MAX, "y00": 0.0, "y10": 0.0, "y01": TERRACE_Y, "y11": TERRACE_Y},
        {"min_x": -40.0, "min_z": -24.2, "max_x": 40.0, "max_z": SLOPE_Z_MIN, "y00": 0.0, "y10": 0.0, "y01": 0.0, "y11": 0.0},
    ]

    cameras = [
        {"name": "title", "eye": (-4.4, 4.7, 15.8), "aim": (2.3, 3.2, 4.5), "fov_deg": 40.0, "mood": 0},
        {"name": "courtyard", "eye": (0.0, 5.4, 17.5), "aim": (0.0, 2.8, -8.0), "fov_deg": 44.0, "mood": 0},
        {"name": "shiozaka_shops", "eye": (-0.6, 2.6, -2.5), "aim": (1.0, 1.4, -15.5), "fov_deg": 45.0, "mood": 2},
        {"name": "promenade_fuji", "eye": (11.5, 2.8, -16.8), "aim": (-12.0, 9.0, -210.0), "fov_deg": 42.0, "mood": 1},
    ]

    sun_dirs = [
        (0.46, 0.72, 0.52),
        (-0.58, 0.24, -0.78),
        (-0.42, 0.14, -0.90),
    ]

    out_scene = os.path.join(scenes_dir, "nagisa_town.zascene")
    write_zascene(
        out_scene, mesh_refs, tex_refs, rig_refs, anim_refs,
        instances, chars, colliders, ramps, cameras, sun_dirs,
        spawn_pos=(1.0, TERRACE_Y, 10.6), spawn_yaw=0.0,
        water_level=WATER_Y, mood_default=0, player_char_index=0,
    )
    print(f"anime_city_builder exported nagisa_town.zascene ({len(instances)} insts, {len(chars)} chars, {len(colliders)} cols, {len(ramps)} ramps)")


if __name__ == "__main__":
    engine_root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    build_nagisa_town(engine_root)
