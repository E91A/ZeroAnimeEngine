"""Shared porch, lamp and shopfront sets for the outer neighborhoods.

The door is at the local origin. Only the width varies from lot to lot.
Colliders match the projected footprint of the boxes, benches and planters.
"""
from collections import defaultdict
from math import pi

from asterfall_mesh import Mesh, DECOR, GOLD, INK, WALL, LAMP, NEON, local
from asterfall_rooms import footprint
from za_export import ZA_INST_FRONTAGE, eng_mat4_trs


def blossom(m, x, y, z, width, variety):
    colors = (("#ff6688", "#fff2ac"), ("#ff812f", "#fff6e3"), ("#a895ec", "#f4548e"))[variety]
    m.block(x, y, z, width, .29, .384, ("#964733", "#82543a", "#864033")[variety])
    m.block(x, y+.218, z, width+.051, .071, .427, "#e29c5d")
    m.block(x, y+.038, z, width+.03, .043, .407, "#643238")
    for j in range(5):
        cx = x + (j-2)*width*.177
        py = y+.365+(j%2)*.05
        m.ball(cx, py, z, width*.147, .172, .202, ("#377851", "#8cbe48", "#408048")[j%3], WALL, 5, 3)
        m.jewel(cx-.062, py+.078, z+.114, .11, .212, colors[j%2], WALL, 4)
        m.jewel(cx+.094, py+.144, z-.04, .084, .134, colors[(j+1)%2], WALL, 4)


def porch(variety):
    m = Mesh()
    roof = ("#af3640", "#285480", "#1a7368")[variety]
    trim = ("#ef7972", "#659dce", "#51b99c")[variety]
    pine = ("#834234", "#623133", "#5a3744")[variety]
    for side in (-1, 1):
        m.block(side*.99, 0, .119, .173, 2.71, .196, pine)
        m.block(side*.99, .03, .138, .249, .349, .217, "#aa663f")
        m.block(side*.99, .274, .134, .26, .078, .244, GOLD)
        m.block(side*3.59, 0, .088, .179, 3.35, .168, pine)
        m.block(side*2.319, 2.594, .109, 2.15, .108, .171, pine)
        m.block(side*2.319, .471, .141, 2.15, .108, .233, "#ebad70")
    m.block(0, 3.04, .133, 7.52, .171, .241, pine)
    m.block(0, 3.215, .113, 7.44, .049, .167, GOLD)
    # A shallow tiled overhang above the double doors.
    for i in range(3):
        m.block(0, 2.905-.098*i, .157+.23*i, 2.47+.086*i, .155, .302, roof)
        m.face(0, 2.94-.098*i, .311+.23*i, 2.47+.086*i, .039, trim)
    m.block(0, 2.608, .669, 2.711, .108, .159, pine)
    for x in (-1.107, 1.107):
        m.rod((x, 2.29, .134), (x, 2.634, .67), .058, pine, WALL, 4)
    m.jewel(0, 2.655, .761, .146, .289, GOLD, WALL, 4)
    side = -1 if variety == 1 else 1
    blossom(m, 2.317*side, .271, .382, 1.91, variety)
    if variety == 1:
        # A low wooden stoop for the blue houses.
        for i in range(3):
            m.block(2.32, .437, .217+i*.18, 1.912, .089, .155, "#b0603f")
        for x in (1.634, 3.01):
            m.block(x, 0, .387, .126, .45, .498, pine)
    else:
        blossom(m, -2.317, .286, .382, 1.88, 2-variety)
    # Wrought bracket and warm glass.
    x = -side*1.264
    m.block(x, 2.592, .714, .081, .147, 1.29, INK)
    m.cyl(x, 2.105, 1.214, .146, .219, .387, "#ffe08a", LAMP, 6)
    m.cyl(x, 2.488, 1.214, .275, .082, .117, INK, WALL, 6)
    m.cyl(x, 2.023, 1.214, .066, .18, .092, GOLD, WALL, 6)
    m.jewel(x, 1.984, 1.214, .067, .163, INK, WALL, 4)
    m.pool(x, 1.214, 4.52, (.94, .477, .14))
    return m, [(-2.317, .382, 2.024, .457, .78), (2.317, .382, 2.024, .45, .78)]


