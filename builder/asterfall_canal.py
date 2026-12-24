"""Starwater Canal and its three masonry bridges."""
from math import cos, sin, pi

import asterfall_materials as paint
from asterfall_mesh import (
    Mesh, local, around, rectangle, SOLID, DECOR, GOLD, BRONZE, INK, SLATE, WOOD,
    BONE, NAVY, STONE, SEA, WALL, ROAD, METAL, FACADE, LAMP, WATER,
)
from za_export import ZA_INST_WATER


def arch(m, trim, r, spring, rise, height, depth, width, segments=20, stone=STONE, cut=BONE):
    """Build the spandrel between two piers, including the vaulted soffit.

    The spring line is local Y=spring, the front is at Z=0. Both sides
    are finished, so the opening also works over walkable passages.
    """
    for i, (a, b) in enumerate(around(segments, 0, pi)):
        xa, xb = r*cos(a), r*cos(b)
        ya, yb = spring+rise*sin(a), spring+rise*sin(b)
        m.quad((xa, ya, 0), (xb, yb, 0), (xb, yb, -depth), (xa, ya, -depth),
               rectangle(i*.3, 0, (i+1)*.3, depth*.3), "#bfae9e", WALL, paint.STONE)
        for z, sign in ((0, 1), (-depth, -1)):
            uv = ((xa*.29, -ya*.29), (xb*.29, -yb*.29),
                  (xb*.29, -height*.29), (xa*.29, -height*.29))
            m.quad((xa, ya, z), (xb, yb, z), (xb, height, z), (xa, height, z), uv,
                   stone, WALL, paint.STONE, normal=(0, 0, sign))
            k = 1.26 if abs(i-(segments-1)*.5)<.51 else 1
            da = .017/segments
            def tile(t, w):
                return ((r+w)*cos(t), spring+(rise+w)*sin(t), z+.045*sign*k)
            trim.quad(tile(a+da, 0), tile(b-da, 0), tile(b-da, k*width), tile(a+da, k*width),
                      rectangle(0, 0, .35, .35), cut if i%2 else "#e5d4ba", normal=(0, 0, sign))


def lantern(m, x, y, z, size=1, pole=True):
    """Flared hexagonal glass, copper roof, crown and ferrules."""
    s = size
    m.pool(x, z, (5.24 if pole else 3.28)*s, (.75, .36, .086))
    with local(m, x=x, y=y, z=z):
        if pole:
            m.cyl(0, 0, 0, .22*s, .11*s, .36*s, INK, METAL, 8)
            m.cyl(0, .3*s, 0, .09*s, .058*s, 2.26*s, "#253550", METAL, 8, cap=False)
            for h in (.33, 1.68, 2.1, 2.36):
                m.cyl(0, h*s, 0, .119*s, .097*s, .09*s, GOLD, METAL, 8)
            m.cyl(0, 2.38*s, 0, .075*s, .22*s, .21*s, INK, METAL, 8)
        h = 2.57*s if pole else 0
        m.cyl(0, h, 0, .2*s, .263*s, .51*s, "#fff199", LAMP, 6)
        for a, _ in around(6):
            m.rod((.202*s*sin(a), h, .202*s*cos(a)), (.27*s*sin(a), h+.52*s, .27*s*cos(a)),
                  .022*s, BRONZE, METAL, 4)
        m.cyl(0, h+.5*s, 0, .337*s, .34*s, .05*s, GOLD, METAL, 6)
        m.cyl(0, h+.55*s, 0, .34*s, .03*s, .25*s, "#273957", METAL, 6)
        m.jewel(0, h+.82*s, 0, .085*s, .33*s, GOLD)


