"""Glass Quay, a second era of the city beyond the canal."""
from math import sin, cos, pi

import asterfall_materials as paint
from asterfall_mesh import (
    Mesh, local, around, DECOR, GOLD, INK, NAVY,
    LAMP, ROAD, METAL, WALL, GLASS, NEON, ARC,
)
from asterfall_rooms import RETAIL, openings, skin, belt
from za_export import ZA_INST_RAIL
from asterfall_transport import needle, transport

ICE = "#26e9ff"
LILAC = "#9961ff"
ALLOY = "#40456a"
PORCELAIN = "#e1ecff"
ASPHALT = "#566078"
HEROES = ("cafe", "metro", "pharmacy", "music", "ribbon", "night", "motel", "gate")
NEONS = ("#ffae43", ICE, "#5dff9c", "#e83285", "#c5e74e", "#c739f5", "#ff5059", LILAC)


def portal(city):
    """The aperture is genuinely open, including at the player capsule height."""
    m, t = Mesh(), Mesh()
    with local(m, t, y=4.52, z=36.32):
        m.band(0, 0, .475, 6.62, .968, INK, METAL, 64, depth=.95)
        t.band(0, 0, .189, 5.59, .183, ICE, ARC, 72, depth=.378)
        t.band(0, 0, .09, 5.24, .047, LILAC, ARC, 80, depth=.18)
        t.band(0, 0, .141, 6.94, .08, "#377bff", ARC, 80, depth=.282)
        for side in (-1, 1):
            with local(t, yaw=pi if side<0 else 0):
                for rad, w, col, mat in ((6.63, .064, GOLD, METAL), (6.49, .081, ICE, ARC),
                                          (6.09, .12, "#314de4", ARC), (5.76, .12, GOLD, METAL)):
                    t.band(0, 0, .554, rad, w, col, mat, 72)
                for j, (a, b) in enumerate(around(24)):
                    k = .196 if j%3==0 else .094
                    t.band(0, 0, .687, 6.483, .469, GOLD if j%3==0 else ALLOY,
                           METAL, 4, a+.018, b-.018, k)
                    t.band(0, 0, .705, 6.32, .073, ICE if j%2==0 else LILAC, ARC, 4,
                           a+.034, b-.034)
                    t.band(0, 0, .61, 5.993, .179, ICE, ARC, 2, a-.012, a+.012)
                    if j%3==0:
                        t.jewel(6.141*cos(a), 6.141*sin(a), .721, .297, .779, ICE, ARC, 6)
                for a, _ in around(56):
                    t.band(0, 0, .229, 5.379, .207, ICE, ARC, 2, a, a+.025)
        for a, _ in around(12, -.283, pi+.283):
            r = 7.493
            t.jewel(r*cos(a), r*sin(a), 0, .229, .86, "#547dff", ARC)
            t.jewel((r+.41)*cos(a), (r+.41)*sin(a), .12, .072, .377, ICE, ARC)
        t.jewel(0, 7.61, 0, .698, 3.362, GOLD, METAL, 7)
        t.jewel(0, 7.65, .465, .476, 2.46, ICE, ARC, 7)
        for s in (-1, 1):
            x = s*5.68
            t.pool(x*.847, 0, 6.483, (.081, .65, .92))
            m.block(x, -4.63, 0, 2.12, .75, 3.09, ALLOY, METAL)
            m.cyl(x, -3.91, 0, 1.16, .69, 3.46, "#364267", METAL, 6)
            m.cyl(x, -.52, 0, .79, .29, 1.89, GOLD, METAL, 6)
            t.cyl(x, -2.936, 0, 1.087, 1.058, .149, ICE, ARC, 6)
            t.cyl(x, -2.716, 0, 1.06, 1.029, .067, LILAC, ARC, 6)
            t.jewel(x, 1.58, 0, .332, 1.41, ICE, ARC)
            city.obstacle(x, 36.32, 2.12, 3.09, 4.7)
            city.obstacle(s*4.365, 36.32, 1.25, 1.28, 1.9)
            # Tapered steel buttress with illuminated reveals.
            for f in (-1, 1):
                m.rod((s*5.88, -4.2, f*1.25), (s*6.38, -.71, f*.13), .361, GOLD, METAL, 6)
                t.rod((s*5.86, -4.2, f*1.572), (s*6.38, -.716, f*.453), .087, ICE, ARC)
    for r, w, col, mat in ((8.81, .235, INK, ROAD), (8.47, .049, ICE, ARC),
                           (7.5, .47, ALLOY, ROAD), (6.83, .137, GOLD, ROAD),
                           (4.11, .129, LILAC, ARC), (3.763, .263, INK, ROAD)):
        t.band(0, .018, 36.32, r, w, col, mat, 72, flat=True)
    t.disc(0, .016, 36.32, 2.681, "#fffef4", ROAD, 42, "dial", flat=True)
    for a, b in around(32):
        t.band(0, .024, 36.32, 7.441, .337, ICE, ARC, 3, a+.043, b-.043, flat=True)
    city.batches("gate", m, t)


