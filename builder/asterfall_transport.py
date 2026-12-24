"""Street furniture and parked vehicles for Glass Quay."""
from math import sin, cos, pi, tau

import asterfall_materials as paint
from asterfall_rooms import skin, openings
from asterfall_mesh import (
    Mesh, local, around, rectangle, DECOR, GOLD, INK, SLATE, SEA, BONE, NAVY,
    LAMP, METAL, WALL, GLASS, NEON, ARC, tint,
)

BLUE_STEEL = "#3e507a"


def motorcar(m, t, color, taxi=False):
    """Four doors, beveled bodywork, individual hubcaps, lights and glass."""
    # The long axis is Z, the headlights face positive Z.
    def ring(y, w, front, rear, bevel):
        return [(w-bevel, y, front), (w, y, front-bevel), (w, y, rear+bevel),
                (w-bevel, y, rear), (-w+bevel, y, rear), (-w, y, rear+bevel),
                (-w, y, front-bevel), (-w+bevel, y, front)]

    sections = [
        ring(.178, .827, 2.163, -2.212, .25),
        ring(.311, .883, 2.226, -2.274, .23),
        ring(.691, .916, 2.207, -2.264, .24),
        ring(.864, .897, 1.997, -2.19, .23),
        ring(.931, .874, 1.138, -1.872, .19),
        ring(1.491, .684, .45, -1.269, .183),
        ring(1.539, .633, .359, -1.173, .146),
    ]
    for j, (lo, hi) in enumerate(zip(sections, sections[1:])):
        for i in range(8):
            k = (i+1)%8
            col = (INK, color, tint(color, .94), color, BLUE_STEEL if i%2 else INK, color)[j]
            if j==4:
                mat = GLASS if i%2 else METAL
            else:
                mat = WALL if j<3 else METAL
            m.quad(lo[i], lo[k], hi[k], hi[i], rectangle(0, 0, 1, 1), col, mat)
    top = sections[-1]
    for i, p in enumerate(top):
        m.tri(p, top[(i+1)%8], (0, 1.555, -.37), ((0, 0), (1, 0), (.5, .5)),
              (color,)*3, METAL, normal=(0, 1, 0))
    t.block(0, .32, 2.193, 1.209, .291, .082, INK)
    for j in range(3):
        t.face(0, .367+.081*j, 2.241, .969, .021, "#aaafc9", METAL)
    t.face(0, .352, 2.251, .462, .179, "#faf3d6")
    for s in (-1, 1):
        for z in (-1.432, 1.416):
            with local(t, x=s*.962, z=z, yaw=s*pi/2):
                t.band(0, .344, 0, .342, .128, "#1c2031", WALL, 16, depth=.166)
                t.disc(0, .344, .004, .226, INK, METAL, 14)
                t.disc(0, .344, .029, .065, GOLD, METAL, 8)
                for a, _ in around(6):
                    t.rod((0, .344, .021), (.218*cos(a), .344+.218*sin(a), .021),
                          .025, "#c7c7cf", METAL, 4)
        t.block(s*.564, .644, 2.118, .389, .137, .189, "#fff5c3", LAMP)
        t.block(s*.553, .619, -2.167, .412, .186, .218, "#fd313b", NEON)
        t.rod((s*.879, .937, -.422), (s*.681, 1.494, -.392), .047, INK)
        t.block(s*.885, .23, -.014, .063, .121, 2.248, INK)
        t.ball(s*.99, .967, .792, .164, .075, .096, color, METAL, 7, 4)
        for z in (-.97, .159):
            t.block(s*.909, .798, z, .043, .048, .237, INK)
        if taxi:
            with local(t, x=s*.922, yaw=s*pi/2):
                t.face(0, .467, 0, 2.092, .127, INK)
                for j in range(9):
                    t.face(.216*(j-4), .469, .006, .106, .119, BONE)
    if taxi:
        t.block(0, 1.535, -.049, .568, .216, .213, "#ffe381", LAMP)
        t.block(0, 1.724, -.049, .587, .046, .252, INK)


def shelter(m, t, x, z, yaw, key):
    """Two glass wind screens, a route board and a covered bench."""
    with local(m, t, x=x, z=z, yaw=yaw):
        m.block(0, 2.624, 0, 4.68, .148, 1.851, INK, METAL)
        t.block(0, 2.562, .897, 4.68, .107, .147, "#7eefff", ARC)
        t.block(0, 2.787, -.145, 4.69, .109, 1.516, BLUE_STEEL)
        for s in (-1, 1):
            m.block(s*2.15, 0, -.521, .097, 2.65, .097, INK, METAL)
            t.rod((s*2.15, 1.931, -.472), (s*2.15, 2.691, .593), .043, SLATE)
            t.block(s*1.043, 0, .033, .101, .51, .319, INK)
            t.face(s*1.095, .249, -.56, 2.09, 2.244, "#7ea5c6", GLASS, both=True)
        t.block(.408, .466, -.01, 2.77, .124, .62, "#dce9fc")
        t.block(.408, .673, -.27, 2.77, .414, .113, SEA)
        t.block(-1.51, .282, -.043, .986, 2.204, .216, INK)
        t.panel(key, -1.51, .358, .079, .899, 2.097, mat=NEON)
        t.panel("metro", .759, 1.24, -.485, 1.41, 1.156, mat=NEON)
        t.pool(0, .53, 2.88, (.136, .503, .93))