def pennon(m, x, y, z, col, length=2.3, w=1.03, yaw=0):
    """Embossed, pleated and pointed heraldic banner with a weighted hem."""
    with local(m, x=x, y=y, z=z, yaw=yaw):
        m.rod((-w*.62, 0, 0), (w*.62, 0, 0), .038, GOLD, METAL)
        for sign in (-1, 1):
            m.jewel(w*.637*sign, 0, 0, .073, .16, GOLD)
        tex, (u, v, s, t) = paint.panel(col)
        def point(i, j):
            f = i/12
            g = j/4
            return ((f-.5)*w+.035*sin(6*g)*g,
                    -length*g*(1-.19*g**3*abs(f-.5)*2),
                    .051*sin(6*pi*f)*(.9+.13*g)+g*.105*sin(g*5.7+f*.4))
        for i in range(12):
            for j in range(4):
                uv = rectangle(u+(s-u)*i/12, v+(t-v)*j/4, u+(s-u)*(i+1)/12, v+(t-v)*(j+1)/4)
                m.quad(point(i, j+1), point(i+1, j+1), point(i+1, j), point(i, j),
                       uv, "#ffffff", FACADE, tex, doublesided=True)


def mosaic(m, x, y, z, r):
    m.disc(x, y, z, r, "#c8bbb2", ROAD, 48, flat=True)
    for k, w, color in ((1, .035, SLATE), (.95, .021, GOLD), (.87, .026, SEA),
                        (.84, .012, BONE), (.50, .031, NAVY), (.22, .06, GOLD)):
        m.band(x, y+.002, z, r*k, r*w, color, ROAD, 48, flat=True)
    for i, (a, b) in enumerate(around(16)):
        def p(t, f):
            return (x+cos(t)*f*r, y+.004, z+sin(t)*f*r)
        c = p(a, .82 if i%2 == 0 else .58)
        for sign in (1, -1):
            color = (NAVY if sign==1 else SEA) if i%2==0 else (BRONZE if sign==1 else GOLD)
            m.tri(p(a, 0), p(a+(b-a)*sign*.5, .28), c,
                  ((0, 0), (.1, 0), (1, 1)), (color,)*3, ROAD, normal=(0, 1, 0))
    m.disc(x, y+.007, z, r*.134, GOLD, ROAD, 16, flat=True)


def bridge(city, x, half, royal):
    m, t = Mesh(), Mesh()
    with local(m, t, x=x, z=18, yaw=pi*.5):
        with local(m, t, z=half):
            arch(m, t, 7.6, -1.98, 1.57, -.025, half*2, .276,
                 24, "#aca2a7", "#cfc1ad")
        for a in (-7.81, 7.81):
            m.block(a, -2.35, 0, .42, 2.32, half*2, STONE, WALL, paint.STONE)
        m.path(-8, 8, -half, half, 0, "#e4d3bb", ROAD, paint.ROAD, .281)
        for sign in (-1, 1):
            z = (half-.24)*sign
            t.path(-8, 8, max(-half, z-.93), min(half, z+.93), .009, "#cebeaa", ROAD, paint.STONE, .27)
            for gap, w, color in ((1.22, .11, SLATE), (1.07, .08, GOLD), (.93, .04, BONE)):
                t.path(-8, 8, z-gap*sign-w, z-gap*sign+w, .013, color)
            m.block(0, 0, z, 16, .26, .55, "#b8a9a0", WALL, paint.STONE)
            m.block(0, .78, z, 16, .14, .427, STONE)
            t.block(0, .91, z, 16, .071, .47, BONE)
            for j in range(-20, 21):
                u = .4*j
                if j%5:
                    t.cyl(u, .26, z, .093, .052, .26, STONE, WALL, 6, cap=False)
                    t.cyl(u, .52, z, .052, .106, .26, BONE, WALL, 6, cap=False)
                else:
                    m.block(u, 0, z, .49, 1.09, .59, "#d5c3a7", WALL, paint.STONE)
                    t.block(u, 1.07, z, .6, .125, .68, BONE)
                    t.block(u, .91, z, .54, .08, .641, BRONZE, METAL)
                    if abs(j)==20 or (j==0 and royal):
                        lantern(t, u, 1.19, z, 1.01 if royal else .81)
                    else:
                        t.cyl(u, 1.2, z, .15, .12, .09, SLATE, WALL, 6)
                        t.jewel(u, 1.37, z, .142, .35, GOLD, METAL, 6)
            city.obstacle(x+z, 18, .52, 16.4, 2, railing=True)
    if royal:
        mosaic(t, x, .011, 18, 2.15)
        for side in (-1, 1):
            bx = x+side*(half-.24)
            t.cyl(bx, 1.1, 10.86, .068, .04, 5.62, INK, METAL)
            t.jewel(bx, 6.81, 10.86, .142, .58, GOLD)
            t.rod((bx, 6.34, 10.86), (bx-1.6*side, 6.34, 10.86), .036, GOLD)
            pennon(t, bx-.845*side, 6.34, 10.86, "blue", 2.69, 1.23)
    city.batches("bridge_"+("main" if royal else "east" if x>0 else "west"), m, t)


