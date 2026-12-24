"""Build the editable Blender file from the native environment exchange model.

Run with Blender 5.2 in background mode. All images are packed into the result.
"""
import argparse
from math import radians
from pathlib import Path
import struct
import sys

import bpy
import numpy as np
from mathutils import Vector

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "build/city"


def panorama():
    """Shade the same linear cumulus masks used by the real-time renderer."""
    with open(ROOT/"assets/textures/AF_Cumulus.zatex", "rb") as f:
        _, _, w, h, _, _, size, _ = struct.unpack("<8I", f.read(32))
        a = np.frombuffer(f.read(size), np.uint8).reshape((h, w, 4)).astype(np.float32)/255
    a = np.roll(a, -w//4, axis=1)
    y = np.sin(np.linspace(0, np.pi*.5, h)).astype(np.float32)[:, None, None]
    def blend(lo, hi, t):
        return np.array(lo, np.float32)*(1-t) + np.array(hi, np.float32)*t
    def smooth(t):
        t = np.clip(t, 0, 1)
        return t*t*(3-2*t)
    sky = blend([.72, .836, 1.0], [.036, .387, .956], smooth(y/.473))
    sky = blend(sky, [.023, .11, .38], smooth((y-.34)/.66))
    cloud = blend([.448, .643, .989], [1.507, 1.64, 1.847], smooth((a[:, :, 1:2]-.16)/.78))
    cover = smooth(a[:, :, :1]) * smooth(y/.168)
    sky = blend(sky, cloud, cover)
    rgba = np.ones((h*2, w, 4), dtype=np.float32)
    rgba[h:, :, :3] = sky
    rgba[:h, :, :3] = blend([.25, .26, .321], [.72, .836, 1.0], y**9)
    image = bpy.data.images.new("Asterfall Sky", w, h*2, alpha=False, float_buffer=False)
    image.colorspace_settings.name = "Non-Color"
    image.pixels.foreach_set(np.clip(rgba, 0, 1).ravel())
    image.update()
    image.pack()
    return image


def daylight(scene, lights):
    world = bpy.data.worlds.new("Cloud sea")
    scene.world = world
    nodes = world.node_tree.nodes
    nodes.clear()
    link = world.node_tree.links.new
    env = nodes.new("ShaderNodeTexEnvironment")
    env.image = panorama()
    env.location = (-780, 210)
    bg = nodes.new("ShaderNodeBackground")
    bg.inputs["Strength"].default_value = 1.37
    bg.location = (-345, 210)
    link(env.outputs["Color"], bg.inputs["Color"])
    ambient = nodes.new("ShaderNodeBackground")
    ambient.inputs["Strength"].default_value = .707
    ambient.inputs["Color"].default_value = (.599, .709, 1, 1)
    ambient.location = (-345, 440)
    rays = nodes.new("ShaderNodeLightPath")
    rays.location = (-340, -40)
    mix = nodes.new("ShaderNodeMixShader")
    mix.location = (-52, 220)
    link(rays.outputs["Is Camera Ray"], mix.inputs[0])
    link(ambient.outputs[0], mix.inputs[1])
    link(bg.outputs[0], mix.inputs[2])
    out = nodes.new("ShaderNodeOutputWorld")
    out.location = (228, 213)
    link(mix.outputs[0], out.inputs[0])
    data = bpy.data.lights.new("Morning sunlight", "SUN")
    data.energy, data.angle = 3.78, radians(2.4)
    data.color = (1, .906, .797)
    obj = bpy.data.objects.new("Morning sunlight", data)
    lights.objects.link(obj)
    obj.location = (31, -42, 59)
    obj.rotation_euler = Vector((-.69, .31, -.77)).to_track_quat("-Z", "Y").to_euler()
    return obj


def arrange(scene):
    collections = {}
    for item in list(scene.objects):
        district = item.get("district", "Unsorted")
        groups = [district]
        if "address" in item:
            groups.append("Indoors - "+item["quarter"])
            if "floor" in item or "liftCabin" in item:
                groups.append(f'{item["address"]:03d} {item["interior"]}')
        parent_collection = scene.collection
        for label in groups:
            if label not in collections:
                folder = bpy.data.collections.new(label)
                parent_collection.children.link(folder)
                collections[label] = folder
            parent_collection = collections[label]
        for parent in list(item.users_collection):
            parent.objects.unlink(item)
        parent_collection.objects.link(item)
        if item.type=="CAMERA":
            item.data.display_size = .41
            item.data.passepartout_alpha = 1
        if item.type=="MESH":
            item.visible_shadow = True
    for collection in list(bpy.data.collections):
        if not len(collection.objects) and not len(collection.children):
            bpy.data.collections.remove(collection)
    lights = bpy.data.collections.new("Sun and sky")
    scene.collection.children.link(lights)
    daylight(scene, lights)
    scene.camera = bpy.data.objects["View - citadel"]
    # The importer reads vertical FoV. Preserve the lens at the project aspect ratio.
    for obj in collections["Cameras"].objects:
        obj.data.clip_start = .071
        obj.data.clip_end = 1000
    scene.render.engine = "BLENDER_EEVEE"
    scene.render.resolution_x = 1920
    scene.render.resolution_y = 1080
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format = "PNG"
    scene.render.fps = 24
    scene.eevee.taa_render_samples = 32
    scene.frame_start = 1
    scene.frame_end = round(24*260/11)
    scene.frame_set(1)
    scene.unit_settings.system = "METRIC"
    scene.view_settings.view_transform = "Khronos PBR Neutral"
    scene.view_settings.exposure = .07
    scene.name = "Asterfall"
    for screen in bpy.data.screens:
        for area in screen.areas:
            if area.type != "VIEW_3D":
                continue
            space = area.spaces.active
            space.region_3d.view_perspective = "CAMERA"
            space.region_3d.view_camera_zoom = 5.5
            space.overlay.show_overlays = False
            space.clip_end = 1300
            # Solid-texture mode omits the per-vertex paint on roofs and trim.
            # Only initialize material preview in the default working layout.
            if screen.name == "Layout":
                space.shading.type = "MATERIAL"
                space.shading.use_scene_world = True
                space.shading.use_scene_lights = True
            else:
                space.shading.type = "SOLID"
                space.shading.color_type = "VERTEX"
    bpy.ops.object.select_all(action="DESELECT")
    bpy.context.view_layer.objects.active = scene.camera
    scene.render.filepath = "//renders/Asterfall_"


def check(scene, expected):
    meshes = [o for o in scene.objects if o.type=="MESH"]
    cameras = [o for o in scene.objects if o.type=="CAMERA"]
    triangles = sum(len(o.data.polygons) for o in meshes)
    if triangles != expected["visibleTriangles"] or not all(o.data.materials for o in meshes):
        raise RuntimeError(f"Geometry mismatch {triangles} vs {expected['visibleTriangles']}")
    addresses = {o["address"] for o in meshes if "address" in o}
    landings = {(o["address"], o["floor"]) for o in meshes if "floor" in o}
    if addresses != set(range(1, expected["addresses"]+1)) or len(landings) != expected["liftLandings"]:
        raise RuntimeError("Missing address or lift stop")
    if len(cameras) != expected["cameras"] or not all(o.data.lens > 0 for o in cameras):
        raise RuntimeError("Camera export mismatch")
    if not all(im.packed_file for im in bpy.data.images if im.type=="IMAGE"):
        raise RuntimeError("Unpacked external dependency")
    scene.frame_set(1)
    start = scene.objects["Express"].location.x
    scene.frame_set(121)
    if abs(scene.objects["Express"].location.x-start-55)>0.1:
        raise RuntimeError("Missing or incorrect train animation")
    scene.frame_set(1)
    print(f"[Asterfall] {len(meshes)} objects, {triangles} triangles, {len(cameras)} cameras, "
          f"{len(addresses)} addresses, {len(landings)} stops, {len(bpy.data.images)} images, animation verified", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="Reopen the saved project")
    parser.add_argument("--render", nargs="*", default=[])
    args = parser.parse_args(sys.argv[sys.argv.index("--")+1:] if "--" in sys.argv else [])
    root = OUT/"Asterfall.glb"
    filename = OUT/"Asterfall.blend"
    with open(root, "rb") as f:
        import json
        magic, version, _, size, _ = struct.unpack("<4sIII4s", f.read(20))
        if magic != b"glTF" or version != 2:
            raise RuntimeError("Invalid GLB")
        document = json.loads(f.read(size))
    expected = document["asset"]["extras"]
    if args.check:
        bpy.ops.wm.open_mainfile(filepath=str(filename), load_ui=False, use_scripts=False)
        scene = bpy.context.scene
        check(scene, expected)
    else:
        bpy.ops.wm.read_factory_settings(use_empty=True)
        scene = bpy.context.scene
        # The builder already welds matching vertices and keeps hard edges,
        # UV seams and independently painted faces distinct.
        bpy.ops.import_scene.gltf(filepath=str(root), import_pack_images=True,
                                  import_select_created_objects=False, merge_vertices=False)
        arrange(scene)
        check(scene, expected)
        bpy.context.preferences.filepaths.save_version = 0
        bpy.context.preferences.filepaths.file_preview_type = "NONE"
        bpy.ops.wm.save_as_mainfile(filepath=str(filename), compress=True)
    for name in args.render:
        scene.camera = bpy.data.objects["View - "+name]
        scene.render.resolution_percentage = 60
        scene.eevee.taa_render_samples = 12
        scene.render.filepath = str(OUT / ("blender_"+name+".png"))
        bpy.ops.render.render(write_still=True)


if __name__ == "__main__":
    main()
