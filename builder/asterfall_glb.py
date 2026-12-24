"""Convert the native Asterfall environment into a self-contained glTF 2.0 binary.

The single source of geometry is the shipped scene. The exchange model carries
the same instances, UVs, colors and camera lenses, plus a looping transit take.
Gameplay, characters, collision and the renderer's dynamic shading stay native.
"""
import argparse
from io import BytesIO
import json
import math
from pathlib import Path
import struct

import numpy as np
from PIL import Image

import za_export as za
from asterfall_rooms import DISTRICTS

ROOT = Path(__file__).resolve().parents[1]
VERTEX = np.dtype([("p", "<f4", 3), ("n", "<f4", 3), ("smooth", "<i2", 4),
                   ("uv", "<f4", 2), ("rgba", "u1", 4), ("meta", "u1", 4)])
TYPE_NAMES = ("Default", "Plaster", "Roof", "Paving", "Masonry", "Window", "Lantern",
              "Canopy", "Canal", "Sign", "Metal", "Street", "Terrain", "Facade",
              "Arc", "Neon", "Curtain Wall")


def string(b):
    return b.split(b"\0", 1)[0].decode("utf-8")


def record(f, fmt):
    return struct.unpack(fmt, f.read(struct.calcsize(fmt)))


def header(f, fmt, magic):
    values = record(f, fmt)
    if values[:2] != (magic, za.ZA_ASSET_VERSION):
        raise ValueError(f"Unknown asset version in {f.name}")
    return values


def group(name):
    for category, prefixes in (
        ("Interiors", ("room_", "doors", "fixture_")),
        ("Transit", ("courier", "express", "skiff")),
        ("Gardens", ("gardens", "cherry", "elm")),
        ("Highlands", ("alps", "old_hills")),
        ("Canal", ("bridge", "starwater", "embankments")),
        ("Old Town", ("market", "festival", "loggia", "flower")),
        ("Crown Terrace", ("palace", "astral_steps", "triumphal_arch", "orrery")),
        ("Skyline", ("business", "observatory", "southbank")),
    ):
        if name.startswith(prefixes):
            return category
    return "Glass Quay"


def unit(v):
    return v / max(np.linalg.norm(v), 1e-8)


def camera_matrix(eye, aim):
    front = unit(np.subtract(aim, eye))
    right = unit(np.cross(front, [0, 1, 0]))
    up = np.cross(right, front)
    matrix = np.identity(4)
    matrix[:3] = np.column_stack((right, up, -front, eye))
    return matrix.ravel(order="F").tolist()


def linear(colors):
    c = np.asarray(colors, dtype=np.float32) / 255
    return np.where(c < .04045, c/12.92, ((c+.055)/1.055)**2.4)