def skiff():
    m = Mesh()
    stations = [(-3.1, .023, .98), (-2.4, .61, .65), (-1, .87, .56),
                (1, .87, .56), (2.37, .56, .71), (3.3, .025, 1.31)]
    for (x0, r0, h0), (x1, r1, h1) in zip(stations, stations[1:]):
        m.path(x0, x1, -min(r0, r1), min(r0, r1), .255, "#965843", WALL, paint.TIMBER)
        for side in (-1, 1):
            for h, top, col in ((0, .66, "#713632"), (.66, .93, SEA), (.93, 1, GOLD)):
                def corner(x, r, a, k):
                    return (x, -.12 + k*(a+.12), side*r*(.61+.39*k))
                pts = (corner(x0, r0, h0, h), corner(x1, r1, h1, h),
                       corner(x1, r1, h1, top), corner(x0, r0, h0, top))
                m.quad(*pts, rectangle(0, 0, 1, .4), col, doublesided=True)
    for x in (-1.49, .88):
        m.block(x, .41, 0, .39, .09, 1.49, "#e29c5f", WALL, paint.TIMBER)
    for x in (-1.54, 1):
        for z in (-.68, .68):
            m.cyl(x, .5, z, .045, .046, 1.4, WOOD, WALL, 5)
    for j in range(10):
        for side in (-1, 1):
            x = -1.835+.31*j
            m.quad((x, 1.87, side*.97), (x+.31, 1.87, side*.97), (x+.31, 2.26, 0), (x, 2.26, 0),
                   rectangle(0, 0, 1, 1), "#c7353f" if j%2 else BONE, doublesided=True)
    m.rod((-2.5, .61, 1.28), (-1, .73, -.39), .041, WOOD, WALL)
    return m


def waterfront(city):
    water, m, trim = Mesh(), Mesh(), Mesh()
    for x in range(-218, 218, 2):
        for z in range(10, 26, 2):
            water.path(x, x+2, z, z+2, -1.52, "#61c2d7", WATER)
    city.batch("starwater", water, ZA_INST_WATER | DECOR)
    for x in (-34, 0, 34):
        bridge(city, x, 5.84 if not x else 3.8, x==0)
    for bank, sign in ((10, 1), (26, -1)):
        m.block(0, -3.4, bank-.39*sign, 348, 3.36, .78, "#8c7e85", WALL, paint.STONE)
        for x0, x1 in ((-173, -37.8), (-30.2, -5.84), (5.84, 30.2), (37.8, 173)):
            x, w = (x0+x1)/2, x1-x0
            z = bank-.163*sign
            m.block(x, -.1, z, w, .4, .43, STONE, WALL, paint.STONE)
            m.block(x, .267, z, w, .081, .476, BONE)
            city.obstacle(x, z, w+.1, .486, 2, railing=True)
            if abs(x) > 40:
                continue
            trim.block(x, .91, z, w, .067, .099, INK, METAL)
            trim.block(x, .719, z, w, .04, .068, BRONZE, METAL)
            for i in range(61):
                cx = x0+i*w/60
                if i%10:
                    trim.cyl(cx, .33, z, .027, .027, .617, INK, METAL, 4)
                else:
                    trim.block(cx, .31, z, .341, .694, .398, STONE)
                    trim.block(cx, 1, z, .39, .079, .44, BONE)
                    if i%30==10:
                        lantern(trim, cx, 1.08, z, .86)
                    else:
                        trim.jewel(cx, 1.146, z, .081, .23, GOLD)
    city.batches("embankments", m, trim)
    boat = city.store("skiff", skiff())
    for x, z, yaw in ((-18, 14, -.34), (11.4, 20, .31), (22, 13, -.09), (-47, 21, .22)):
        city.place(boat, SOLID, x, -1.57, z, yaw)
