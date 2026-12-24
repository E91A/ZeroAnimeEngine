"""Common planting, outlying districts, alpine rim and air traffic."""
from math import cos, sin, tau, pi, sqrt
from random import Random

import numpy as np

import asterfall_materials as paint
from asterfall_mesh import (
    Mesh, local, around, rectangle, SOLID, DECOR, GOLD, BRONZE, INK,
    NAVY, STONE, BONE, LAMP, METAL, WALL, ARC, ROOF, LAND, LEAF, ROAD, NEON,
)
from asterfall_old_town import pitched, SLATES, RENDERS, flower_box
from asterfall_quay import ALLOY
from asterfall_rooms import TOWERS, HOMES, openings
from asterfall_streets import frontages
from za_export import ZA_INST_AIRSHIP


def tree(pink, seed):
    m, foliage = Mesh(), Mesh()
    rng = Random(seed)
    palette = (("#ff839b", "#ffb5b4", "#fc93b2", "#ffdcdd", "#f887aa") if pink else
               ("#439055", "#80b645", "#8cc548", "#b2ce47", "#299468"))
    bark = "#6b4349" if pink else "#6c473c"
    m.cyl(0, .04, 0, .243, .151, 2.67, bark, WALL, 7, paint.TIMBER)
    m.rod((0, 2.48, 0), (-.357, 4.54, .182), .144, bark, WALL, 5)
    # A closed core keeps the tree full from overhead and casts a stable shadow.
    m.ball(0, 4.262, 0, 1.935, 1.346, 1.837, palette[0], LEAF, 9, 5, .091)
    for i, (a, _) in enumerate(around(6)):
        h = rng.uniform(2.94, 4.49)
        r = rng.uniform(1.33, 2.114)
        x, z = cos(a)*r, sin(a)*r
        m.rod((0, 1.83+i*.115, 0), (x*.698, h-.389, z*.74), .095, bark, WALL, 5)
        m.rod((x*.69, h-.389, z*.74), (x*.937, h+.389, z*.903), .063, bark, WALL, 4)
    for j in range(19):
        a = j*2.399
        r = 2.197 * sqrt((18-j)/18)
        cx, cz = sin(a)*r, cos(a)*r
        cy = 3.37 + j*.136 + rng.uniform(-.347, .347)
        radius = rng.uniform(.73, 1.28)
        col = palette[rng.choice((0, 4, 1) if j<9 else (1, 2, 3))]
        foliage.ball(cx, cy, cz, radius, .706*radius, radius, col, LEAF, 7, 4, .14)
        # Leaf sprays are distributed over the outer lobes rather than forming
        # a camera-facing cross. They move with the canopy in the foliage pass.
        for k in range(17):
            a = k*2.399 + rng.random()
            v = rng.uniform(-.76, .9)
            dr = radius*sqrt(1-v*v)
            x, z = cx+dr*sin(a), cz+dr*cos(a)
            y = cy+.68*radius*v
            w = rng.uniform(.391, .723)*radius
            b = rng.uniform(-.56, .56)
            du = (w*cos(a), b*.45, -w*sin(a))
            dv = (-sin(a)*v*w, w*sqrt(1-v*v), -cos(a)*v*w)
            def leaf(u, v):
                return (x+u*du[0]+v*dv[0], y+u*du[1]+v*dv[1], z+u*du[2]+v*dv[2])
            # The leaf pipelines already rasterize both sides. Retain the
            # winding and normal of the last (depth-equal) copy.
            foliage.quad(leaf(-1, -1), leaf(1, -1), leaf(1, 1), leaf(-1, 1),
                         rectangle(0, 0, 1, 1), col, LEAF, paint.LEAVES,
                         normal=(-sin(a), -.56-v, -cos(a)))
    return m, foliage


