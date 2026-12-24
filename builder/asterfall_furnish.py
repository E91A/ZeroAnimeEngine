"""Common interior architecture and lighting for the two banks of the river."""
from math import ceil, cos, pi, sin, tau

import asterfall_materials as paint
from asterfall_mesh import (
    local, around, rectangle, tint, GOLD, BRONZE, INK, BONE, STONE, WOOD, NAVY,
    METAL, WALL, ROAD, LAMP, FACADE, NEON, ARC, WHITE,
)
from asterfall_rooms import GUILDS, HOMES, RETAIL, TOWERS, ESTATE, POSTS, SKY_FLOORS, SHOP_UPPER, openings

WALNUT = "#633b35"
CARAMEL = "#a85c3a"
OAK = "#d49a5e"
PINE = "#985c3d"
PLASTER = "#ffdfad"
IVORY = "#fff4df"
NIGHT = "#20233f"
CHROME = "#8899b9"
CYAN = "#4be8ff"
COPPER = "#d97c42"
BRASS = "#f4be5c"
WINE = "#aa314d"
VELVET = "#284884"
MINT = "#318482"
FLAME = "#ffcc70"


def floor_art(m, name, x, z, w, d, y=.064, col="#ffffff", mat=WALL):
    tex, uv = paint.panel(name)
    m.quad((x-w/2, y, z+d/2), (x+w/2, y, z+d/2), (x+w/2, y, z-d/2), (x-w/2, y, z-d/2),
           rectangle(*uv), col, mat, tex, normal=(0,-1,0) if y >= m.h-.01 else (0,1,0))


def frame(m, name, x, y, z, w, h, color=WALNUT, mat=WALL, pad=.081):
    m.block(x, y-pad, z, w+2*pad, h+2*pad, pad, color)
    m.face(x, y-pad*.35, z+pad*.56, w+pad*.7, h+pad*.7, GOLD, METAL)
    m.panel(name, x, y, z+pad*.61, w, h, mat=mat)


def pendant(m, x, y, z, drop=.64, radius=.24, light=FLAME, modern=False):
    """Lantern or spun metal shade suspended by a narrow stem."""
    h, r = y-drop, radius
    m.cyl(x, h, z, .026, .026, drop, INK, METAL, 5, cap=False)
    m.cyl(x, h-r*.77, z, r*.52, r*.51, r*.94, light, LAMP, 8)
    m.cyl(x, h-r*.235, z, r*1.21, r*.34, r*.93, INK if modern else "#924332", WALL, 9)
    m.cyl(x, h-r*.233, z, r*1.22, r*1.189, .05, BRASS, METAL, 9)
    m.cyl(x, h-r*.138, z, r*1.05, r*.85, .039, BRASS, METAL, 9)
    if not modern:
        m.jewel(x, h-r*.78, z, r*.35, r*.764, light, ARC)
    m.light(x, h-r*.7, z, 2.95+r*4, (1, .61, .25) if not modern else (.67, .81, 1))


def drape(m, x, y, z, w, h, color, side):
    """Pleated silk with gathered waist and a fine braided hem."""
    rows = (0, .11, .38, .44, .54, .82, 1)
    def p(i, j):
        t = i/10
        b = rows[j]
        flare = (1.0, .876, .41, .5, .61, .908, 1.26)[j]
        dx = (t-.5)*flare+.39*(.48-b)
        fold = cos(t*5*pi+.28*sin(b*6.28))
        return x+side*w*dx, y+h*b, z+.062*fold+.078*flare
    for j in range(len(rows)-1):
        for i in range(10):
            val = (.74, .91, 1.06, .87)[i%4]
            material = GOLD if j == 2 else tint(color, val)
            m.quad(p(i,j), p(i+1,j), p(i+1,j+1), p(i,j+1), rectangle(0,0,1,1),
                   material, WALL, normal=(.48*sin((i+.5)*pi*.5),0,1))


def window(m, x, y, z, w, h, drapes=None, modern=False):
    frame(m, "skypane" if modern else "daylight", x, y, z, w, h, INK if modern else WALNUT, FACADE, .107)
    m.block(x, y-.122, z+.08, w+.35, .117, .29, CHROME if modern else OAK)
    if drapes:
        m.rod((x-w*.72, y+h+.158, z+.213), (x+w*.72, y+h+.158, z+.213), .041, BRASS)
        for side in (-1, 1):
            drape(m, x+w*.497*side, y-.263, z+.181, w*.28, h+.389, drapes, side)
            m.jewel(x+w*.72*side, y+h+.158, z+.213, .089, .23, GOLD)
    m.pane(x, y, z, w, h)
    m.light(x, y+.57*h, z+.4, 2.48+w*.72, (.53, .86, 1.27))


def floor(m, material, color, spacing, raised=.043):
    """Subdivide broad surfaces for smooth baked light, with continuous UVs."""
    nx = ceil(m.w/spacing)
    nz = ceil(m.d/spacing)
    dx, dz = m.w/nx, m.d/nz
    for i in range(nx):
        x0 = i*dx-m.a
        for j in range(nz):
            z0 = j*dz-m.b
            m.path(x0, x0+dx, z0, z0+dz, raised, color, ROAD, material, .377)


