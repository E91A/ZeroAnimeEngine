"""Street shells, shared room meshes, collision and animated pocket doors.

The outward facade is +Z. One set of dimensions drives the masonry, jambs,
movable leaves, room visibility, furniture and the player's collision hull.
"""
from dataclasses import dataclass
from math import atan2, cos, pi, sin
from random import Random

import numpy as np

import asterfall_materials as paint
import asterfall_room_light as lightmap
from asterfall_mesh import (
    Mesh, local, rectangle, DECOR, GOLD, BRONZE, INK, BONE, STONE, WOOD, NAVY,
    METAL, WALL, ROAD, LAMP, FACADE, NEON, ARC, WHITE,
)
from za_export import (
    eng_mat4_trs, ZA_INST_INTERIOR, ZA_INST_DOORS, ZA_INST_LIFT, ZA_ROOM_LIFT, ZA_ROOM_LOOKOUT,
    ZA_ROOM_FRONT_WINDOW, ZA_ROOM_MEZZANINE, ZA_ROOM_TIMBER, ZA_COLLIDER_PLAYER_ONLY,
)

GUILDS = ("bakery", "tea", "library", "cloth", "lodge", "florist")
RETAIL = ("cafe", "metro", "pharmacy", "music", "ribbon", "night", "motel", "gate")
HOMES = ("hearth", "studio", "herbalist", "weaver", "scholar", "songbird")
TOWERS = ("loft", "office", "gallery", "lounge", "diner", "atelier")
SKY_FLOORS = ("suite", "conservatory", "recital", "sky_office", "arcade_room", "skylounge")
# The two interior widths on Glass Quay share an elevator footprint.
# The shallow lots have their own room plans rather than compressed furniture.
SHOP_UPPER = ("guest", "recording", "study", "salon", "clinic")
SHOP_PODIUM = 4.52
SHOP_STOREY = 3.64
SHOP_STACKS = {
    "motel": ("guest", "guest", "salon", "guest", "study"),
    "music": ("recording", "study", "salon", "recording"),
    "night": ("recording", "salon", "guest"),
    "metro": ("study", "salon", "guest"),
    "pharmacy": ("clinic", "study", "clinic"),
    "ribbon": ("salon", "study", "guest"),
    "gate": ("study", "recording", "salon"),
    "cafe": ("salon", "study", "guest"),
}
LEVEL_NAMES = dict(zip(SKY_FLOORS, ("Sky Suite", "Glass Garden", "Recital Hall", "Courier Office",
                                    "Pixel Arcade", "Sky Lounge")))
LEVEL_NAMES["lookout"] = "Lookout Deck"
LEVEL_NAMES.update(guest="Guest Suite", recording="Studio B", study="Reading Room",
                   salon="Sky Cafe", clinic="Clinic")
POSTS = ("sentinel", "warden", "sunstone", "moonstone", "herald", "scribe", "alchemy", "jeweler")
ESTATE = ("palace", "library_royal", "banquet", "chapel", "embassy", "armory", "archive",
          "watch", "mint")
NAMES = dict(zip(GUILDS + RETAIL + HOMES + TOWERS + ESTATE, (
    "Dawn Bakery", "Leaf & Kettle", "Star Books", "Velvet Tailors", "The Lark Inn", "Iris Florist",
    "Ember Coffee", "Meridian Tickets", "24 H Care", "Nova Records", "Mart 365",
    "Comet Club", "Orbit Hotel", "Star Gate",
    "Hearth House", "Painter's House", "Herbalist's House", "Weaver's House", "Scholar's House", "Songbird House",
    "Skyline Apartment", "Courier Office", "Meridian Gallery", "Moonrise Lounge", "Canal Diner", "Mode Atelier",
    "Hall of the Morning Star", "Royal Library", "Royal Banquet Hall", "Sun Chapel", "Moon Embassy",
    "City Armory", "Crown Archives", "Watch Barracks", "Royal Mint",
)))
NAMES.update(zip(POSTS, ("West Guard Post", "East Gate Office", "Sunstone Vault", "Moonstone Vault",
                         "Herald's Office", "Scribe's Tower", "Royal Apothecary", "Court Jeweler")))
NAMES.update(station="Meridian Station", needle="Meridian Observatory", kiosk="Starwater Kiosk")