def planter(m, t, x, y, z, r, color):
    m.cyl(x, y, z, r, r*1.03, .396, STONE, WALL, 10, paint.STONE)
    t.cyl(x, y+.389, z, 1.076*r, 1.08*r, .124, color, WALL, 10)
    t.disc(x, y+.52, z, r*.938, "#455234", WALL, 10, flat=True)
    for i, (a, _) in enumerate(around(10)):
        xx, zz = x+sin(a)*r*.654, z+cos(a)*r*.654
        t.ball(xx, y+.651, zz, r*.322, .197, r*.321, ("#79b543", "#37825b")[i%2], WALL, 5, 3)
        if i%2==0:
            t.jewel(xx, y+.822, zz, .152, .227, ("#eb456c", "#faf1e0", "#ffb133")[i%3], WALL)


def bench(t, x, y, z, yaw):
    with local(t, x=x, y=y, z=z, yaw=yaw):
        for i in range(4):
            t.block(0, .44, -.276+i*.175, 2.236, .079, .148, "#b55b33", WALL, paint.TIMBER)
        for i in range(3):
            t.block(0, .624+i*.161, -.331-i*.033, 2.236, .124, .085, "#c77649", WALL, paint.TIMBER)
        for s in (-1, 1):
            t.block(s*.813, 0, 0, .093, .45, .559, INK, METAL)
            t.rod((s*.813, .126, -.31), (s*.813, 1.04, -.468), .053, INK, METAL)
            t.rod((s*.976, .517, .177), (s*.976, .799, .182), .039, INK, METAL)
            t.rod((s*.976, .799, .182), (s*.976, .814, -.373), .039, INK, METAL)


def fit_tree(bounds, points, x, z, angle, scale):
    """Turn a shared crown to face the free street. Keep moving foliage
    beyond the nearest wall even at the full wind displacement."""
    nearby = []
    for box in bounds:
        x0, _, z0 = box["min"]
        x1, _, z1 = box["max"]
        if max(x0-x, x-x1, z0-z, z-z1) < 4.7*scale:
            nearby.append((x0-.12, z0-.09, x1+.12, z1+.09))
    if not nearby:
        return angle, scale
    px, pz = points
    for fraction in (1, .957, .896, .821, .74, .66, .581):
        s = scale * fraction
        for offset in range(24):
            yaw = angle + offset*pi/12
            xs = x + s*(cos(yaw)*px + sin(yaw)*pz)
            zs = z + s*(cos(yaw)*pz - sin(yaw)*px)
            if not any(((xs > x0) & (xs < x1) & (zs > z0) & (zs < z1)).any()
                       for x0, z0, x1, z1 in nearby):
                return yaw, s
    raise ValueError(f"No room for a tree at {x}, {z}")


def gardens(city):
    groups = []
    for name, blossom, seed in (("elm", False, 982), ("cherry", True, 257)):
        a, b = tree(blossom, seed)
        points = np.asarray(a.pos+b.pos, dtype=np.float32)[:,(0,2)].T
        groups.append((city.store(name, a), city.store(name+"_leaves", b), points))
    rng = Random(231)
    for side in (-1, 1):
        m, t = Mesh(), Mesh()
        row = [
            (8.64, 6.72, 0, 1.14, side>0), (16.88, 7.23, 0, .91, side<0),
            (25.18, 7.31, 0, 1.12, False), (38.46, 6.47, 0, 1.23, True),
            (7.792, -16.13, 0, .95, side<0), (16.13, -16.23, 0, 1.09, False),
            (23.17, -15.61, 0, .92, True), (33.92, -15.393, 0, 1.21, False),
            (12.768, -35.382, 4, 1.16, True), (12.43, -49.31, 4, 1.472, side<0),
            (15.54, -56.57, 4, 1.15, side>0),
            (9.368, 29.098, 0, .93, side<0), (16.61, 29.05, 0, 1.1, False),
            (25.24, 29.52, 0, 1.24, True), (38.22, 32.712, 0, 1.239, False),
            (10.02, 39.414, 0, 1.21, False), (9.843, 48.415 if side>0 else 51.493, 0, .99, True),
            (9.92, 59.177, 0, .82, False), (10.09, 72.057, 0, .91, False),
            (10.03, 80.79, 0, 1.14, side>0), (23.34, 37.641, 0, 1.141, False),
            (34.17, 47.712, 0, .95, False), (35.32, 75.14, 0, .963, True),
        ]
        for px, z, y, s, blossom in row:
            x, angle = px*side, rng.random()*tau
            a, b, points = groups[int(blossom)]
            angle, crown = fit_tree(city.rooms.shade, points, x, z, angle, s)
            city.place(a, SOLID, x, y+.11, z, angle, crown)
            city.place(b, DECOR, x, y+.11, z, angle, crown)
            planter(m, t, x, y, z, .941*s, BONE if z<26 else ALLOY)
            city.obstacle(x, z, s*1.64, s*1.64, 2.54, y=y)
        for px, y, z, yaw in ((12.64, 0, 8.53, pi), (21.34, 0, 8.53, pi), (26.893, 0, -16.716, 0),
                              (13.745, 0, 27.662, 0), (28.877, 0, 27.662, 0),
                              (13, 4, -52.661, -side*pi/2), (9.446, 0, 46.059 if side>0 else 48.952, -side*pi/2)):
            x = px*side
            bench(t, x, y, z, yaw)
            w, d = (2.31, .75) if abs(cos(yaw))>.5 else (.75, 2.31)
            city.obstacle(x, z, w, d, 1.42, y=y, low=True)
        for segment in (-1, 1):
            x = side*5.147
            with local(t, x=x, z=18+4.38*segment, yaw=-side*pi/2):
                flower_box(t, 0, .662, .04, 1.991)
        city.batches("gardens_"+("east" if side==1 else "west"), m, t)