def streets(city):
    m, t = Mesh(), Mesh()
    m.path(-173, 173, 26, 200, 0, "#ccd0d5", ROAD, paint.STONE, .201)
    m.path(-6.486, 6.486, 42, 89.06, .011, ASPHALT, ROAD, paint.LIME)
    m.path(-173, 173, 62.67, 69.47, .015, ASPHALT, ROAD, paint.LIME)
    for s in (-1, 1):
        for x in (6.31, 8.66, 10.317):
            for z0, z1 in ((42, 62.67), (69.47, 86.57)):
                t.path(x*s-.071, x*s+.071, z0, z1, .018,
                       "#eeeeea" if x<7 else "#868794")
        for z0, z1 in ((45.8, 59.26), (73.14, 89.23)):
            t.path(s*.14-.064, s*.14+.064, z0, z1, .027, "#ffbf46")
            for z in range(int(z0)+1, int(z1)-1, 4):
                t.path(3.11*s-.056, 3.11*s+.056, z, z+1.98, .023, "#f7f1e4")
        for z in (29.53, 41.06, 56.76, 80.16):
            t.path(min(7*s, 48*s), max(7*s, 48*s), z-.118, z+.118, .008, ALLOY)
        for x in (18, 30, 34, 38, 42):
            t.path(s*x-.1, s*x+.1, 26, 88, .011, "#8392a2")
        for x in (2, 5):
            for z in (52, 76):
                cx, cz = s*x, z+s*3
                t.path(cx-.096, cx+.096, cz-.92, cz+.92, .024, PORCELAIN)
                t.tri((cx+.51, .024, cz+s*.27), (cx-.51, .024, cz+s*.27), (cx, .024, cz+s*1.69),
                      ((0, 0),)*3, (PORCELAIN,)*3, ROAD, normal=(0, 1, 0))
    for z in (43.79, 60.47, 71.47):
        for i in range(-7, 8):
            t.path(i*.849-.255, i*.849+.255, z-1.42, z+1.42, .029, "#f3eee1")
    for x in (-8.49, 8.49):
        for j in range(8):
            z = 63.148+j*.84
            t.path(x-1.37, x+1.37, z-.253, z+.252, .032, PORCELAIN)
    city.batches("boulevard", m, t)


def commercial(city, m, t, width, depth, h, style, corner=0):
    """Street level retail, a lit blade sign and curtain wall above the podium."""
    cladding = ("#a7c5df", "#e1e2d4", "#556c92", "#b8c5c6", "#9d6571",
                "#596484", "#dae2e9", "#445075")[style%8]
    p = city.rooms.add(t, width, depth, h, RETAIL[style%8])
    skin(m, width, depth, h, p, cladding)
    belt(m, width, depth, 4.21, .28, .28, ALLOY)
    belt(t, width, depth, 3.13, .095, .305, PORCELAIN)
    t.block(0, h-.137, 0, width+.36, .44, depth+.36, ALLOY)
    t.block(.5, h, -.33, width*.38, 1.69, depth*.527, "#7086a1")
    for s in (-1, 1):
        for z in (depth*.5, -depth*.5):
            t.block(width*.5*s, 0, z, .32, h+.152, .32, PORCELAIN)
    for j in range(4):
        w, d = (width, depth) if not j%2 else (depth, width)
        angle = j*.5*pi
        with local(m, t, x=sin(angle)*d/2, z=cos(angle)*d/2, yaw=angle):
            n, rows = max(1, round(w/5.38)), max(1, round((h-4.52)/6.7))
            for i in range(n):
                xx = ((i+.5)/n-.5)*w
                fh = (h-4.68)/rows
                for k in range(rows):
                    t.panel(("glass", "office", "tiles", "steel", "loft")[(style+j)%5], xx,
                            4.52+fh*k, .038, w/n-.176, fh-.115)
                t.block(xx-w/(2*n), 4.48, .1, .182, h-4.42, .293, cladding)
                if j:
                    t.panel("stores" if style%3 else "tech", xx, .12, .068, w/n-.32, 2.96)
                    t.block(xx-w/(2*n), 0, .09, .315, 3.42, .419, ALLOY)
            if not j:
                for center, fw in openings(w, p.x, p.span):
                    t.panel("stores" if style%3 else "tech", center, .13, .068, fw-.34, 2.95)
            if j not in (0, corner):
                continue
            key, glow = HEROES[(style+j)%8], NEONS[(style+j)%8]
            t.block(0, 2.963, .625, w*.963, .223, 1.49, ALLOY)
            t.block(0, 2.981, 1.389, w*.95, .116, .115, glow, ARC)
            t.marquee(key, 0, 3.27, .317, w*.49, .883)
            rgb = bytes.fromhex(glow[1:])
            t.pool(0, 1.54, 6.48, tuple(.51*(channel/255)**2 for channel in rgb))
            t.pool(w*.34, 1.87, 4.788, tuple(.49*(channel/255)**2 for channel in rgb))
            for s in (-1, 1):
                t.face(w*.387*s, 3.67, .318, w*.177, .138, glow, ARC)
            x = w*.361
            sign_h = min(5.41, h-5.351)
            if sign_h>1.3:
                for by in (5.178, 4.68+sign_h):
                    t.block(x, by, .677, .173, .157, 1.48, ALLOY)
                t.block(x, 4.92, 1.34, .334, sign_h, 2.164, INK)
                t.block(x, 4.92, 2.43, .23, sign_h, .042, glow, ARC)
                for s in (-1, 1):
                    with local(t, x=x+s*.178, z=1.34, yaw=pi/2*s):
                        t.panel(key, 0, 5.021, 0, 2.073, sign_h-.18, mat=NEON)
            if not j and style%3==1:
                t.block(-w*.248, 5.54, .225, w*.388, 4.51, .29, INK)
                t.panel(HEROES[(style+4)%8], -w*.248, 5.63, .376, w*.373, 4.345, mat=NEON)