def streetfront(variety):
    m = Mesh()
    accent = ("#31effb", "#ff52ae", "#ffd83e")[variety]
    strip = ("#2669bd", "#af2071", "#eb5c34")[variety]
    casing = "#344261"
    # Backlit canopy, slender steel mullions and a rain gutter.
    m.block(0, 3.975, .557, 12.36, .141, 1.058, casing)
    m.block(0, 3.891, 1.046, 12.373, .11, .131, strip)
    m.block(0, 3.93, 1.093, 12.38, .062, .069, accent, NEON)
    m.block(0, 3.057, .579, 3.811, .133, 1.12, "#1c2b43")
    m.block(0, 3.08, 1.136, 3.794, .059, .057, accent, NEON)
    for side in (-1, 1):
        m.block(side*1.52, 0, .146, .182, 3.14, .247, casing)
        m.face(side*1.52, .064, .272, .067, 2.934, accent, NEON)
        for x in (2.671, 4.806, 5.953):
            m.block(side*x, 0, .134, .073, 4, .116, INK)
        m.block(side*3.794, .075, .197, 4.409, .18, .301, casing)
        m.block(side*3.794, 3.067, .198, 4.409, .133, .284, "#7786ac")
        m.block(side*3.794, 3.056, .321, 4.409, .044, .079, accent, LAMP)
    # Back-to-back vertical wayfinding panel, readable down the long street.
    sign = ("wave", "prism", "star_chart")[variety]
    x = 5.411
    m.block(x, 2.535, .99, .161, 1.321, .874, casing)
    for side in (-1, 1):
        with local(m, x=x+.089*side, z=.99, yaw=side*pi/2):
            m.face(0, 2.55, .006, .86, 1.268, accent, NEON)
            m.panel(sign, 0, 2.608, .013, .755, 1.163, mat=NEON)
    # A lit vending machine by the entrance and a pocket garden.
    m.block(-4.83, .029, .72, 1.304, 2.263, .741, strip)
    m.block(-4.83, .33, 1.091, 1.104, .363, .068, INK)
    m.face(-4.83, .531, 1.128, .859, .049, "#bcc9eb")
    m.face(-4.83, 1.037, 1.098, 1.208, 1.141, "#c8f2ff", LAMP)
    for j in range(3):
        m.block(-4.83, 1.082+j*.352, 1.137, 1.18, .049, .098, casing)
        for i in range(5):
            color = ("#f22546", "#2654a9", "#ffb123", "#3bb580", "#ff616b")[(i-j)%5]
            m.cyl(-5.264+i*.212, 1.126+j*.352, 1.14, .074, .074, .227, color, WALL, 5)
    m.block(-4.465, .76, 1.136, .369, .17, .135, casing)
    m.face(-4.449, .804, 1.205, .206, .042, "#5cffce", LAMP)
    m.block(4.128, .031, .66, 2.592, .501, .69, "#abb3cd")
    m.block(4.128, .425, .66, 2.678, .086, .75, casing)
    for j in range(5):
        cx = 3.193+j*.452
        m.ball(cx, .645, .656, .387, .318+.11*(j%2), .34,
               ("#008575", "#559e42", "#4fc77b")[j%3], WALL, 5, 3)
    m.block(4.128, .237, 1.014, 2.51, .074, .039, accent, LAMP)
    m.pool(0, .85, 6, ((.024, .572, .96), (.98, .094, .789), (.87, .43, .051))[variety])
    m.pool(-4.74, 1.416, 3.37, (.33, .732, .885))
    return m, [(-4.83, .759, 1.333, .894, 2.287), (4.128, .66, 2.678, .75, .99)]


def frontages(city, lots):
    """Emit contiguous runs of equal meshes so a street needs few draws."""
    groups = defaultdict(list)
    for tall, variant, w, frame in lots:
        groups[tall, variant].append((w, frame))
    for (tall, variant), places in groups.items():
        mesh, solids = (streetfront if tall else porch)(variant)
        prefix = "business_shop" if tall else "old_hills_porch"
        index = city.store(f"{prefix}_{variant}", mesh)
        for width, frame in places:
            x, y, z, c, _ = frame
            sx = width/(12.4 if tall else 7.5)
            model = eng_mat4_trs((x, y, z), pi if c<0 else 0, (sx, 1, 1))
            city.instances.append(dict(mesh_idx=index, model=model, flags=DECOR | ZA_INST_FRONTAGE))
            for u, v, w, d, h in solids:
                city.obstacle(*footprint(frame, u*sx, v, w*sx, d), h, y=y)
            for (u, _, v), r, color in mesh.lights:
                city.lights.append((x+c*sx*u, z+c*v, r, color))
