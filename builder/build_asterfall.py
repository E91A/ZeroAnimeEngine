"""Build the playable Asterfall district from the engine's own mesh primitives."""
import argparse
from math import pi
from pathlib import Path
from time import perf_counter

from za_export import (
    ZA_CHAR_NPC, ZA_CHAR_PLAYER, ZA_CHAR_RESIDENT, ZA_SCENE_ASTERFALL, ZA_INST_SCENERY,
    ZA_COLLIDER_PLAYER_ONLY, ZA_COLLIDER_RAILING, eng_mat4_trs, write_zascene,
)
from asterfall_mesh import Mesh, SOLID, DECOR, WHITE
import asterfall_sky
import asterfall_lighting
from asterfall_materials import build_materials
from asterfall_rooms import Rooms
from asterfall_staff import attendants

SPAWN = (0, 0, 20.5)
ACTORS = ("renji", "haru", "nao", "hana")
CLIPS = ("idle", "walk", "run", "wave", "talk")
VIEWS = [
    ("citadel", (19, 16, 39), (-10, 16, -31), 47, 0),
    ("harbor", (-29, 8, 24), (3, 10, -5), 46, 1),
    ("crossing", (3.43, 2.3, 17), (-6.6, 7.72, 49), 52, 2),
    ("bridge", (-2.9, 1.96, 25.8), (.2, 5.73, -15), 54, 0),
    ("market", (.41, 1.72, 7.64), (-3.22, 3.9, -8.5), 57, 0),
    ("steps", (5, 2.2, -15.2), (-1, 13, -51), 55, 0),
    ("court", (-3.81, 5.9, -44.67), (1.3, 9.11, -54), 57, 0),
    ("arcade", (20.96, 2.34, 4.65), (21.08, 2.98, -7.1), 61, 0),
    ("cart", (-1.42, 2.14, 5.97), (-8.27, 2.04, .2), 52, 0),
    ("canal", (-28, 1.5, 21), (2, 3, 13.5), 46, 0),
    ("gate", (-1.75, 1.63, 19.8), (.6, 6.4, 41), 56, 2),
    ("station", (2.24, 1.38, 42.24), (-.48, 6.6, 70), 54, 2),
    ("tracks", (5.47, 2.19, 53.1), (-9.18, 10.1, 67), 47, 2),
    ("avenue", (-5.71, 1.824, 83.3), (2.18, 5.34, 49.36), 52, 2),
    ("skyline", (-55, 66, 45), (-6, 12, -16), 59, 0),
    ("rooftops", (22, 23.45, 14), (-4, 22.65, -54), 48, 0),
    ("south", (-7, 25, 1), (0, 14.6, 71), 61, 2),
    ("high_road", (52.54, 1.76, 8.67), (69.3, 3.48, 5), 57, 0),
    ("terraces", (61.8, 5.69, -31.94), (73.3, 6.72, -34.51), 58, 0),
    ("lantern_lane", (73.62, 5.76, -39.27), (73.1, 13.11, -74), 58, 1),
    ("heights", (55.51, 1.67, 64.93), (74.64, 5.26, 67.74), 59, 2),
    ("promenade", (53.29, 1.68, 26.51), (69.84, 5.83, 31.32), 58, 1),
    ("quay_lane", (88.42, 1.71, 106.3), (87.89, 6.89, 134.82), 61, 2),
    ("arrival_bridge", (0, 1.48, 20.5), (0, 5, -12), 56, 0),
    ("arrival_market", (-1.84, 1.48, 2.98), (.75, 4.67, -16), 56, 1),
    ("arrival_quay", (.08, 1.48, 21.67), (.08, 6.46, 46), 56, 2),
    ("map", (0, 168, 18), (0, 0, 14), 56, 0),
]


