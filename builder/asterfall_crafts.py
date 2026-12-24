"""Small-scale construction of the roofline, shop bays and public spaces."""
from math import cos, sin, tau, pi
from random import Random

import asterfall_materials as paint
from asterfall_mesh import (
    Mesh, local, around, rectangle, DECOR, GOLD, BRONZE, INK,
    WOOD, BONE, METAL, WALL, ROOF,
)
from asterfall_canal import lantern, pennon


def dormer(t, x, height, depth, peak, color):
    """Small roof bay whose inner edge disappears into the parent slope."""
    with local(t, x=x, y=height+.43, z=-.257):
        t.block(0, -.16, -depth*.5, 1.53, 1.5, depth, "#f9d9a8")
        t.tri((-.765, 1.32, 0), (.765, 1.32, 0), (0, peak, 0),
              ((0, 0), (1, 0), (.5, 1)), (BONE,)*3)
        t.panel("dormer", 0, -.029, .042, 1.178, 1.261)
        t.block(0, -.179, .059, 1.747, .149, .291, WOOD)
        for side in (-1, 1):
            t.block(.7*side, -.128, 0, .118, 1.506, .14, WOOD)
            t.quad((side*.951, 1.224, .198), (side*.951, 1.224, -depth),
                   (0, peak, -depth), (0, peak, .198),
                   rectangle(0, 0, .89, .62), color, ROOF, paint.ROOF,
                   normal=(side, .938, 0))
            t.rod((side*.951, 1.224, .213), (0, peak, .213), .067, BRONZE, WALL)
        t.jewel(0, peak+.054, .183, .091, .418, GOLD)


def tendrils(t, x, y, z, width, seed):
    """Mixed ivy strands curling below a lintel."""
    rng = Random(seed+187)
    for k in range(7):
        dx = x+width*(k/6-.5)
        for j in range(rng.randint(3, 10)):
            px, py = dx+sin(j*3+k)*.069, y-.108*j
            col = rng.choice(("#839922", "#328263", "#456932", "#99b443"))
            s = rng.uniform(.071, .122)
            t.quad((px, py-s*1.7, z), (px+s, py, z+.058), (px, py+s*.62, z-.03),
                   (px-s, py, z+.042), rectangle(0, 0, 1, 1), col, WALL, normal=(0, 0, 1))
            if rng.randrange(7)==2:
                t.jewel(px, py, z+.07, .062, .135, "#ff6774", WALL)


def balcony(t, width, wood, paint_color, style):
    """Cantilevered balcony with diagonal corbels and turned rails."""
    h, reach = 4.09, .921
    t.block(0, h-.178, reach*.5, width+.24, .216, reach+.184, wood, WALL, paint.TIMBER)
    t.block(0, h-.056, reach+.058, width+.259, .125, .171, "#b56c47")
    t.block(0, h+.799, reach+.018, width, .112, .133, wood)
    t.block(0, h+.207, reach+.018, width, .074, .108, wood)
    for s in (-1, 1):
        x = s*(width*.5-.064)
        t.block(x, h-.085, reach, .166, 1.034, .155, wood)
        t.block(x, h+.799, reach/2, .133, .118, reach, wood)
        t.jewel(x, h+.991, reach, .104, .331, GOLD)
        t.rod((x, h-.91, 0), (x, h-.103, reach-.061), .102, wood, WALL, 4)
    for j in range(1, 15):
        x = (j/15-.5)*width
        t.block(x, h+.039, reach, .063, .779, .068, wood)
    if style%3:
        t.block(width*.13, h+.262, reach+.173, width*.585, .231, .281, paint_color)
        t.panel("garden", width*.13, h+.487, reach+.301, width*.571, .352)
        tendrils(t, width*.13, h+.464, reach+.326, width*.557, style)
    else:
        pennon(t, 0, h+.823, reach+.173, "crest", 1.51, 1.082)


def lantern_hook(t, x, y):
    t.block(x, y-.249, .112, .174, .52, .181, WOOD)
    t.rod((x, y+.197, 0), (x, y+.197, .781), .038, INK)
    t.rod((x, y-.16, 0), (x, y+.197, .592), .026, BRONZE)
    t.rod((x, y+.198, .691), (x, y-.09, .691), .022, INK)
    lantern(t, x, y-.647, .691, .713, False)