# Ground approaches on unobstructed streets. These are optional starting
# positions for a walk, distinct from the interior photo compositions.
APPROACHES = {
    "bakery": ("bakery", 3.72), "tea": ("tearoom", 3.69), "library": ("books", 3.72),
    "hearth": ("house", 3.65), "studio": ("studio", 3.65), "florist": ("florist", 3.65),
    "palace": ("palace", 4.65), "chapel": ("chapel", 4.65), "library_royal": ("royal_library", 4.12),
    "music": ("records", 3.72), "station": ("station", 4.2), "needle": ("observatory", 3.81),
    "loft": ("apartment", 3.74), "gallery": ("gallery", 3.74), "metro": ("tickets", 3.72),
    "motel": ("hotel", 3.72), "cafe": ("coffee", 3.72), "pharmacy": ("pharmacy", 3.72),
    "kiosk": ("kiosk", 3.46), "banquet": ("banquet", 4.05), "lodge": ("inn", 3.78),
}


@dataclass(frozen=True)
class Plan:
    w: float
    d: float
    h: float
    x: float
    span: float
    lintel: float
    style: str


def plan(kind, depth):
    if kind in GUILDS:
        return Plan(5.85, 8.42, 6.27 if kind == "lodge" else 3.64, -1.705, 1.49, 2.55, "oak")
    if kind in HOMES:
        return Plan(7.5, 7.6, 6.27, 0, 1.8, 2.55, "oak")
    if kind in RETAIL:
        return Plan(9.85, 4.9 if depth < 6 else 10.74, 3.06, -1.2214, 2.188, 2.82, "quay")
    if kind in SHOP_UPPER:
        return Plan(9.85, 4.9 if depth < 6 else 10.74, SHOP_STOREY, 0, 0, 0, "quay")
    if kind in TOWERS:
        return Plan(12.4, 12.5, 4, 0, 2.86, 3.1, "quay")
    if kind in SKY_FLOORS:
        return Plan(12.4, 12.5, 4, 0, 0, 0, "quay")
    if kind == "station":
        return Plan(34.84, 12.38, 9.18, 0, 4.46, 3.73, "quay")
    if kind == "kiosk":
        return Plan(3.93, 2.36, 2.68, -.76, 1.33, 2.19, "quay")
    if kind == "lookout":
        return Plan(10, 9, 3.68, 0, 0, 0, "quay")
    if kind == "needle":
        return Plan(10, 9, 5.84, 0, 2.92, 3.17, "quay")
    if kind in POSTS:
        w,d,h = ((5.75,5.79,4.478),(5.148,5.078,4.238),(3.441,4.467,4.064),(4.919,4.926,4.272))[POSTS.index(kind)//2]
        return Plan(w,d,h,0,1.777,2.793,"gold")
    if kind == "palace":
        return Plan(36, 28.5, 9.54, 0, 6.39, 7.76, "gold")
    if kind in ("banquet", "library_royal"):
        return Plan(13.96, 21, 9, 0, 3.06, 5.1, "gold")
    if kind in ("chapel", "embassy"):
        return Plan(25.9, 19, 10.9, 0, 3.63, 5.18, "gold")
    if kind in ("armory", "archive"):
        return Plan(16.99, 23.86, 7.07, 0, 3.72, 4.86, "gold")
    if kind in ("watch", "mint"):
        return Plan(27.5, 4.64, 5.68, 0, 2.4, 3.87, "gold")
    raise KeyError(kind)


# Grouping stays independent of the order used to batch and draw the meshes.
DISTRICTS = ("Aster Market", "Astral Steps", "Crown Terrace", "Glass Quay", "West Meadow",
             "Linden Hills", "Meridian West", "Meridian East", "Meridian South")


def district(kind, door):
    x, _, z = door
    if kind in POSTS+ESTATE:
        return 2
    if kind in RETAIL or kind in ("station", "kiosk", "needle"):
        return 3
    if kind in TOWERS:
        return 8 if abs(x)<50 else 6 if x<0 else 7
    if abs(x) > 50 or z < -90:
        return 4 if x<0 else 5
    return 0 if z > -20 else 1


def storey(kind, p, index, level):
    """Return layout, dimensions and elevation relative to the entrance."""
    if not level:
        return kind, p, 0
    if kind == "needle":
        return "lookout", plan("lookout", 0), 37.14
    if kind in RETAIL:
        stack = SHOP_STACKS[kind]
        style = stack[(level-1)%len(stack)]
        return style, plan(style, p.d), SHOP_PODIUM+(level-1)*SHOP_STOREY
    style = SKY_FLOORS[(index + level*5)%len(SKY_FLOORS)]
    return style, plan(style, 0), p.h*level


def openings(w, x, span):
    """Intervals of front wall either side of the door."""
    for a, b in ((-w/2, x-span/2), (x+span/2, w/2)):
        if b-a > .001:
            yield (a+b)*.5, b-a


def skin(m, w, d, h, p, color, tex=paint.LIME, scale=.33, base=0):
    """Opaque exterior. Only the entrance has a hole. No buried floor slab."""
    for x, size in openings(w, p.x, p.span):
        m.face(x, base, d/2, size, p.lintel-base, color, WALL, tex, scale)
    if h > p.lintel:
        m.face(0, p.lintel, d/2, w, h-p.lintel, color, WALL, tex, scale)
    for j in (1, 2, 3):
        fw, fd = (d, w) if j%2 else (w, d)
        with local(m, yaw=j*pi/2):
            m.face(0, base, fd/2, fw, h-base, color, WALL, tex, scale)
    m.path(-w/2, w/2, -d/2, d/2, h, color, WALL, tex, scale)


def belt(m, w, d, y, h, outset, color, p=None, tex=WHITE):
    """Projecting belt course along a hollow volume."""
    for j in range(4):
        fw, fd = (d, w) if j%2 else (w, d)
        fw += 2*outset
        with local(m, yaw=pi/2*j):
            ranges = openings(fw, p.x, p.span) if p and not j else [(0, fw)]
            for x, size in ranges:
                m.block(x, y, fd/2+outset*.46, size, h, outset*1.08, color, WALL, tex)


def world(frame, x, y, z):
    a, b, d, c, s = frame
    return (a+c*x+s*z, b+y, d-s*x+c*z)


def footprint(frame, x, z, w, d):
    a, _, b = world(frame, x, 0, z)
    c, s = map(abs, frame[3:])
    return a, b, c*w+s*d, c*d+s*w


class Room(Mesh):
    """A furnished module in metres. Cameras and solids use the same local axes."""

    def __init__(self, kind, p):
        super().__init__()
        self.kind, self.p = kind, p
        self.w, self.h, self.d = p.w, p.h, p.d
        self.a, self.b = p.w*.5, p.d*.5
        self.rng = Random(kind)
        self.solids, self.views, self.grades = [], [], []
        self.emitters = []
        self.windows = []

    def solid(self, x, z, w, d, h, y=0, camera=True):
        self.solids.append((*footprint(self.frame, x, z, w, d), y+self.frame[1], h,
                            0 if camera else ZA_COLLIDER_PLAYER_ONLY))

    def view(self, name, eye, aim, fov=61, mood=0):
        self.views.append((name, self.point(eye), self.point(aim), fov, mood))

    def light(self, x, y, z, radius, rgb=(1., .59, .22)):
        self.emitters.append((self.point((x, y, z)), radius, rgb))

    def pane(self, x, y, z, width, height, arched=False):
        self.windows.append((self.point((x, y, z)), self.direction((0,0,1)), width, height, arched))

    def bake(self):
        """Warm pools, cool side light and contact under fixed furniture.
        Neutral vertices use the same color space as the street shaders."""
        pts = np.asarray(self.pos, dtype=np.float32)
        normals = np.asarray(self.nrm, dtype=np.float32)
        color = np.asarray(self.col, dtype=np.float32)
        y = pts[:, 1]
        x, z = pts[:, 0], pts[:, 2]
        edge = np.minimum(self.a-abs(x), self.b-abs(z))
        corner = np.minimum(self.h-y, y)
        visibility = .58 + .14*np.clip(corner*2.35, 0, 1) + .11*np.clip(edge*1.45, 0, 1)
        bounce = np.zeros_like(pts)
        for pos, r, rgb in self.emitters:
            v = np.asarray(pos, np.float32)-pts
            dd = (v*v).sum(axis=1)
            ndl = np.maximum(0, (v*normals).sum(axis=1)/np.sqrt(.06+dd))
            cone = np.maximum(0, 1-dd/(r*r))**2 * (.26+.74*ndl)
            bounce += cone[:, None] * np.asarray(rgb, np.float32)
            visibility += .27*cone
        for cx, cz, w, d, base, height, _ in self.solids:
            dx = np.maximum(abs(x-cx)-w*.5, 0)
            dz = np.maximum(abs(z-cz)-d*.5, 0)
            dy = np.maximum(abs(y-base), 0)
            visibility -= .29*np.maximum(0, 1-(dx*dx+dz*dz+dy*dy*2)*4.2)**2
        vis = np.clip(visibility, .05, 1)
        self.ambient = np.rint(vis*255).astype(np.uint8)
        gain = .914 + np.minimum(.237, .202*bounce)
        gain += np.array([-.021, .001, .056], np.float32) * (1-vis)[:, None]
        color[:, :3] *= gain
        self.col = np.rint(color.clip(0, 255)).astype(np.uint8)


class DoorBatch(Mesh):
    """Both faces of both door leaves share a single indexed draw per atlas."""
    def __init__(self):
        super().__init__()
        self.travel = []

    def add(self, frame, p, index, motif):
        tex, (u, v, s, t) = paint.panel(motif)
        self.frame = frame
        r = p.span/2+.009
        for direction in (-1, 1):
            x0, x1 = sorted((-.002*direction, direction*r))
            left, right = (u, (u+s)*.5) if direction < 0 else ((u+s)*.5, s)
            h = p.lintel+.015
            start = len(self.pos)
            for sign, depth in ((1, -.067), (-1, -.114)):
                self.quad((x0, -.01, depth), (x1, -.01, depth), (x1, h, depth), (x0, h, depth),
                          rectangle(left, v, right, t), "#ffffff", FACADE, tex, normal=(0, 0, sign))
            x = x1 if direction < 0 else x0
            self.quad((x, 0, -.115), (x, 0, -.066), (x, h, -.066), (x, h, -.115),
                      rectangle(u, v, u+.001, t), GOLD, FACADE, tex, normal=(-direction, 0, 0))
            # Telescoping pockets beside a corner must stay inside the shell.
            # Only the concealed end needs to retract in a narrow jamb.
            axis = self.direction((direction, 0, 0))
            limit = max(r+.032, p.w*.5-direction*p.x-.096)
            for x, _, z in self.pos[start:]:
                along = (x-frame[0])*axis[0] + (z-frame[2])*axis[2]
                travel = min(r+.032, limit-along)
                self.travel.append(tuple(round(v*travel*32767/8) for v in axis)+(index,))
        self.frame = Mesh.frame

    def finish(self):
        self.packed_tangents = np.asarray(self.travel, dtype=np.int16)
        self.ambient = np.full(len(self.pos), 234, dtype=np.uint8)


def door_frame(t, p, simple):
    """Jamb returns cover the pocket and leave a continuous walkable threshold."""
    old = p.style == "oak"
    royal = p.style == "gold"
    oak = "#633b39"
    rim = "#b5804e" if royal else oak if old else "#26324f"
    bright = "#ffd067" if old or royal else "#58eaff"
    thickness = .24 if royal else .12
    h, w = p.lintel, p.span
    for side in (-1, 1):
        x = (w/2+thickness*.5)*side
        if simple:
            t.face(x, 0, .046, thickness, h, rim)
            with local(t, x=w/2*side, z=-.08, yaw=-side*pi/2):
                t.face(0, 0, 0, .42, h, rim)
        else:
            t.block(x, 0, -.013, thickness, h+.09, .49, rim)
            t.block(x, .05, .248, thickness*.27, h-.12, .036, GOLD if old or royal else bright, METAL)
            t.block(x, 0, .09, thickness*1.29, .21, .37, BRONZE if old else STONE)
    t.face(0, h, .046, w+2*thickness, thickness, rim)
    t.face(0, h+.028, .053, w*.95, .037, bright, LAMP if old else NEON)
    if not simple:
        t.block(0, h, 0, w+2*thickness, thickness, .45, rim)
        t.face(0, h+.024, .226, w*.87, .044, bright, NEON)
        t.jewel(0, h+.093, .25, .079, .204, bright, LAMP)
    t.path(-w*.5, w*.5, -.28, .32, .049, STONE if old else rim, WALL, paint.STONE)
    t.path(-w*.5, w*.5, .234, .269, .052, bright, METAL)


class Rooms:
    def __init__(self, city):
        self.city = city
        self.sites = []
        self.doors = DoorBatch()
        self.modules = {}
        self.views = {}
        self.records = []
        self.shade = []
        self.lightmap = lightmap.FloorAtlas()

    def add(self, t, w, d, height, kind, *, simple=False, motif=None, name=None):
        """Install an entrance in the current transform. Return shell dimensions."""
        ref = plan(kind, d)
        sx, sz = w/ref.w, d/ref.d
        p = Plan(w, d, ref.h, sx*ref.x, ref.span*sx, ref.lintel, ref.style)
        if height < p.h or p.span*.5 + abs(p.x) >= w*.5-.1:
            raise ValueError(f"{kind} doesn't fit its envelope {w} {d} {height}")
        x, y, z, c, s = t.frame
        if abs(c*s) > .00001:
            raise ValueError("Axis-aligned collision requires quarter turns")
        with local(t, x=p.x, z=d/2):
            door_frame(t, p, simple)
            default = dict(oak="door", gold="iron", quay="slide")[p.style]
            self.doors.add(t.frame, p, len(self.sites), motif or default)
            door = t.point((0, 0, 0))
        site = (kind, ref, name or NAMES[kind], t.frame, door, sx, sz)
        levels = int(height/ref.h) if kind in TOWERS else 2 if kind == 'needle' else 1
        if kind in RETAIL:
            levels = 1+int((height-SHOP_PODIUM-.16)/SHOP_STOREY)
            if levels < 2:
                raise ValueError(f"{kind} requires space for its upper floor")
        self.sites.append((*site, levels))
        if levels > 1:
            # Close the ground-floor aperture for upper levels.
            self.city.obstacle(*footprint(t.frame, p.x, d/2-.05, p.span, .29),
                               height-p.h, y=y+p.h+.3)
        _, _, wx, wz = footprint(t.frame, 0, 0, w, d)
        self.shade.append(dict(min=(x-wx/2, y, z-wz/2), max=(x+wx/2, y+height, z+wz/2)))
        def wall(px, pz, width, depth):
            self.city.obstacle(*footprint(t.frame, px, pz, width, depth), height, y=y)
        for cx, width in openings(w, p.x, p.span):
            wall(cx, d/2-.05, width, .29)
        wall(0, -d/2+.046, w, .29)
        for side in (-1, 1):
            wall(side*(w*.5-.045), 0, .28, d)
        # Camera-only overhead limits prevent orbiting through lintels.
        self.city.obstacle(*footprint(t.frame, p.x, d/2, p.span, .39),
                           height-p.lintel, y=y+p.lintel+.3, camera_only=True)
        return p

    def template(self, kind, p):
        from asterfall_furnish import furnish
        key = (kind, p)
        if key not in self.modules:
            r = Room(kind, p)
            r.level_name = LEVEL_NAMES.get(kind, "")
            furnish(r)
            r.bake()
            self.lightmap.bake(r)
            mesh = self.city.store("room_"+kind+("_small" if p.d < 6 else ""), r)
            self.modules[key] = (mesh, r.solids, r.views, r.grades)
        return self.modules[key]

    def finish(self):
        if not 0 < len(self.sites) <= 1024:
            raise ValueError("Door table capacity exceeded")
        self.doors.finish()
        self.city.batch("doors", self.doors, DECOR | ZA_INST_DOORS)
        self.city.street_occluders = list(self.city.colliders) + self.shade
        # Large floors go first for a compact atlas, independently of street order.
        plans = dict.fromkeys(storey(kind, p, i, level)[:2]
                              for i, (kind, p, *_, levels) in enumerate(self.sites)
                              for level in range(levels))
        from asterfall_heights import cabin, cab_center
        cab = self.city.store("room_lift", cabin())
        for kind, p in sorted(plans, key=lambda e: -e[1].d):
            self.template(kind, p)
        self.lightmap.save(self.city.root)
        self.city.textures.add(lightmap.NAME)
        stops = 0
        for index, (kind, p, name, frame, door, sx, sz, levels) in enumerate(self.sites):
            x, y, z, c, s = frame
            _, _, views, grades = self.modules[kind, p]
            _, _, w, d = footprint(frame, 0, 0, p.w*sx, p.d*sz)
            first = len(self.city.instances)
            # Small differences in plaster and varnish between neighboring homes.
            tints = ((255, 255, 255, 255), (254, 245, 229, 255), (232, 247, 255, 255),
                     (247, 235, 250, 255), (234, 254, 240, 255))
            observatory = kind == "needle"
            room_flags = ZA_ROOM_LIFT if levels>1 else 0
            if p.style == "oak":
                room_flags |= ZA_ROOM_TIMBER
            if kind in HOMES or kind == "lodge":
                room_flags |= ZA_ROOM_MEZZANINE
            if observatory:
                room_flags |= ZA_ROOM_LOOKOUT
            if kind in RETAIL:
                room_flags |= ZA_ROOM_FRONT_WINDOW
            for level in range(levels):
                style, shape, offset = storey(kind, p, index, level)
                cap = y+offset
                mesh, solids, shots, _ = self.modules[style, shape]
                tint = tints[(index*37 + int(x+z) + level*3) % len(tints)] if kind in HOMES+TOWERS or level else tints[0]
                model = eng_mat4_trs((x, cap, z), atan2(s, c), (sx, 1, sz))
                self.city.instances.append(dict(model=model, mesh_idx=mesh, flags=DECOR | ZA_INST_INTERIOR,
                                                tint=tint))
                for u, v, fw, fd, by, height, flags in solids:
                    cx, cz, width, depth = footprint(frame, u*sx, v*sz, fw*sx, fd*sz)
                    self.city.obstacle(cx, cz, width, depth, height, y=cap+by, low=bool(flags))
                top = cap+shape.h
                self.city.obstacle(x, z, w-.1, d-.1, .2, y=top+.3, camera_only=True)
                if level and (kind in RETAIL or (level == levels-1 and (level > 10 or observatory))):
                    def at(q):
                        return world(frame, q[0]*sx, q[1]+cap-y, q[2]*sz)
                    for key, eye, aim, fov, mood in shots:
                        self.views.setdefault(key, (key, at(eye), at(aim), fov, mood))
            if levels > 1:
                stops += levels
                lx, lz = cab_center(p)
                origin = (x,y,z) if observatory else world(frame, lx*sx, 0, lz*sz)
                model = eng_mat4_trs(origin, atan2(s,c) + (pi/2 if observatory else 0), (sx, 1, sz))
                self.city.instances.append(dict(model=model, mesh_idx=cab,
                                                flags=DECOR | ZA_INST_INTERIOR | ZA_INST_LIFT))
            lo, hi = (x-w/2, y, z-d/2), (x+w/2, top, z+d/2)
            self.records.append(dict(name=name, min=lo, max=hi, door=door, half_width=p.span*sx/2,
                                     height=p.lintel, normal=(s, c), first_instance=first,
                                     flags=room_flags, district=district(kind, door),
                                     wall_height_cm=int((self.shade[index]["max"][1]-y)*100),
                                     instance_count=len(self.city.instances)-first))
            for x0, x1, z0, z1, y0, y1 in grades:
                a = world(frame, x0*sx, y0, z0*sz)
                b = world(frame, x1*sx, y1, z1*sz)
                vals = tuple(a[1] if (v-a[0])*s + (q-a[2])*c < (z1-z0)*sz*.5 else b[1]
                             for q in sorted((a[2], b[2])) for v in sorted((a[0], b[0])))
                self.city.ramps.append(dict(min_x=min(a[0], b[0]), max_x=max(a[0], b[0]),
                                            min_z=min(a[2], b[2]), max_z=max(a[2], b[2]),
                                            y00=vals[0], y10=vals[1], y01=vals[2], y11=vals[3], flags=1))

            def transform(q):
                return world(frame, q[0]*sx, q[1], q[2]*sz)
            if kind in APPROACHES:
                label, offset = APPROACHES[kind]
                key = "arrival_" + label
                pos = (door[0]+s*offset, y+1.48, door[2]+c*offset)
                aim = (door[0], y+1.52, door[2])
                mood = 2 if p.style == "quay" else 1 if kind in ("studio","florist") else 0
                self.views.setdefault(key, (key, pos, aim, 56, mood))
            for key, eye, aim, fov, mood in views:
                self.views.setdefault(key, (key, transform(eye), transform(aim), fov, mood))
        print(f"Floor atlas occupied {self.lightmap.skyline.mean()/lightmap.HEIGHT:.1%}, {self.lightmap.skyline.max()} rows")
        print(f"{len(self.records)} entrances, {len(self.modules)} furnished room modules, {stops} lift stops")