def signal(t, x, z, s, traffic):
    with local(t, x=x, z=z):
        t.pool(s*1.94, 0, 6.86, (.36, .39, .468))
        t.cyl(0, 0, 0, .279, .211, .52, ALLOY, METAL, 8)
        t.cyl(0, .5, 0, .124, .091, 5.91, "#485470", METAL, 8)
        t.rod((0, 5.81, 0), (1.78*s, 6.565, 0), .066, ALLOY)
        t.block(1.951*s, 6.449, 0, 1.41, .197, .431, INK)
        t.block(2.121*s, 6.363, 0, .962, .123, .439, "#ffe695", LAMP)
        if traffic:
            t.block(1.74*s, 4.93, 0, 3.667, .134, .134, ALLOY)
            t.block(3*s, 4.48, 0, 2.084, .87, .43, INK)
            for k in (-1, 0, 1):
                for f in (-1, 1):
                    with local(t, x=3*s+.606*k, z=.225*f, yaw=pi if f<0 else 0):
                        t.disc(0, 4.914, 0, .233, "#27ffc4" if k==s else "#522939",
                               ARC if k==s else WALL, 12)
            t.block(0, 2.314, 0, .721, 1.084, .394, INK)
            t.block(0, 2.399, .21, .586, .112, .049, "#f55570", ARC)
        else:
            t.block(-s*.486, 2.648, 0, 1.18, 1.978, .118, INK)
            t.panel("metro", -s*.486, 2.716, .072, 1.067, 1.849, mat=NEON)
            with local(t, x=-s*.486, z=-.072, yaw=pi):
                t.panel("metro", 0, 2.716, 0, 1.067, 1.849, mat=NEON)


def train():
    t = Mesh()
    for i in range(-2, 3):
        with local(t, x=i*12.2):
            t.block(0, .36, 0, 11.96, 2.65, 2.54, "#dddff2")
            t.block(0, .138, 0, 11.69, .327, 2.3, ALLOY, METAL)
            t.block(0, 3.01, 0, 10.73, .171, 2.05, "#8c9fb4")
            t.block(0, 3.15, 0, 4.8, .26, 1.33, ALLOY)
            for s in (-1, 1):
                for x in (-4.051, 4.051):
                    t.block(x, -.023, .879*s, 1.746, .467, .46, INK, METAL)
                with local(t, z=1.285*s, yaw=pi if s<0 else 0):
                    for j in range(3):
                        t.panel("train", (j-1)*3.95, .406, 0, 3.95, 2.55)
                    for x in (-2.67, 2.67):
                        t.block(x, .41, .043, 1.411, 2.344, .046, "#b2cbdb")
                        t.panel("office", x, 1.381, .093, 1.18, 1.099)
                        t.block(x, .412, .105, .055, 2.267, .043, ALLOY)
            if i:
                side = 1 if i>0 else -1
                with local(t, x=6*side, yaw=pi/2*side):
                    t.face(0, .836, 0, 2.416, 2.036, NAVY)
                    t.face(0, 1.39, .012, 2.32, 1.267, "#4e6386", GLASS)
                    for s in (-1, 1):
                        t.disc(s*.88, 1.088, .024, .176, "#ffe79e", LAMP, 8)
    return t