class Exchange:
    def __init__(self, root):
        self.root = root
        self.doc = dict(asset=dict(version="2.0", generator="ZeroAnimeEngine / Asterfall"),
                        scene=0, scenes=[dict(name="Asterfall", nodes=[])], nodes=[], meshes=[],
                        materials=[], textures=[], images=[], cameras=[], accessors=[], bufferViews=[],
                        samplers=[dict(magFilter=9729, minFilter=9987, wrapS=10497, wrapT=10497)])
        self.blob = bytearray()
        self.materials, self.textures = {}, {}
        self.motion = dict(name="Starwater Express", samplers=[], channels=[])
        self.counts = []

    def append(self, key, value):
        self.doc[key].append(value)
        return len(self.doc[key])-1

    def node(self, item):
        index = self.append("nodes", item)
        self.doc["scenes"][0]["nodes"].append(index)
        return index

    def view(self, data, target=None):
        self.blob.extend(bytes(-len(self.blob)%4))
        v = dict(buffer=0, byteOffset=len(self.blob), byteLength=len(data))
        if target is not None:
            v["target"] = target
        self.blob.extend(data)
        return self.append("bufferViews", v)

    def accessor(self, data, kind, component=5126, target=None, bounds=False, normalized=False):
        a = dict(bufferView=self.view(data.tobytes(), target), componentType=component,
                 count=len(data), type=kind)
        if bounds:
            a.update(min=np.atleast_1d(data.min(0)).tolist(), max=np.atleast_1d(data.max(0)).tolist())
        if normalized:
            a["normalized"] = True
        return self.append("accessors", a)

    def texture(self, filename):
        if filename not in self.textures:
            with open(self.root / "assets/textures" / filename, "rb") as f:
                _, _, w, h, flags, _, size, _ = header(f, za._FMT_TEX_HDR, za.ZA_MAGIC_TEX)
                pixels = np.frombuffer(f.read(size), np.uint8).reshape((h, w, 4))
            # The alpha of facade textures is an illumination mask in-engine.
            # Only actual cutout foliage carries coverage in the exchange file.
            use_alpha = bool(flags & za.ZA_TEX_CUTOUT)
            img = Image.fromarray(pixels if use_alpha else pixels[:, :, :3])
            encoded = BytesIO()
            img.save(encoded, format="PNG", compress_level=5)
            name = Path(filename).stem
            src = self.append("images", dict(bufferView=self.view(encoded.getvalue()),
                                              mimeType="image/png", name=name))
            self.textures[filename] = self.append("textures", dict(name=name, sampler=0, source=src))
        return {"index": self.textures[filename]}

    def material(self, mat, tex, rgb=None):
        key = (mat, tex, rgb)
        if key in self.materials:
            return self.materials[key]
        tinted = tex != "T_White.zatex"
        pbr = dict(metallicFactor=.27 if mat==za.ZA_MAT_METAL else 0,
                   roughnessFactor=.21 if mat in (za.ZA_MAT_WATER, za.ZA_MAT_GLASS) else .79)
        name = TYPE_NAMES[mat] + (" / "+Path(tex).stem[3:] if tinted else "")
        if tinted:
            pbr["baseColorTexture"] = self.texture(tex)
        data = dict(name=name, pbrMetallicRoughness=pbr)
        if mat == za.ZA_MAT_FOLIAGE and tinted:
            data.update(alphaMode="MASK", alphaCutoff=.36)
        if mat in (za.ZA_MAT_NEON, za.ZA_MAT_ARC, za.ZA_MAT_EMISSIVE):
            if rgb is not None:
                data["emissiveFactor"] = linear(rgb).tolist()
                data["name"] += " " + bytes(rgb).hex().upper()
            if tinted:
                data["emissiveTexture"] = self.texture(tex)
                data["emissiveFactor"] = [.8, .8, .8]
            if mat == za.ZA_MAT_ARC:
                data["extensions"] = {"KHR_materials_emissive_strength": {"emissiveStrength": 2.75}}
                self.doc["extensionsUsed"] = ["KHR_materials_emissive_strength"]
        result = self.append("materials", data)
        self.materials[key] = result
        return result

    def primitive(self, v, tri, mat, tex, color):
        used, order = np.unique(tri.ravel(), return_inverse=True)
        vv = v[used]
        rgba = np.full((len(vv), 4), 65535, dtype="<u2")
        rgba[:, :3] = np.rint(linear(vv["rgba"][:, :3]) * 65535)
        n = vv["n"].copy()
        lengths = np.linalg.norm(n, axis=1)
        if not (np.isfinite(vv["p"]).all() and (lengths>.98).all() and (lengths<1.02).all()):
            raise ValueError("Invalid vertex data")
        attrib = dict(POSITION=self.accessor(vv["p"], "VEC3", target=34962, bounds=True),
                      NORMAL=self.accessor(n, "VEC3", target=34962),
                      COLOR_0=self.accessor(rgba, "VEC4", 5123, 34962, normalized=True))
        if tex != "T_White.zatex":
            attrib["TEXCOORD_0"] = self.accessor(vv["uv"], "VEC2", target=34962)
        small = len(used) < 65535
        ids = self.accessor(order.astype("<u2" if small else "<u4"), "SCALAR",
                            5123 if small else 5125, 34963)
        return dict(attributes=attrib, indices=ids, material=self.material(mat, tex, color))

    def mesh(self, path):
        with open(self.root / path, "rb") as f:
            h = header(f, za._FMT_MESH_HDR, za.ZA_MAGIC_MESH)
            num, count, groups = h[2:5]
            v = np.fromfile(f, VERTEX, num)
            ix = np.fromfile(f, "<u4", count)
            prims = []
            for _ in range(groups):
                sub = record(f, za._FMT_SUBMESH)
                offset, n, mat, tex = sub[0], sub[1], sub[2], string(sub[-1])
                tri = ix[offset:offset+n].reshape(-1, 3)
                # glTF uses one emission factor per material. Separate luminous
                # faces by color to retain distinct cyan, violet and gold lights.
                if mat in (za.ZA_MAT_ARC, za.ZA_MAT_EMISSIVE, za.ZA_MAT_NEON) and tex=="T_White.zatex":
                    colors = v["rgba"][tri[:, 0], :3]
                    for rgb in np.unique(colors, axis=0):
                        pick = np.all(colors==rgb, axis=1)
                        prims.append(self.primitive(v, tri[pick], mat, tex, tuple(map(int, rgb))))
                else:
                    prims.append(self.primitive(v, tri, mat, tex, None))
        name = Path(path).stem.removeprefix("af_")
        self.counts.append(count//3)
        return self.append("meshes", dict(name=name, primitives=prims, extras=dict(level=string(h[-1]))))

    def animate(self, index, pos, train):
        end = 260/11
        if train:
            times = [0, end*.5-.001, end*.5, end]
            offsets = [(0, 0, 0), (130, 0, 0), (-130, 0, 0), (0, 0, 0)]
        else:
            times = np.linspace(0, end, 145)
            offsets = [(8*math.sin(math.tau*t/end), .62*math.sin(2*math.tau*t/end), 0) for t in times]
        sampler = dict(input=self.accessor(np.asarray(times, "<f4"), "SCALAR", bounds=True),
                       output=self.accessor(np.asarray(np.add(pos, offsets), "<f4"), "VEC3"),
                       interpolation="LINEAR")
        self.motion["channels"].append(dict(sampler=len(self.motion["samplers"]),
                                            target=dict(node=index, path="translation")))
        self.motion["samplers"].append(sampler)

    def convert(self):
        with open(self.root / "assets/scenes/asterfall.zascene", "rb") as f:
            h = header(f, za._FMT_SCENE_HDR, za.ZA_MAGIC_SCENE)
            if not h[11] & za.ZA_SCENE_ASTERFALL:
                raise ValueError("Expected Asterfall")
            paths = [string(record(f, za._FMT_REF)[0]) for _ in range(sum(h[2:6]))]
            for path in paths[:h[2]]:
                self.mesh(path)
            triangles = 0
            copies = {}
            for _ in range(h[6]):
                inst = record(f, za._FMT_INST)
                m, mesh, flags = inst[:16], inst[16], inst[-1]
                name = self.doc["meshes"][mesh]["name"]
                copies[name] = copies.get(name, 0)+1
                title = name.replace("_", " ").title()
                if copies[name]>1:
                    title += f" {copies[name]:02d}"
                # This exporter accepts the yaw-only transforms used by City.place.
                angle = math.atan2(-m[2], m[0])
                scale = [math.hypot(*m[4*i:4*i+3]) for i in range(3)]
                pos = m[12:15]
                node = dict(name=title, mesh=mesh, translation=pos, scale=scale,
                            rotation=[0, math.sin(angle/2), 0, math.cos(angle/2)],
                            extras=dict(district=group(name), nativeMesh=paths[mesh]))
                idx = self.node(node)
                if flags & (za.ZA_INST_RAIL | za.ZA_INST_AIRSHIP):
                    self.animate(idx, pos, bool(flags & za.ZA_INST_RAIL))
                triangles += self.counts[mesh]
            for count, fmt in ((h[7], za._FMT_CHAR), (h[8], za._FMT_COLLIDER), (h[9], za._FMT_RAMP)):
                f.seek(count*struct.calcsize(fmt), 1)
            for _ in range(h[10]):
                c = record(f, za._FMT_CAM)
                name = string(c[0])
                lens = dict(aspectRatio=16/9, yfov=math.radians(c[7]), znear=.1, zfar=900.)
                camera = self.append("cameras", dict(name=name, type="perspective", perspective=lens))
                self.node(dict(name="View - "+name, camera=camera, matrix=camera_matrix(c[1:4], c[4:7]),
                               extras=dict(district="Cameras", mood=("Day", "Sunset", "Dusk")[c[8]])))
            addresses = h[-4] if h[11] & za.ZA_SCENE_ROOMS else 0
            landings = 0
            if addresses:
                for number in range(1, addresses+1):
                    room = record(f, za._FMT_ROOM)
                    first, count, flags, district_id, _ = room[14:]
                    for i in range(first, first+count):
                        node = self.doc["nodes"][i]
                        meta = node["extras"]
                        meta["interior"] = string(room[0])
                        meta["district"] = "Interiors"
                        meta["address"] = number
                        meta["quarter"] = DISTRICTS[district_id]
                        title = f'{number:03d} {meta["interior"]}'
                        node["name"] = title
                        meta["entrance"] = room[7:10]
                        if flags & za.ZA_ROOM_LIFT and i < first+count-1:
                            meta["floor"] = i-first+1
                            meta["venue"] = self.doc["meshes"][node["mesh"]]["extras"]["level"] or "Lobby"
                            node["name"] = f'{title} {meta["floor"]:02d} - {meta["venue"]}'
                            landings += 1
                        elif flags & za.ZA_ROOM_LIFT:
                            node["name"] = title+" - Lift"
                            meta["liftCabin"] = True
            if f.read(1):
                raise ValueError("Unexpected trailing data")
        self.doc["animations"] = [self.motion]
        self.doc["asset"]["extras"] = dict(visibleTriangles=triangles, units="metres",
                                           addresses=addresses, liftLandings=landings, cameras=h[10])
        self.doc["buffers"] = [dict(byteLength=len(self.blob))]
        return triangles

    def save(self, output):
        self.blob.extend(bytes(-len(self.blob)%4))
        data = json.dumps(self.doc, separators=(",", ":"), allow_nan=False).encode("utf-8")
        data += b" " * (-len(data)%4)
        size = 28+len(data)+len(self.blob)
        output.parent.mkdir(parents=True, exist_ok=True)
        with open(output, "wb") as target:
            target.write(struct.pack("<4sIII4s", b"glTF", 2, size, len(data), b"JSON"))
            target.write(data)
            target.write(struct.pack("<I4s", len(self.blob), b"BIN\0"))
            target.write(self.blob)
        assert output.stat().st_size == size


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=ROOT)
    parser.add_argument("--output", type=Path, default=ROOT/"build/city/Asterfall.glb")
    args = parser.parse_args()
    model = Exchange(args.root)
    count = model.convert()
    model.save(args.output)
    print(f"{args.output.name}: {count:,} triangles in {len(model.doc['meshes'])} reusable meshes, "
          f"{len(model.doc['cameras'])} cameras, {len(model.textures)} embedded images, "
          f"{args.output.stat().st_size/1048576:.1f} MiB")


if __name__ == "__main__":
    main()