def tiled_row(city, t, size, depth, h, style, tall=False):
    """Outer rows retain their high silhouettes, with a walkable ground floor."""
    kind = (TOWERS if tall else HOMES)[style%6]
    p = city.rooms.add(t, size, depth, h, kind, simple=True)
    with local(t, z=depth/2):
        city.frontages.append((tall, (style//2)%3, size, t.frame))
    for side, (a, _) in enumerate(around(4)):
        w, d = (size, depth) if side%2==0 else (depth, size)
        with local(t, yaw=a):
            if side == 0:
                sill = 4.04 if tall else 3.32
                for x, fw in openings(w, p.x, p.span):
                    t.face(x, 0, d*.5, fw, sill, ALLOY if tall else RENDERS[style%6], WALL, paint.LIME)
                    if tall:
                        t.panel("office" if style%3==0 else "stores", x, .214, d*.5+.062, fw-.32, 2.91)
                    else:
                        t.panel(("lattice", "sea", "shutter")[style%3], x, .59, d*.5+.061, fw*.666, 1.99)
                        t.face(x, .456, d*.5+.068, fw*.74, .148, "#78504c")
                t.face(0, p.lintel, d*.5, p.span, sill-p.lintel, ALLOY if tall else RENDERS[style%6])
                if tall:
                    t.panel("sign_"+kind, 0, 3.24, d*.5+.172, min(5.1,w*.49), .684, mat=NEON)
                    t.face(0, 3.98, d*.5+.03, w, .102, "#7dceff", NEON)
                else:
                    t.face(0, 3.07, d*.5+.037, w, .19, "#633d38")
                    t.face(0, 3.222, d*.5+.038, w, .083, GOLD)
            else:
                sill = 0
                if tall:
                    ink = ("#1c274c", "#223959", "#20203c")[style%3]
                    light = ("#3bd5eb", "#fd69b3", "#f7b76b", "#8393fd")[style%4]
                    t.face(0, .07, d*.5+.031, w, .46, ink)
                    t.face(0, .423, d*.5+.045, w, .058, light, NEON)
                    t.face(0, 3.71, d*.5+.031, w, .33, ink)
                    if side%2:
                        # Art cases on the cross streets, below the curtain wall.
                        i = (style + side)%8
                        art = ("vista", "racer", "ocean", "flight", "wave", "prism", "sunrise", "comet")[i]
                        with local(t, x=w*.118, z=d*.5):
                            t.face(0, .782, .075, 2.98, 2.58, ink)
                            t.panel(art, 0, .893, .091, 2.721, 2.344, mat=NEON)
                            t.face(-1.503, .894, .091, .102, 2.328, light, LAMP)
                            t.pool(0, 1, 3.81, (.129, .358, .53))
                else:
                    t.face(0, 0, d*.5+.023, w, .434, "#866152", WALL, paint.STONE)
                    t.face(0, 3.057, d*.5+.019, w, .173, "#652e33")
            if tall:
                rows = max(1, round((h-sill)/19.4))
                step = (h-sill)/rows
                for j in range(rows):
                    t.panel(f"tower{style%8}", 0, sill+j*step, d*.5, w, step)
            else:
                t.panel(f"row{style%8}", 0, sill, d*.5, w, h-sill)
    if tall:
        t.block(0, h, 0, size+.25, .776, depth+.25, ALLOY)
        if style%3:
            t.block(.148, h+.665, -.23, size*.67, 2.63, depth*.69, "#8593b1")
            if style%2:
                t.cyl(0, h+2.874, 0, .24, .117, 4.417, ALLOY, METAL, 4)
                t.jewel(0, h+7.299, 0, .24, .441, "#ff4d79", ARC)
        accent = ("#52cee9", "#6f7bff", "#ff7357", "#eb4dd9")[style%4]
        if style%3!=1:
            t.block(0, h+.27, 0, size+.324, .19, depth+.324, accent, ARC)
        if style%2:
            for x in (-size*.5, size*.5):
                for z in (-depth*.5, depth*.5):
                    t.block(x, 0, z, .322, h, .34, "#878fa7")
        else:
            for j in range(1, round(h/12)):
                # A hollow cornice leaves occupied floors and the rear view clear.
                for side in (-1, 1):
                    t.block(side*(size*.5+.055), j*11, 0, .13, .43, depth+.281, "#adb6cb")
                t.block(0, j*11, depth*.5+.066, size+.24, .43, .146, "#adb6cb")
    else:
        pitched(t, size, depth, h, size*.397, SLATES[style%6], RENDERS[style%6],
                hip=size*.277 if style%4==0 else 0, detail=False)
        if style%4:
            for si in (-1, 1):
                with local(t, z=si*(depth*.5+.062), yaw=pi if si<0 else 0):
                    t.panel("port", 0, h+.16, .017, min(1.7, size*.22), size*.184)
                    t.face(0, h-.237, .089, size+.255, .268, "#803333")
        if style%2==0:
            t.block(size*.25, h, -.87, .759, size*.34, .746, "#9d6358")


def hillside(city, t, s, rng):
    """The high road has flat landings in front of every row. The palace
    wings sit on the lower court, below the retaining wall to either side."""
    def grade(x0, x1, z0, z1, y0, y1):
        xa, xb = sorted((s*x0, s*x1))
        city.grade(xa, xb, z0, z1, y0, y1)
        t.path(xa, xb, z0, z1, y0, "#dbcebd", ROAD, paint.ROAD, .29, y1)
        if y0 != y1:
            for i in range(10):
                z = z0+(z1-z0)*i/10
                y = y0+(y1-y0)*i/10
                t.path(xa, xb, z, z+.061, y+.014, "#927e79", y1=y+.014+(y1-y0)*.061/(z1-z0))

    grade(48, 173, -18, 10, 0, 0)
    grade(48, 173, -42.28, -18, 4, 4)
    grade(48, 61, -110, -42.28, 4, 4)
    t.block(s*110.5, -.43, -18.17, 125, 4.98, .42, STONE, WALL, paint.STONE)
    t.block(s*110.5, 4.48, -18.17, 125, .147, .52, BONE)
    city.obstacle(s*110.5, -18.14, 125, .56, 5.13)
    for x in range(50, 173, 6):
        t.block(x*s, 0, -17.91, .363, 4.59, .39, BONE)
        t.panel("relief", x*s + s*2.7, 1.13, -17.946, 1.984, 1.99)
    terrace = []
    for j in range(15):
        z = (3.4, -9.49, -25.42)[j] if j < 3 else -38.5-(j-3)*12.8
        y = 0 if j < 2 else 4+max(0, j-3)*1.61
        if j >= 4:
            grade(61, 173, z+5.88, z+9.02, y, y-1.61)
            grade(61, 173, z-3.78, z+5.88, y, y)
            t.block(61*s, -.13, z+2.62, .35, y+.72, 12.8, STONE, WALL, paint.STONE)
            t.block(61*s, y+.59, z+2.62, .52, .12, 12.8, BONE)
        for k in range(9):
            x = (55.51+k*13.566 if j<4 else 67.71+k*12.291)+rng.uniform(-.476, .43)
            w, d = rng.uniform(7.21, 9.69), rng.uniform(6.718, 7.24)
            if j in (2, 3):
                terrace.append(z-d/2 if j==2 else z+d/2)
            h, st = rng.uniform(7.12, 15.26), rng.randrange(48)
            with local(t, x=s*x, y=y, z=z, yaw=pi if j==2 else 0):
                tiled_row(city, t, w, d, h, st)
                if j == 4+k and k<8:
                    cupola(t, h, k)
            # Paving bands frame the narrower walking streets.
            if j != 2:
                t.path(x*s-w*.49, x*s+w*.49, z+d/2+.24, z+d/2+.407, y+.012, "#ad886e")
    # Draped lantern strings span the two face-to-face rows on Crown Terrace.
    colors = ("#ef4352", "#4683c9", "#fcbd46", "#7fb962")
    for k in range(9):
        x = s*(55.51+k*13.566)+(1.68 if k%2 else -1.68)
        def cord(q):
            return (x+.118*sin(pi*q), 8.92-.876*sin(pi*q), -29.09-5.785*q)
        for face, direction in ((terrace[k], -1), (terrace[k+9], 1)):
            t.block(x, 8.821, face+.227*direction, .161, .144, .454, "#64362f")
        for j in range(9):
            a, b = cord(j/9), cord((j+1)/9)
            t.rod(a, b, .021, INK, WALL, 3)
            if j%2:
                t.jewel(a[0], a[1]-.163, a[2], .119, .34, "#ffd478", LAMP, 5)
            else:
                p, q = cord((j+.067)/9), cord((j+.933)/9)
                m = cord((j+.5)/9)
                low = (m[0]+.13, m[1]-.516, m[2])
                col = colors[(j//2+k)%4]
                for order in ((p, low, q), (p, q, low)):
                    t.tri(*order, ((0, 0), (.5, 1), (1, 0)), (col,)*3)
        t.pool(x, -32, 4.19, (.47, .257, .066))
    for j in range(6):
        with local(t, x=s*(5.34+9.766*j), y=4, z=-101):
            tiled_row(city, t, 8.53, 7.82, rng.uniform(8.311, 15.18), 6+j)
    # Continuous retaining walls protect the height changes and rim.
    city.obstacle(s*61, -113.9, .51, 142.5, 24)
    for x, z, w, d, h in ((s*173, -87, .43, 194, 23), (s*117, -183.06, 112.4, .45, 22.67),
                           (s*30.5, -110, 61, .45, 4.98)):
        city.obstacle(x, z, w, d, h)
        if d<1:
            t.block(x, -1, z, w, h+1, d, STONE, WALL, paint.STONE)
            t.block(x, h, z, w, .14, .58, BONE)
    for j, (front, back, y) in enumerate(((10, -18, 0), (-18, -42.28, 4))):
        t.block(s*173, -1, (front+back)*.5, .45, y+1.88, front-back, STONE, WALL, paint.STONE)
    for j in range(11):
        t.block(s*173, -1, -48.68-j*12.8, .45, 7.55+j*1.61, 12.8, STONE, WALL, paint.STONE)


def cupola(t, y, j):
    h = y + 6 + (j%3)*3.419
    t.cyl(0, y, 0, 3.04, 2.832, h-y, STONE, WALL, 8, paint.STONE)
    t.cyl(0, h, 0, 3.543, .114, 11.77, SLATES[j%6], ROOF, 8, paint.ROOF)
    t.jewel(0, h+11.669, 0, .42, 1.53, GOLD)
    t.cyl(0, h-.53, 0, 3.17, 3.19, .517, "#d29e63", WALL, 8)
    for a, _ in around(8, pi/8, tau+pi/8):
        with local(t, yaw=a):
            t.panel("lancet", 0, h-4.794, 2.699, 1.316, 3.71)


def background(city):
    rng = Random(922)
    blocks = (36.77, 54.09, 78.39, 95.92, 113.45, 130.98, 148.51, 166.04, 183.57)
    for s in (-1, 1):
        name = "east" if s==1 else "west"
        m = Mesh()
        hillside(city, m, s, rng)
        city.batch("old_hills_"+name, m, DECOR)
        m = Mesh()
        for j, z in enumerate(blocks):
            for k in range(7):
                x = 63.18+k*16.72+rng.uniform(-.76, .76)
                h = rng.uniform(21, 54)+k*4.47
                if k==0 and j==0:
                    h = 22
                with local(m, x=x*s, z=z+rng.uniform(-.41, .41), yaw=pi if j%2==0 else 0):
                    tiled_row(city, m, rng.uniform(10.71, 13.78), rng.uniform(10.99, 13.636), h,
                              rng.randrange(48), True)
        for x in (55.16, 71.53, 88.25, 104.97, 121.69, 138.41, 155.13):
            m.path(x*s-.734, x*s+.734, 26, 199, .007, "#777990", ROAD, paint.STONE)
            m.path(x*s-.679, x*s-.615, 26, 199, .014, "#ffe18d", ROAD)
            m.path(x*s+.615, x*s+.679, 26, 199, .014, "#ffe18d", ROAD)
        city.obstacle(s*173, 113, .6, 174, 2.11)
        m.block(s*173, 0, 113, .6, 1.39, 174, ALLOY, WALL, paint.STONE)
        m.block(s*173, 1.39, 113, .6, .076, 174, "#63a1e2", NEON)
        city.batch("business_"+name, m, DECOR)
    city.obstacle(0, 199.8, 346, .59, 2.11)
    m = Mesh()
    m.block(0, 0, 199.8, 346, 1.39, .59, ALLOY, WALL, paint.STONE)
    for j, z in enumerate(blocks[4:]):
        for i in range(-3, 4):
            if not j and not i:
                continue
            x = i*15.46 if j else (2+i*14.34 if i>0 else -3+i*14.34)
            h = rng.uniform(16.793, 51.441) + j*7.66
            if abs(x)<15:
                h *= .72
            with local(m, x=x, z=z, yaw=pi if j%2==0 else 0):
                tiled_row(city, m, rng.uniform(10.71, 12.37), rng.uniform(10.61, 13.18),
                          h, rng.randrange(31), True)
    for z in (45.43, 87.155, 104.69, 122.21, 139.75, 157.28, 174.8, 192.3):
        for s in (-1, 1):
            a, b = sorted((s*(55 if z<106 else 0), s*172.7))
            m.path(a, b, z-.91, z+.91, .011, "#626980", ROAD, paint.LIME)
            m.path(a, b, z+.79, z+.849, .017, "#f7e499")
    city.batch("southbank", m, DECOR)


def mountains(city):
    """Three receding alpine ridges, with broken snow, rock and foothills."""
    m = Mesh()
    rng = Random(938)
    m.path(-414, 414, -414, 414, -4.13, "#5e7d77", LAND)
    for s in (-1, 1):
        m.block(s*169, -4.21, -98, 88, 4.12, 216, "#527c66", LAND)
        m.block(s*169, -4.21, 129, 88, 4.12, 206, "#626b7f", LAND)
    # A single AABB for the entire horizon always passes the frustum test.
    # Split into sectors, retaining the original vertices and ridge profile.
    city.batch("alps", m, DECOR)
    sectors = [Mesh() for _ in range(12)]
    for k, (radius, offset, rise) in enumerate(((406, .7, 162), (359, 2.81, 123), (311, .47, 76))):
        rings = [[] for _ in range(9)]
        n = 489
        for j in range(n):
            a = tau*j/n
            f = .575 + .191*sin(a*7+offset)+.16*cos(a*14.0+offset)+.09*sin(27*a) + .035*sin(61*a)
            # Keep the central palace silhouette clear.
            f *= 1-.64*max(0, cos(a))**18
            h = rise*f+rng.uniform(-.049, .043)*rise
            r = radius+rng.uniform(-4, 4) - 78*max(0, cos(a))**12
            for i, ring in enumerate(rings):
                t = i/(len(rings)-1)
                b = a + .028*sin(17*a+i*.48)
                dr = r-(1-t)*(72-13*k)+rng.uniform(-2.87, 2.87)
                y = (h+9)*t - 9 + rng.uniform(-3.71, 1.331)
                ring.append((sin(b)*dr, y, -cos(b)*dr))
        for j in range(n):
            for a, b in zip(rings, rings[1:]):
                for pts in ((a[j-1], a[j], b[j-1]), (b[j-1], a[j], b[j])):
                    base = "#a9c5e0" if pts[1][1] > 65 else "#568797"
                    sectors[j*len(sectors)//n].tri(*pts, ((0, 0), (3, 0), (1, 4)), (base,)*3, LAND)
    for i, sector in enumerate(sectors):
        city.batch(f"alps_{i:02d}", sector, DECOR)


def dirigible():
    """A ribbed envelope, suspended gondola, rudders and outriggers."""
    t = Mesh()
    for j in range(16):
        a, b = .082+2.976*j/16, .082+2.976*(j+1)/16
        for k, (p, q) in enumerate(around(16)):
            def shell(u, v):
                return (-8.74*cos(u), 3.21*sin(u)*cos(v), 3.21*sin(u)*sin(v))
            t.quad(shell(a, p), shell(b, p), shell(b, q), shell(a, q), rectangle(0, 0, 1, 1),
                   "#ffefd1" if (k//2)%2==0 else "#ca4052", WALL, paint.LIME,
                   normal=(-.421*cos(a), cos(p), sin(p)))
            if j in (2, 5, 10, 13):
                t.rod(shell(a, p), shell(a, q), .092, GOLD, METAL, 4)
    t.jewel(8.69, 0, 0, .38, .69, GOLD)
    t.block(.32, -5.15, 0, 6.37, 1.21, 2.162, "#8c4937", WALL, paint.TIMBER)
    t.block(.32, -4.13, 0, 6.68, .253, 2.29, GOLD)
    t.ball(.27, -5.261, 0, 3.211, .64, 1.063, NAVY, WALL, 10, 4)
    for s in (-1, 1):
        for x in (-2.32, 2.49):
            t.rod((x, -4, s), (x*1.72, -.15, 2.841*s), .037, INK, METAL, 4)
        with local(t, z=1.094*s, yaw=pi if s<0 else 0):
            for x in range(-2, 3):
                t.disc(x, -4.616, 0, .32, "#fbdd93", LAMP, 8)
        t.tri((-6, 0, 0), (-9.898, 3.663*s, 0), (-9.97, 0, 0),
              ((0, 0), (1, 1), (0, 1)), (NAVY,)*3)
        t.tri((-6, 0, 0), (-9.61, 0, 4.52*s), (-9.62, 0, 0),
              ((0, 0), (1, 1), (0, 1)), (GOLD,)*3)
        t.rod((-2.41, -4.721, 0), (-3.81, -4.94, s*2.813), .146, BRONZE)
        t.ball(-3.78, -4.96, 2.8*s, 1.421, .456, .477, NAVY, WALL)
        t.jewel(-5.11, -4.96, 2.8*s, .254, .82, "#7caaff", ARC)
    return t


def skyline(city):
    mountains(city)
    background(city)
    frontages(city, city.frontages)
    aircraft = city.store("courier", dirigible())
    for x, y, z, angle, scale in ((-31, 31.7, -46.6, -.33, .71),
                                   (59, 39.4, -93, .632, .86), (-53, 24.7, 18.5, 1.1, .52)):
        city.place(aircraft, DECOR | ZA_INST_AIRSHIP, x, y, z, angle, scale)