def transit(city):
    m, t = Mesh(), Mesh()
    # Lateral truss viaduct. The nearest two piers stand off the carriageway.
    m.block(0, 7.23, 66, 284, .85, 4.531, "#78798b", WALL, paint.STONE)
    for x in (-88, -67, -48, -30, -10.58, 10.58, 30, 48, 67, 88):
        m.block(x, 0, 66, 1.499, 7.31, 2.09, "#bcbacd", WALL, paint.STONE)
        m.block(x, 6.34, 66, 2.714, .91, 4.22, ALLOY)
        city.obstacle(x, 66, 1.511, 2.136, 7.5)
        t.block(x, 4.136, 66, 1.67, .289, 2.21, ICE, ARC)
    for i in range(-22, 23):
        x = i*4.31
        for s in (-1, 1):
            t.rod((x, 7.576, 66+s*2.15), (x+2.155, 6.773, 66+s*2.15), .099, "#465375")
            t.rod((x+2.155, 6.773, 66+s*2.15), (x+4.31, 7.576, 66+s*2.15), .099, "#465375")
    for s in (-1, 1):
        m.block(0, 6.618, 66+s*2.1, 257, .158, .279, ALLOY, METAL)
        t.block(0, 7.851, 66+s*2.288, 259, .091, .093, "#437eff", ARC)
        t.block(0, 8.066, 66+s*.856, 261, .129, .146, ALLOY, METAL)
    city.batches("viaduct", m, t)
    city.place(city.store("express", train()), DECOR | ZA_INST_RAIL, 0, 8.2, 66)


def terminal(city):
    m, t = Mesh(), Mesh()
    # Portal canopy and an illuminated circular clock, recalling the old keep.
    with local(m, t, z=89, yaw=pi):
        with local(m, t, z=-6.19):
            p = city.rooms.add(t, 34.84, 12.38, 11.84, "station")
            skin(m, 34.84, 12.38, 11.84, p, "#c8d0d5")
        for i in range(-3, 4):
            t.panel("glass", i*4.842, 5.113, .147, 4.69, 6.344)
            if i:
                t.panel("office", i*4.842, .093, .146, 4.69, 3.694)
            t.block(i*4.842-2.399, 0, .087, .186, 11.78, .45, PORCELAIN)
        # Recess the canopy ends in the .69 m gap beside the two shops.
        m.block(0, 3.87, 2.01, 25.31, 1.17, 4.01, INK, METAL)
        for s in (-1, 1):
            m.block(s*14.625,3.87,.269,3.94,1.17,.518,INK,METAL)
        for i in range(-3, 4):
            t.face(i*3.539, 4.01, 4.022, 3.262, .122, ICE, ARC)
        for s in (-1, 1):
            m.rod((s*9.39, 0, 3), (s*5.79, 10.8, .44), .221, ALLOY)
            t.rod((s*9.31, 0, 3.32), (s*5.71, 10.8, .76), .053, ICE, ARC)
            city.obstacle(s*9.13, 86.17, 1, .84, 3)
        t.disc(0, 9.921, .79, 3.82, "#ffffff", NEON, 36, "clock")
        t.band(0, 9.921, .87, 3.921, .16, ICE, ARC, 42, depth=.911)
        for s in (-1, 1):
            t.panel("metro", s*10.79, 5.71, .35, 6.15, 4.97, mat=NEON)
        for x in (-23.441, 23.441):
            with local(m, t, x=x, z=-8.54):
                commercial(city, m, t, 11.82, 13, 29.61+(.42*x), 1)
    city.batches("meridian", m, t)


def glass_quay(city):
    streets(city)
    portal(city)
    for side in (-1, 1):
        m, t = Mesh(), Mesh()
        for row in range(3):
            front = (12.715, 26.65, 40.41)[row]
            depth = (10.02, 4.854, 12.641)[row]
            blocks = ((40.49, 50.63), (50.91, 61.92), (70.77, 79.54), (79.81, 88.31))
            for j, (a, b) in enumerate(blocks):
                style = j+row*2+int(side>0)*3
                h = (17.55, 24.34, 21.64, 34.73, 13.45, 28.36, 17.87, 21.84)[style%8]
                x, z = (front+depth/2)*side, (a+b)/2
                corner = 1 if (side==1)==(j%2!=0) else 3
                if row == 0 and j == 3:
                    corner = 0  # No projecting side marquee in the station setback.
                with local(m, t, x=x, z=z, yaw=-side*pi/2):
                    commercial(city, m, t, b-a, depth, h, style, corner)
        for x, z in ((7.34, 44), (7.53, 55.1), (7.26, 62.22),
                     (7.26, 69.85), (7.53, 77.33), (28, 37.41), (36.85, 57.31)):
            signal(t, side*x, z, -side, z in (62.22, 69.85))
            city.obstacle(side*x, z, .49, .49, 4.56, low=True)
        city.batches("quay_"+("east" if side==1 else "west"), m, t)
    transit(city)
    terminal(city)
    transport(city)
    needle(city)