def newsstand(city, m, t, x, z, yaw, key):
    with local(m, t, x=x, z=z, yaw=yaw):
        p = city.rooms.add(t, 3.93, 2.36, 2.924, "kiosk")
        skin(m, 3.93, 2.36, 2.924, p, "#324469")
        m.block(0, 2.813, 0, 4.48, .156, 3.121, INK)
        t.block(0, 2.73, 0, 4.499, .115, 3.145, "#1dc2ee", ARC)
        for i, (a, _) in enumerate(around(4)):
            w, d = (3.93, 2.36) if i%2==0 else (2.36, 3.93)
            with local(t, yaw=a):
                spans = [(0,w)] if i else openings(w, p.x, p.span)
                for u, span in spans:
                    t.panel("tech" if i%2 else "stores", u, .557, d/2+.03, span-.22, 1.558)
                    t.block(u, .531, d/2+.127, span-.16, .116, .311, INK)
                t.marquee(key, 0, 2.301, d/2+.028, w-.23, .391)
        t.panel(key, 0, 3.017, .14, 2.311, 1.334, mat=NEON, both=True)
        t.pool(0, 1, 5.466, (.155, .317, .69))


def transport(city):
    m, t = Mesh(), Mesh()
    for x, z, yaw, color, taxi in ((-5.083, 53.41, 0, "#ffb21f", True),
                                   (5.147, 77.108, pi, "#eff5fa", False),
                                   (34.17, 54.41, 0, "#ed5947", False),
                                   (-36.137, 79.51, pi, "#9ed1dd", False)):
        with local(m, t, x=x, z=z, yaw=yaw):
            motorcar(m, t, color, taxi)
        city.obstacle(x, z, 1.934, 4.465, 1.68)
    for x, z, yaw, key in ((-10.373, 43.338, pi/2, "cafe"), (10.13, 51.754, -pi/2, "music")):
        shelter(m, t, x, z, yaw, key)
        city.obstacle(x, z, 1.421, 4.358, 2.825)
    for x, z, yaw, key in ((-16.438, 36.151, pi, "ribbon"), (18.443, 36.163, 0, "music"),
                           (32.538, 31.7, pi, "metro"), (-34.91, 84.13, 0, "ribbon")):
        newsstand(city, m, t, x, z, yaw, key)
    city.batches("street_furniture", m, t)


def needle(city):
    """Meridian Observatory rises behind the station, visible through the gate."""
    m = Mesh()
    with local(m, x=-4.936, z=112.37, yaw=pi):
        p = city.rooms.add(m, 10, 9, 6.41, "needle")
        skin(m, 10, 9, 6.41, p, BLUE_STEEL, paint.STONE)
        m.block(0, 6.28, 0, 10.36, .44, 9.36, "#497bac")
        m.block(0, 6.29, 0, 10.41, .115, 9.46, "#50f6ff", ARC)
        m.block(0, 3.28, 4.652, 4.136, .938, .234, INK)
        m.panel("sign_needle", 0, 3.341, 4.781, 4.029, .836, mat=NEON)
        m.disc(0, 5.159, 4.674, .839, "#ffffff", NEON, 24, "star_chart")
        m.band(0, 5.159, 4.693, .905, .067, GOLD, METAL, 24, depth=.187)
        for side in (-1, 1):
            m.block(side*1.713, 0, 4.684, .161, 3.309, .268, INK)
            m.face(side*1.713, .151, 4.826, .05, 2.991, "#59e4fa", ARC)
            m.block(side*2.761, 5.121, 4.556, 3.531, .068, .038, "#6cf6ff", NEON)
        m.pool(0, 5.19, 5.17, (.146, .569, .984))
        for side in (-1, 1):
            m.panel("glass", side*3.24, .26, 4.53, 2.91, 5.83)
            with local(m, yaw=side*pi/2):
                m.panel("steel", 0, .23, 5.04, 8.67, 5.81)
        for a, _ in around(8):
            m.rod((sin(a)*4.41, 12, cos(a)*4.41), (sin(a)*1.51, 36.511, cos(a)*1.51), .329, "#b8cce8")
        m.cyl(0, 6.39, 0, 3.41, 2.179, 30.44, BLUE_STEEL, WALL, 16, paint.STONE)
        m.cyl(0, 29.61, 0, 2.391, 2.469, .36, "#45c9ff", ARC, 16)
        m.cyl(0, 34.21, 0, 1.68, 6.851, 2.43, "#d0e0e6", METAL, 24)
        m.cyl(0, 36.62, 0, 6.881, 6.885, .52, "#5b90f8", ARC, 24)
        m.cyl(0, 37.14, 0, 6.679, 6.219, 3.831, NAVY, METAL, 24)
        for a, _ in around(24, pi/24, tau+pi/24):
            with local(m, yaw=a):
                m.panel("glass", 0, 37.31, 6.609, 1.608, 3.312)
                m.block(0, 37.054, 6.642, .119, 3.589, .234, "#809cdf", METAL)
        m.cyl(0, 40.89, 0, 6.809, 6.806, .553, "#64e8ff", ARC, 24)
        m.cyl(0, 41.421, 0, 6.741, 3.89, 1.79, BLUE_STEEL, METAL, 24)
        m.cyl(0, 43.173, 0, 3.883, 2.361, 1.452, "#bddef7", WALL, 20)
        m.cyl(0, 44.47, 0, 1.216, .114, 13.79, "#d1e4ff", METAL, 8)
        m.jewel(0, 58.26, 0, .343, .871, "#ff2850", ARC)
        for j in range(5):
            r = 1.348-j*.195
            m.cyl(0, 46+j*2.166, 0, r, r*.98, .269, "#ef396d", ARC, 12)
    city.batch("observatory", m, DECOR)