def loggia(city):
    """Covered footbridges above the two narrow service streets."""
    m, t = Mesh(), Mesh()
    for side in (-1, 1):
        # Meet the two finished wall surfaces at 19.06 and 22.52.
        x = side*20.79
        z = -4.17 if side==1 else 1.39
        with local(m, t, x=x, z=z):
            m.block(0, 4.006, 0, 3.612, .328, 2.92, "#683734", WALL, paint.TIMBER)
            m.block(0, 6.916, 0, 3.612, .277, 3.46, WOOD, WALL, paint.TIMBER)
            for s in (-1, 1):
                t.quad((-1.839, 7.041, 1.947*s), (1.839, 7.041, 1.947*s), (1.839, 8.361, 0),
                       (-1.839, 8.361, 0), rectangle(0, 0, 1.687, .924),
                       "#2e7088" if side==1 else "#a63748", ROOF, paint.ROOF, normal=(0, 1, s))
                with local(t, z=1.417*s, yaw=pi if s<0 else 0):
                    t.block(0, 4.339, 0, 3.6, .653, .16, "#fcdea9", WALL, paint.LIME)
                    t.block(0, 4.969, .016, 3.612, .157, .274, WOOD)
                    for i in range(-1, 2):
                        t.block(1.061*i, 4.212, .036, .168, 2.797, .184, WOOD)
                        for sign in (-1, 1):
                            t.rod((1.061*i, 6.375, .02), (1.061*i+sign*.487, 6.96, .02), .073, WOOD, WALL, 5)
                    tendrils(t, -.451, 4.613, .164, 1.724, side)
                    lantern_hook(t, .907, 4.156)
    city.batches("loggias", m, t)


def cart(t, x, z, angle):
    """Two-wheeled flower cart with an iron tyre and hand rails."""
    with local(t, x=x, z=z, yaw=angle):
        t.block(0, .721, 0, 2.109, .141, 1.126, "#8c462e", WALL, paint.TIMBER)
        for s in (-1, 1):
            t.block(0, .862, s*.546, 2.104, .302, .087, "#d08746", WALL, paint.TIMBER)
            t.block(s*1, .843, 0, .112, .33, 1.08, WOOD)
            t.rod((.471, .721, s*.351), (2.224, .968, s*.42), .053, WOOD, WALL)
            with local(t, x=-.279, z=s*.692, yaw=pi if s<0 else 0):
                t.band(0, .591, 0, .588, .08, WOOD, WALL, 20, depth=.132)
                t.band(0, .591, .009, .607, .043, INK, METAL, 20, depth=.143)
                for a, _ in around(8):
                    t.rod((0, .591, -.081), (.531*cos(a), .591+.531*sin(a), -.081), .029, "#b27245", WALL)
                t.disc(0, .591, .063, .136, BRONZE, METAL, 8)
        t.rod((.77, .747, 0), (1.11, 0, 0), .049, WOOD, WALL)
        for i in range(-2, 3):
            for j in range(-1, 2):
                cx, cz = i*.384, j*.333
                h = 1.22+.087*sin(i+j)
                t.ball(cx, h, cz, .237, .246, .246, "#4e964d", WALL, 5, 3)
                for a, _ in around(4):
                    col = ("#d93750", "#ff8aa8", "#ffe185", "#f0ede9", "#da408c")[i+2]
                    t.ball(cx+.122*sin(a), h+.163, cz+.138*cos(a), .106, .107, .103, col, WALL, 5, 3)


def crafts(city):
    loggia(city)
    t = Mesh()
    for x, z in ((-6.427, 1.083), (6.351, -8.294), (-31.133, -4.61), (31.264, -4.818)):
        cart(t, x, z, pi/2)
        city.obstacle(x, z-.47, 1.51, 3.341, 1.526, low=True)
    # A scatter of petals caught against the edges of the pavers.
    rng = Random(4589)
    for _ in range(1237):
        center = rng.choice([(-8, 6), (8, 6), (6, -13), (-6, -14), (3.53, 18), (-3.81, 18)])
        x, z = rng.gauss(center[0], 1.631), rng.gauss(center[1], 2.84)
        if z < -17.9 or z > 25.78 or (10<z<26 and abs(x)>5.26):
            continue
        a, r = rng.random()*tau, rng.uniform(.023, .074)
        dx, dz = sin(a)*r, cos(a)*r
        c = rng.choice(("#f2989d", "#ffd2d4", "#cca071", "#e36c83"))
        t.quad((x-dx, .024, z+dz), (x+.41*dz, .022, z+.41*dx), (x+dx, .021, z-dz),
               (x-.409*dz, .024, z-.409*dx), rectangle(0, 0, 1, 1), c, WALL, normal=(0, 1, 0))
    city.batch("flowers", t, DECOR)