def lining(m, modern, royal, trim):
    h, p = m.h, m.p
    plaster = "#f7e7c2" if royal else "#d2daec" if modern else PLASTER
    if m.kind in ("music", "night", "gate", "needle", "lounge", "recording"):
        plaster = "#52577e"
    ciel = "#efdbbc" if not modern else "#dce2f7"
    if m.kind in ("music", "night", "gate", "lounge", "station", "needle", "recording"):
        ciel = "#363b60"
    tex = paint.STONE if royal else paint.LIME
    ceiling_tex = paint.LIME if modern or royal else paint.TIMBER
    m.quad((-m.a, h, -m.b), (m.a, h, -m.b), (m.a, h, m.b), (-m.a, h, m.b),
           rectangle(0, 0, m.w*.3, m.d*.37), ciel, WALL, ceiling_tex)
    # Plane normals point inwards. Front wall panels face away from the street.
    for i in range(4):
        width, depth = (m.w, m.d) if i%2==0 else (m.d, m.w)
        with local(m, yaw=i*pi/2):
            z = -depth*.5+.193
            if not i and m.kind in SKY_FLOORS:
                from asterfall_heights import panorama
                panorama(m)
                continue
            if i == 2 and m.kind in SHOP_UPPER:
                from asterfall_above import shop_window
                shop_window(m, z)
                continue
            if m.kind in SHOP_UPPER:
                from asterfall_above import wall_finish
                wall_finish(m, width, z)
            front = i == 2 and p.span > 0
            sections = list(openings(width, -p.x, p.span)) if front else [(0, width)]
            if front:
                m.face(-p.x, p.lintel, z, p.span+.008, h-p.lintel, plaster, WALL, tex)
                m.block(-p.x, p.lintel, z+.058, p.span+.227, .135, .148, trim)
            for x, w in sections:
                # The wall paint wraps the corners past the adjoining faces.
                n = ceil(w/1.49)
                for k in range(n):
                    center, size = x-w*.5+w*(k+.5)/n, w/n
                    m.face(center, 0, z, size, h, plaster, WALL, tex, .197 if royal else .38)
                for y, by, color in ((0, .159, trim), (h-.162, .162, trim)):
                    m.block(x, y, z+.036, w, by, .106, color)
                if not modern:
                    cap = 1.49 if royal else .967
                    m.face(x, .155, z+.029, w, cap-.16, "#bd8568" if not royal else "#837085",
                           WALL, paint.STONE if royal else paint.TIMBER, .553)
                    m.block(x, cap-.057, z+.063, w, .102, .153, trim)
                    m.face(x, cap+.022, z+.143, w, .022, BRASS, METAL)
                    for k in range(1, max(2, round(w/.695))):
                        cx = x-w*.5+w*k/max(2, round(w/.695))
                        m.face(cx, .166, z+.056, .064, cap-.216, trim)
                elif m.kind != "kiosk" and m.kind not in SHOP_UPPER:
                    m.face(x, .161, z+.082, w, .025, CYAN, NEON)
            if front:
                for side in (-1,1):
                    m.block(-p.x+side*(p.span*.5+.061), .02, z+.047, .122, p.lintel, .134, trim)
                # There is no gap between the inside finish and the outer jamb.
                m.quad((-p.x-p.span/2, p.lintel, -depth/2), (-p.x+p.span/2, p.lintel, -depth/2),
                       (-p.x+p.span/2, p.lintel, z), (-p.x-p.span/2, p.lintel, z),
                       rectangle(0, 0, 1, 1), trim)
    for i in (-1,1):
        for j in (-1,1):
            m.block(i*(m.a-.254), .01, j*(m.b-.254), .195, h-.04, .195, trim, WALL)


def structure(m):
    royal, modern = m.kind in ESTATE+POSTS, m.p.style=="quay"
    trim = INK if modern else "#805847" if royal else WALNUT
    mat, col = (paint.STONE, "#ffe9ca") if royal else (
        (paint.STONE, "#acb4cd") if modern else (paint.TIMBER, "#dc9960"))
    if m.kind in ("night", "music", "gate", "lounge", "needle", "recording"):
        col = "#6b6f93"
    floor(m, mat, col, .86 if m.w>14 or m.d>17 else .524)
    lining(m, modern, royal, trim)
    if m.p.span:
        m.light(m.p.x, m.p.lintel*.56, m.b-.14, 3.4, (.85, .97, 1))
    if m.kind in GUILDS+HOMES:
        y = m.h-.222
        n = max(3, round(m.d/2.29))
        for i in range(n):
            z = (i+.5)*m.d/n-m.b
            m.block(0, y, z, m.w-.36, .194, .227, trim, WALL, paint.TIMBER)
            for side in (-1, 1):
                m.block(side*(m.a-.267), .052, z, .181, y, .197, trim, WALL, paint.TIMBER)
                m.rod((side*(m.a-.263), y-.63, z), (side*(m.a-.98), y+.014, z), .093, PINE, WALL, 4)
    if not modern and not royal:
        floor_art(m, "plum" if m.kind in ("cloth", "weaver") else "ocean" if m.kind in (
                  "tea", "library", "scholar") else "runner", 0, 0, m.w*.57, m.d*.598)


def furnish(m):
    if m.kind == "lookout":
        from asterfall_heights import lookout
        lookout(m)
        return
    structure(m)
    if m.kind in GUILDS:
        from asterfall_shops import guild
        guild(m)
    elif m.kind in HOMES:
        from asterfall_homes import home
        home(m)
    elif m.kind in SHOP_UPPER:
        from asterfall_above import upstairs
        upstairs(m)
    elif m.kind in SKY_FLOORS:
        from asterfall_heights import floor as highrise
        highrise(m)
    elif m.kind in ESTATE+POSTS:
        from asterfall_halls import hall
        hall(m)
    else:
        from asterfall_modern import commercial
        commercial(m)