def characters():
    places = [
        (SPAWN, 0, ""),
        ((4.8, 0, -4.8), 2.58,
         "See the star on that clock?|When it touches the spire, the airship leaves for the northern peaks."),
        ((-4.9, 0, 32.6), -.68,
         "Walk through the ring. You can feel the rails hum from here.|Last train to Meridian leaves at dusk."),
        ((-5.3, 4, -49.5), -2.35,
         "They say the river used to run through this courtyard.|Look for the old tide marks under the arch."),
    ]
    for i, (name, (pos, yaw, line)) in enumerate(zip(ACTORS, places)):
        yield dict(name=name.title(), rig_idx=i, pos=pos, yaw=yaw, archetype=i,
                   role_flags=ZA_CHAR_NPC if i else ZA_CHAR_PLAYER, dialogue=line,
                   **{f"{clip}_anim_idx": i*len(CLIPS)+j for j, clip in enumerate(CLIPS)})

    # Each line segment is clear of the market stands, trees and railings.
    # This also makes locomotion reproducible for capture and route tests.
    walkers = (
        ("Iris", 2, (-3.43, 0, 7.72), 0, 22.27, 1.81, "e6a759", "186e68",
         "The florist opens at first light. Her name is on the sign.|Mine too, as it happens."),
        ("Rowan", 0, (3.12, 0, -13.27), pi, 21.76, 2.05, "6c3e30", "984453",
         "The morning bread is best while the bells are ringing."),
        ("Leon", 1, (2.31, 4, -34.34), pi, 14.19, 1.71, "dbb276", "244879",
         "These stones remember every parade since the old crown fell."),
        ("Ari", 3, (-18.7, 0, 5.986), pi/2, 9.91, 1.68, "413156", "224f85",
         "I take my tea down to the canal. You can see the courier airship from here."),
        ("Mira", 3, (20.42, 0, 3.97), 0, 17.68, 1.82, "ba6990", "794c75",
         "Look at the fruit stands across the lane. The gold pears grow on the hill."),
        ("Jun", 0, (-3.3, 0, 43.8), -pi/2, 6.4, 1.62, "8097b4", "26707a",
         "Count the stars around the gate. There is one for each month of the year."),
        ("Sora", 2, (8.22, 0, 72.41), 0, 25.12, 2.02, "7a2d4d", "ce6d5f",
         "The express runs right over our heads. I can feel it through my shoes."),
        ("Nico", 1, (-8.32, 0, 43.21), pi, 37.72, 1.94, "434660", "39416e",
         "Turn beside the record shop to get to the west bridge."),
        ("Elin", 3, (4.72, 0, 83.64), pi/2, 10.77, 1.73, "e4c2b2", "d2a261",
         "The station clock and the palace clock always strike together."),
        ("May", 2, (-35.21, 0, 27.1), 0, 19.84, 1.87, "784435", "4b5c82",
         "This is the quiet crossing. You can see both sides of the city from here."),
    )
    for name, rig, pos, yaw, length, speed, hair, coat, line in walkers:
        yield dict(name=name, rig_idx=rig, pos=pos, yaw=yaw, archetype=rig, dialogue=line,
                   role_flags=ZA_CHAR_NPC | ZA_CHAR_RESIDENT, walk_m=length, walk_mps=speed,
                   hair_rgb=int(hair, 16), coat_rgb=int(coat, 16),
                   **{f"{clip}_anim_idx": rig*len(CLIPS)+j for j, clip in enumerate(CLIPS)})


def validate_routes(people, colliders):
    """Catch overlaps with props before publishing a new street layout."""
    from math import cos, sin
    for ch in people:
        if len(ch["dialogue"].encode("ascii")) >= 128:
            raise ValueError(f"{ch['name']} dialogue exceeds the available 127 bytes")
        x0, _, z0 = ch["pos"]
        length = ch.get("walk_m", 0)
        x1, z1 = x0-sin(ch["yaw"])*length, z0-cos(ch["yaw"])*length
        y = ch["pos"][1]
        nearby = [b for b in colliders if not b["flags"] & 4 and
                  b["min"][1] < y+1.65 and b["max"][1] > y+.15 and
                  b["min"][0] < max(x0,x1)+.3 and b["max"][0] > min(x0,x1)-.3 and
                  b["min"][2] < max(z0,z1)+.3 and b["max"][2] > min(z0,z1)-.3]
        n = max(1, int(length * 10))
        for i in range(n+1):
            t = length*i/n
            x, z = x0-sin(ch["yaw"])*t, z0-cos(ch["yaw"])*t
            for b in nearby:
                a, c = b["min"], b["max"]
                dx, dz = max(a[0]-x, 0, x-c[0]), max(a[2]-z, 0, z-c[2])
                if dx*dx + dz*dz < .29**2:
                    raise ValueError(f"{ch['name']} at ({x:.2f}, {z:.2f}) intersects {b}")


class City:
    """Static sections are batched by neighborhood. Repeated props share meshes."""
    def __init__(self, root):
        self.root = Path(root)
        self.mesh_refs, self.instances = [], []
        self.colliders, self.ramps = [], []
        self.rooms = Rooms(self)
        self.frontages = []
        self.textures = {WHITE, asterfall_sky.NAME, "T_Eyes.zatex"}
        self.textures.update(f"T_{part}_{actor}.zatex" for part in ("Char", "Eye") for actor in ACTORS)
        self.counts = []
        self.mesh_lights, self.lights = [], []
        self.textures.add(asterfall_lighting.NAME)

    def store(self, name, mesh):
        if not len(mesh.pos) or mesh.frame != Mesh.frame:
            raise ValueError(f"Empty mesh or unclosed local transform for {name}")
        path = f"assets/meshes/af_{name}.zamesh"
        if path in self.mesh_refs or len(path.encode("utf-8")) >= 64:
            raise ValueError(f"Duplicate or oversized mesh path {path}")
        mesh.save(self.root / path, smooth_outline=False, weld=True)
        self.mesh_refs.append(path)
        self.mesh_lights.append(mesh.lights)
        self.textures.update(tex for _, tex, _ in mesh.buckets)
        self.counts.append(sum(len(idx)//3 for idx in mesh.buckets.values()))
        return len(self.mesh_refs)-1

    def place(self, index, flags, x=0, y=0, z=0, yaw=0, scale=1):
        model = eng_mat4_trs((x, y, z), yaw, (scale,)*3)
        self.instances.append(dict(model=model, mesh_idx=index, flags=flags))
        for (u, _, v), r, color in self.mesh_lights[index]:
            self.lights.append((x + model[0]*u + model[8]*v, z + model[2]*u + model[10]*v,
                                r*scale, color))

    def batch(self, name, mesh, flags=SOLID):
        self.place(self.store(name, mesh), flags)

    def batches(self, name, solid, trim):
        self.batch(name, solid)
        self.batch(name+"_trim", trim, DECOR)

    def obstacle(self, x, z, width, depth, h=10, y=0, *, low=False, railing=False, camera_only=False):
        if min(width, depth, h) <= 0:
            raise ValueError(f"Invalid obstacle dimensions at ({x}, {z})")
        flags = 4 if camera_only else ZA_COLLIDER_RAILING if railing else ZA_COLLIDER_PLAYER_ONLY if low else 0
        self.colliders.append({"min": (x-width/2, y-.3, z-depth/2),
                               "max": (x+width/2, y+h, z+depth/2), "flags": flags})

    def grade(self, x0, x1, z0, z1, y0, y1):
        self.ramps.append(dict(min_x=x0, min_z=z0, max_x=x1, max_z=z1,
                               y00=y0, y10=y0, y01=y1, y11=y1))

    def save(self):
        self.rooms.finish()
        cameras = [dict(name=name, eye=eye, aim=aim, fov_deg=fov, mood=mood)
                   for name, eye, aim, fov, mood in VIEWS[:-1]+list(self.rooms.views.values())+VIEWS[-1:]]
        tex = ["assets/textures/"+name for name in sorted(self.textures)]
        anim = [f"assets/anims/{actor}_{clip}.zaanim" for actor in ACTORS for clip in CLIPS]
        path = self.root / "assets/scenes/asterfall.zascene"
        asterfall_lighting.bake(self.root, self.street_occluders, self.lights)
        from asterfall_uniforms import city_rigs
        staff = list(attendants(self.rooms.sites, CLIPS))
        rigs = city_rigs(self.root, ACTORS, staff)
        people = list(characters()) + staff
        validate_routes(people, self.colliders)
        for person in staff:
            x,y,z = person["pos"]
            self.obstacle(x,z,.389,.389,1.63,y=y,low=True)
        print(f"{len(staff)} indoor attendants, {len(people)-len(staff)} street characters")
        write_zascene(path, self.mesh_refs, tex, rigs, anim, self.instances, people,
                      self.colliders, self.ramps, cameras,
                      sun_dirs=[(.69, .77, .31), (-.72, .44, .39), (.26, .8, -.37)],
                      spawn_pos=SPAWN, spawn_yaw=0, water_level=-1.52, flags=ZA_SCENE_ASTERFALL,
                      rooms=self.rooms.records)
        from asterfall_catalog import export_catalog
        export_catalog(path, self.root / "build/doors/Building-directory.csv")
        n = sum(self.counts[i["mesh_idx"]] for i in self.instances)
        rt = sum(self.counts[i["mesh_idx"]] for i in self.instances if not i["flags"] & ZA_INST_SCENERY)
        print(f"{path.name}: {len(self.instances)} instances, {len(self.mesh_refs)} meshes, "
              f"{len(tex)} textures, {n:,} triangles ({rt:,} in structural batches)")
        print(f"{len(self.colliders)} colliders, {len(self.ramps)} grades, {len(cameras)} cameras")


def build(root, mesh_only=False):
    from asterfall_canal import waterfront
    from asterfall_old_town import market, crown
    from asterfall_quay import glass_quay
    from asterfall_scenery import skyline, gardens

    start = perf_counter()
    if not mesh_only:
        build_materials(root / "assets/textures")
        asterfall_sky.bake_sky(root / "assets/textures")
    city = City(root)
    for district in (waterfront, market, crown, glass_quay, gardens, skyline):
        district(city)
    city.save()
    print(f"Built Asterfall in {perf_counter()-start:.2f} seconds.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument("--mesh-only", action="store_true", help="Regenerate geometry and ground light only.")
    args = parser.parse_args()
    build(args.root, args.mesh_only)
