"""The terraced old town. Silhouette first, then street-facing construction."""
from math import cos, sin, pi, tau

import asterfall_materials as paint
from asterfall_mesh import (
    Mesh, local, around, rectangle, tint, DECOR, GOLD, BRONZE, INK,
    BONE, STONE, WOOD, NAVY, SEA, CLAY, ROAD, METAL, WALL, ROOF, LAMP, FACADE, ARC,
)
from asterfall_rooms import GUILDS, HOMES, skin, belt, plan as room_plan
from asterfall_canal import arch, lantern, mosaic, pennon
from asterfall_crafts import balcony, crafts, dormer, lantern_hook, tendrils

RENDERS = ("#fff1c8", "#f7ba83", "#fddbab", "#f8edd6", "#f6bca5", "#e7e4c9")
SLATES = ("#d55032", "#bc4135", "#dd653b", "#386884", "#1a8091", "#ae3440")
TIMBERS = ("#824339", "#682f2b", "#6f4437", "#444057", "#935538", "#594351")


def pitched(m, w, d, h, rise, roof, plaster, hip=.0, lip=.38, detail=True):
    """Eaves run along Z. An inset ridge makes a half-hip or a hipped roof."""
    x0, z0 = w/2, d/2
    ex, ez = x0+lip, z0+lip
    inset = min(hip, ez-.1)
    ridge = ez-inset
    for side in (-1, 1):
        a, b = (-ex, h, side*ez), (ex, h, side*ez)
        top = (0, h+rise, side*ridge)
        if not hip:
            m.tri((-x0, h, side*z0), (x0, h, side*z0), (0, h+rise, side*z0),
                  ((0, h*.35), (w*.35, h*.35), (x0*.35, (h+rise)*.35)),
                  (plaster,)*3, WALL, paint.LIME, normal=(0, 0, side))
        else:
            m.tri(a, b, top, ((0, rise*.45), (w*.45, rise*.45), (.225*w, 0)),
                  (roof,)*3, ROOF, paint.ROOF, normal=(0, inset, side*rise))
        m.quad((side*ex, h, ez), (side*ex, h, -ez), (0, h+rise, -ridge), (0, h+rise, ridge),
               ((ez*.43, rise*.6), (-ez*.43, rise*.6), (-ridge*.43, 0), (ridge*.43, 0)),
               roof, ROOF, paint.ROOF, normal=(side*rise, ex, 0))
        if detail:
            for p in (a, b):
                m.rod(p, top, .093, tint(roof, .79), WALL)
            m.block(side*(ex-.07), h-.137, 0, .173, .16, 2*ez, "#71383a")
    if detail:
        m.rod((0, h+rise, -ridge), (0, h+rise, ridge), .122, tint(roof, 1.24), WALL, 7)


def awning(t, x, y, z, width, length, color, stripes=9):
    for i in range(stripes):
        x0, x1 = x-width/2+i*width/stripes, x-width/2+(i+1)*width/stripes
        c = color if i%2==0 else "#fff6ce"
        def edge(v):
            return y-.54*(1-(1-v)**1.56)
        for a, b in ((0, .32), (.32, 1)):
            t.quad((x0, edge(b), z+b*length), (x1, edge(b), z+b*length),
                   (x1, edge(a), z+a*length), (x0, edge(a), z+a*length),
                   rectangle(0, 0, 1, 1), c, doublesided=True)
        py, pz = edge(1), z+length
        t.face((x0+x1)/2, py-.137, pz, x1-x0, .14, c, both=True)
        for a, b in around(6, pi, tau):
            def p(k):
                return ((x0+x1)/2+cos(k)*(x1-x0)/2, py-.137+sin(k)*.135, pz)
            t.tri(((x0+x1)/2, py-.138, pz), p(a), p(b), ((0, 0),)*3, (c,)*3)
    for side in (-1, 1):
        x0 = x+side*(width/2-.05)
        t.rod((x0, y-1, z), (x0, y-.54, z+length), .031, INK, METAL)


def flower_box(t, x, y, z, w):
    t.block(x, y, z+.159, w, .272, .33, "#9d5036", WALL, paint.TIMBER)
    t.block(x, y+.22, z+.159, w+.05, .079, .377, "#e29c5d")
    t.panel("garden", x, y+.287, z+.33, w*.95, .19)
    for i in range(5):
        cx = x + w*(i-2)*.178
        t.ball(cx, y+.443, z+.21, w*.14, .138, .163, ("#669f43", "#bcd23d", "#48904f")[i%3],
               WALL, 5, 3)
        for j in range(2):
            t.jewel(cx+.114*j, y+.51+.054*j, z+.289, .084, .145,
                    ("#ff3363", "#ffa447", "#fff4d7")[(i-j)%3], WALL)


def storefront(t, width, index, door=True):
    # All coordinates are local to the outward wall plane.
    i = index % 6
    name = paint.SHEETS["Guild"][10+i]
    sign = paint.SHEETS["Crown"][8+i]
    accent = paint.SHOP_COLORS[i]
    if not door and width>8:
        for s in (-1, 1):
            t.panel("lattice", width*.352*s, .628, .034, 1.77, 1.86)
            flower_box(t, width*.352*s, .344, .07, 1.77)
    w, x = (width*.515, width*.149) if door else (min(4.62, width*.655), 0)
    t.block(x, .337, .08, w+.19, 1.985, .18, INK)
    t.panel(name, x, .401, .181, w, 1.837)
    t.pool(x, .616, 3.47, (.59, .24, .056))
    t.block(x, .26, .18, w+.34, .18, .46, BONE)
    t.block(x, 2.88, .085, w+.146, .786, .195, WOOD)
    t.panel(sign, x, 2.9, .19, w+.089, .737)
    awning(t, x, 2.853, .15, w+.32, 1.1, accent)
    # A two-sided blade sign, readable looking along the street.
    if door:
        x = -width*.38
        t.rod((x, 3.25, 0), (x, 3.25, 1.61), .042, INK)
        t.rod((x, 3.57, 0), (x, 3.23, .79), .028, GOLD)
        for dz in (.48, 1.31):
            t.rod((x, 3.24, dz), (x, 3.01, dz), .017, BRONZE)
        t.block(x, 2.31, .895, .13, .72, 1.34, WOOD)
        for s in (-1, 1):
            with local(t, x=x+s*.072, z=.895, yaw=s*pi/2):
                t.panel(sign, 0, 2.34, 0, 1.28, .654)


def house(city, m, t, w, d, levels, i, shop=True, corner=0):
    """Timber-framed street house, sometimes with a second shop facing the quay."""
    h = 3.95+levels*2.85
    plaster = RENDERS[i%len(RENDERS)]
    wood = TIMBERS[(i+2)%len(TIMBERS)]
    roof = SLATES[(i+1)%len(SLATES)]
    kind = GUILDS[i%6] if shop else HOMES[i%6]
    p = city.rooms.add(t, w, d, h, kind, motif="door" if i%2==0 else "iron")
    skin(m, w, d, h, p, plaster)
    belt(t, w, d, -.1, .55, .08, "#bba4a0", p, paint.STONE)
    hip = w*.35 if i%3==0 else 0
    pitched(m, w, d, h, 2.91, roof, plaster, hip)
    m.block(0, h-.25, 0, w+.6, .24, d+.65, wood)
    for k in range(levels+1):
        y = 3.785+k*2.85
        if y < p.h:
            belt(t, w, d, y-.02, .165, .14, wood, tex=paint.TIMBER)
            belt(t, w, d, y+.14, .08, .16, tint(wood, 1.64))
        else:
            t.block(0, y-.02, 0, w+.27, .165, d+.27, wood, WALL, paint.TIMBER)
            t.block(0, y+.14, 0, w+.31, .08, d+.31, tint(wood, 1.64))
    for x in (-w/2, w/2):
        for z in (-d/2, d/2):
            t.block(x, 0, z, .23, h, .24, wood)
    for side in range(4):
        width, depth = (w, d) if side%2==0 else (d, w)
        angle = pi*.5*side
        outward = side==0 or side==corner
        with local(m, t, x=sin(angle)*depth/2, z=cos(angle)*depth/2, yaw=angle):
            if shop and outward:
                storefront(t, width, i+side, side==0)
            else:
                if side and width > 7:
                    t.panel("shutter", 0, .79, .024, 1.39, 1.67)
                for s in (-1, 1):
                    t.panel("lattice", width*.315*s, .79, .019, min(1.42, width*.211), 1.67)
            bays = max(2, round(width/2.38))
            for j in range(1, bays):
                x = width*(j/bays-.5)
                t.block(x, 3.8, .025, .132, h-3.8, .12, wood)
                if i%2==0 and outward:
                    for sidebeam in (-1, 1):
                        t.rod((x, 4.93, .013), (x+sidebeam*width/bays*.39, 3.9, .013), .088, wood, WALL, 4)
            for k in range(levels):
                y = 4.397+2.85*k
                for j in range(bays):
                    x = width*((j+.5)/bays-.5)
                    ww = min(1.95, .841*width/bays)
                    name = ("shutter", "rosewood", "sea", "lattice")[(i+k+(j//2 if i%3 else 0))%4]
                    t.panel(name, x, y, .056, ww, 1.79)
                    if outward:
                        t.block(x, y-.079, .097, ww+.061, .12, .29, wood)
                        t.block(x, y+1.79, .082, ww+.09, .106, .24, wood)
                        if k==0 and (i+j)%3==0:
                            flower_box(t, x, y-.37, .1, ww*.84)
            if outward:
                if side==0:
                    lantern_hook(t, width*.426, 2.814)
                if side%2 and d>6:
                    for sign in (-1, 1):
                        dormer(t, sign*width*.24, h, w*.413, 2.079, roof)
                if (side==0 and i%3==1) or (side==corner and corner and i%2):
                    balcony(t, min(4.874, width*.731), wood, "#953a36", i)
                elif side==0 and i%4==0:
                    tendrils(t, width*.1, h-.167, .27, width*.45, i)
            if side==0 and not hip:
                t.disc(0, h+.976, .05, .586, "#ffffff", FACADE, 18, "spokes")
                t.band(0, h+.976, .107, .64, .117, wood, WALL, 18, depth=.15)
                for s in (-1, 1):
                    t.rod((s*w*.49, h, .05), (0, h+2.84, .05), .139, wood, WALL, 4)
    if i%2 or levels>1:
        x, z = w*.221, -d*.26
        t.block(x, h+.71, z, .651, 2.78, .651, "#d49575", WALL, paint.STONE, .78)
        for y in (h+3.1, h+3.41):
            t.block(x, y, z, .8, .135, .8, "#7f4e4c")


def garland(t, x0, x1, z, y, sag, colors):
    def knot(v):
        return (x0+(x1-x0)*v, y-sag*(1-(v*2-1)**2), z+.2*sin(tau*v))
    for j in range(24):
        p, q = knot(j/24), knot((j+1)/24)
        t.rod(p, q, .019, INK, WALL, 3)
        mid = ((p[0]+q[0])/2, (p[1]+q[1])/2-.758, p[2]+.16*sin(j*3.1)+.23)
        a, b = knot((j+.128)/24), knot((j+.872)/24)
        col = colors[j%len(colors)]
        for order in ((a, mid, b), (a, b, mid)):
            t.tri(*order, ((0, 0), (.5, 1), (1, 0)), (col,)*3)
        if j%3==0:
            t.jewel(*p, .081, .214, "#fff5b4", LAMP)


def stall(m, t, x, z, yaw, fruit, color):
    with local(m, t, x=x, z=z, yaw=yaw):
        m.block(0, .14, 0, 3.06, .82, 1.33, WOOD, WALL, paint.TIMBER)
        for a in (-1.39, 1.39):
            for b in (-.55, .55):
                t.block(a, .04, b, .115, 2.46, .115, "#9d5838")
        for y in (.16, .87):
            t.block(0, y, 0, 3.17, .124, 1.48, "#da9351")
        awning(t, 0, 2.85, -.46, 3.41, 1.43, color)
        for s in (-1, 1):
            t.quad((-1.7, 2.85, -.46), (1.7, 2.85, -.46), (1.7, 2.28, -.9), (-1.7, 2.28, -.9),
                   rectangle(0, 0, .5, 1), color, normal=(0, s, -s))
        for i in range(-1, 2):
            c = ("#d33139", "#ffae25", "#b3c047", "#964ea1", "#eb8540")[(i+fruit)%5]
            t.block(.94*i, .97, .12, .85, .173, .91, "#bb733e", WALL, paint.TIMBER)
            for u in (-1, 0, 1):
                for v in (-1, 0, 1):
                    t.ball(.94*i+u*.247, 1.222, .12+v*.252, .131, .146, .135, c, WALL, 6, 3)
            t.ball(.94*i+.021, 1.387, .12, .145, .159, .133, c, WALL, 6, 3)


def market(city):
    m, t = Mesh(), Mesh()
    m.path(-48, 48, -18, 10, 0, "#dbcebd", ROAD, paint.ROAD, .29)
    for side in (-1, 1):
        for x in (4.72, 5.13):
            t.path(side*x-.086, side*x+.086, -18, 10, .009, "#ae9180", ROAD, paint.STONE)
        t.path(side*5.61-.37, side*5.61+.37, -18, 10, .006, BONE, ROAD, paint.STONE)
        for z in (4.79, 5.062, 8.82, -14.1):
            t.path(min(side*6, side*43), max(side*6, side*43), z-.094, z+.094,
                   .012, "#ae9180", ROAD, paint.STONE)
    mosaic(t, 0, .008, -13.1, 3.23)
    city.batches("market_square", m, t)
    for side in (-1, 1):
        m, t = Mesh(), Mesh()
        for row in range(2):
            intervals = (-13.4, -7.29, -1.68, 4.12) if side==1 else (-13.4, -7.85, -1.51, 4.12)
            for j, (a, b) in enumerate(zip(intervals, intervals[1:])):
                index = (j+(3 if side==1 else 0)+row*2)
                w, z = b-a-.14, (a+b)/2
                d = 10.77 if not row else 6.32
                front = 8.29+.32*(index%2) if not row else 22.52+.22*(index%2)
                x = side*(front+d/2)
                levels = (2, 1, 2, 1, 3, 1, 2, 1)[index%8]
                angle = -side*pi/2
                corner = 0 if j==1 else (1 if (j==2)==(side==1) else 3)
                with local(m, t, x=x, z=z, yaw=angle):
                    house(city, m, t, w, d, levels, index, True, corner)
        for j in range(3):
            z = -10.37 + j*5.87
            with local(m, t, x=side*43.64, z=z, yaw=-side*pi/2):
                house(city, m, t, 5.66, 7.12, 1+j%2, 12+j+side, j!=1)
        for x, z in ((6.66, 4.57), (6.43, -4.27 if side==1 else -6.31), (20.84, 5.38), (31.22, -9.32)):
            lantern(t, side*x, 0, z, 1.13)
            city.obstacle(side*x, z, .4, .4, 2.9, low=True)
        for i, z in enumerate((-9.8, .96)):
            x = side*30.7
            stall(m, t, x, z, side*pi/2, i+side, ("#267a7e", CLAY)[i])
            city.obstacle(x, z, 1.48, 3.17, 1.7)
        x, z = side*6.86, (-11.53 if side==-1 else 1.921)
        stall(m, t, x, z, -side*pi/2, side, SEA if side==1 else CLAY)
        city.obstacle(x, z, 1.54, 3.15, 1.7)
        city.batches("market_"+("east" if side==1 else "west"), m, t)
    t = Mesh()
    for i, z in enumerate((2.83, -10.59)):
        garland(t, -8.57, 8.57, z, 6.73+i, 1.42+i*.08,
                (CLAY, BONE, "#2298a4", GOLD, "#3661a3", "#dc4061"))
    city.batch("festival", t, DECOR)
    crafts(city)


def standard(t, x, y, z, s, color):
    t.cyl(x, y, z, .043*s, .029*s, 2.67*s, GOLD, METAL, 5)
    t.jewel(x, y+2.7*s, z, .126*s, .529*s, GOLD)
    for i in range(6):
        def p(j, v):
            return (x+s*j*.452, y+s*(2.5+.15*sin(j*1.52)-v*1.17*(1-j/7)), z+s*.247*sin(1.3*j))
        t.quad(p(i, 1), p(i+1, 1), p(i+1, 0), p(i, 0), rectangle(0, 0, 1, 1),
               color, doublesided=True)


def tower_lobby(city, m, t, x, z, kind, yaw=0):
    """A habitable square base carries each street-level octagonal tower."""
    plan = room_plan(kind, 0)
    w, d, h = plan.w, plan.d, plan.h+.116
    with local(m,t,x=x,y=4,z=z,yaw=yaw):
        door = city.rooms.add(t,w,d,h,kind)
        skin(m,w,d,h,door,"#fff0ce",paint.STONE)
        belt(t,w,d,.039,.266,.103,STONE,door)
        belt(t,w,d,h-.18,.166,.127,GOLD)
        for side in (-1,1):
            t.block(side*(w*.5-.092),.016,d*.5+.054,.227,h,.248,STONE)
            t.panel("red" if x>0 else "blue",side*(w*.25+.443),1.236,d*.5+.076,
                    (w-2.737)*.298,1.692)
            with local(t,yaw=side*pi/2):
                t.panel("lancet",0,.726,w*.5+.035,1.535,2.638)
    return 4+h


def spire(m, t, x, z, y, r, body, roof_h, tile, gilded=False, flag=False, base=None):
    """Octagonal lookout. A flared skirt and lantern break the roof silhouette."""
    seg = 12 if r>2.9 else 8
    crown = y+body
    angle = -pi/seg
    bottom = y if base is None else base
    m.cyl(x, bottom, z, r*1.04, r, crown-bottom, "#fff0ce", WALL, seg, paint.STONE, offset=angle)
    t.cyl(x, bottom, z, 1.17*r, 1.09*r, .58, "#ae9790", WALL, seg, paint.STONE, offset=angle)
    for h, d, w in ((.17, .18, 1.11), (.53, .25, 1.11), (.7, .14, 1.075), (.94, .29, 1.18)):
        if y+body*h < bottom:
            continue
        t.cyl(x, y+body*h, z, w*r, (w-.028)*r, d, "#c8ada0", WALL, seg, offset=angle)
    for a, _ in around(seg):
        with local(t, x=x, z=z, yaw=a):
            for h in (.245, .573, .747):
                if y+body*h < bottom:
                    continue
                w = min(1.25, r*4.49/seg)
                wh = min(w*2.35, body*(.139 if h>.5 else .203))
                t.panel("lancet", 0, y+h*body, r*(cos(pi/seg)+.042), w, wh)
            if gilded:
                t.block(0, crown-.563, r*1.089, .21, .5, .32, GOLD, METAL)
    m.cyl(x, crown-.29, z, r*1.27, r*1.32, .36, "#ba9c74", WALL, seg, offset=angle)
    m.cyl(x, crown, z, r*1.42, r*.85, roof_h*.297, tile, ROOF, seg, paint.ROOF,
          cap=False, offset=angle)
    m.cyl(x, crown+roof_h*.297, z, r*.85, r*.07, roof_h*.703, tile, ROOF, seg,
          paint.ROOF, offset=angle)
    for k, radius in ((0, 1.434), (.294, .887), (.621, .514), (.873, .243)):
        t.cyl(x, crown+k*roof_h, z, r*radius, r*radius*.968, .108,
              GOLD if gilded else "#82a2b3", WALL, seg, offset=angle)
    if gilded:
        for a, _ in around(seg, angle, tau+angle):
            t.rod((x+r*.86*sin(a), crown+.29*roof_h, z+r*.86*cos(a)),
                  (x, crown+roof_h, z), .043, GOLD, METAL, 4)
    t.jewel(x, crown+roof_h, z, r*.165, 1.47, GOLD, METAL, 8)
    if flag:
        standard(t, x, crown+roof_h, z, min(1.69, .65+r*.17), "#e23448")
    else:
        t.cyl(x, crown+roof_h, z, .092, 0, 1.64, GOLD, METAL, 6)


def keep(m, t, x, y, z, w, h, d, tile, clock=False, city=None, kind=None):
    with local(m, t, x=x, y=y, z=z):
        p = None
        if kind:
            p = city.rooms.add(t, w, d, h, kind)
            skin(m, w, d, h, p, "#ffefd2", paint.STONE, .17)
        else:
            m.block(0, 0, 0, w, h, d, "#ffefd2", WALL, paint.STONE, .17)
        with local(m, yaw=pi/2):
            pitched(m, d, w, h, min(d*.52, 7.3), tile, "#fff6dc", hip=min(5, w*.28), lip=.76,
                    detail=False)
        stories = max(1, int(h/5.5))
        for j in range(stories):
            by = h*j/stories
            if p and by < p.h:
                opening = p if by < p.lintel else None
                belt(t, w, d, by+.18, .374, .268, "#ccac94", opening)
                belt(t, w, d, by+.58, .144, .32, BONE, opening)
            else:
                t.block(0, by+.18, 0, w+.53, .374, d+.53, "#ccac94")
                t.block(0, by+.58, 0, w+.64, .144, d+.64, BONE)
        t.block(0, h-.75, 0, w+1.23, .79, d+1.23, "#ad886a")
        for a, _ in around(4):
            fw, fd = (w, d) if abs(cos(a))>.5 else (d, w)
            # The two palace wings share a narrow masonry joint. Projecting
            # buttresses belong on the exposed faces only.
            if (kind in ("library_royal", "banquet") and sin(a)*x>1 or
                    kind in ("chapel", "embassy") and sin(a)*x < -1):
                continue
            with local(t, yaw=a):
                bays = max(1, round(fw/3.27))
                for i in range(bays):
                    xx = fw*((i+.5)/bays-.5)
                    for j in range(stories):
                        by = h*j/stories+.86
                        if p and not a and abs(xx)<p.span/2+1.12 and by < p.lintel:
                            continue
                        t.panel("lancet", xx, by, fd*.5+.024,
                                min(1.91, fw/bays*.67), min(4.14, h/stories-1.42))
                    if p and not a and abs(xx+.5*fw/bays) < p.span/2+.38:
                        continue
                    t.block(xx+.5*fw/bays, 0, fd*.5+.23, .54, h-.54, .74, "#e5ccb5")
                    t.cyl(xx+.5*fw/bays, h-.42, fd*.5+.66, .32, 0, 1.729, GOLD, WALL, 5)
        if clock:
            zf, cy, r = d*.5+.97, h*.667, min(w*.387, h*.286)
            t.disc(0, cy, zf, r, "#ffffff", FACADE, 42, "clock")
            t.band(0, cy, zf+.072, r+.48, .536, NAVY, WALL, 48, depth=1.09)
            t.band(0, cy, zf+.111, r+.15, .12, GOLD, METAL, 48)
            t.band(0, cy, zf+.135, r+.527, .124, GOLD, METAL, 48)
            for a, _ in around(12):
                t.jewel((r+.315)*cos(a), cy+(r+.315)*sin(a), zf+.143, .208, .417, GOLD)


def palace(city):
    m, t = Mesh(), Mesh()
    # The upper ward recedes in three offsets, leaving separate spires against the sky.
    keep(m, t, 0, 4, -75.25, 36, 11.46, 28.5, CLAY, city=city, kind="palace")
    keep(m, t, 0, 13.94, -78, 36, 11.25, 23, "#327887")
    keep(m, t, 0, 19.8, -82, 13.25, 19.8, 15, NAVY, True)
    for s in (-1, 1):
        for x, z, y, r, h, top, tile in (
            (20.96, -63.52, 8.18, 2.47, 14.0, 10.36, NAVY),
            (9.26, -58.07, 4, 2.54, 15.51, 8.86, "#247185"),
            (15.36, -71, 13.4, 2.65, 17.73+1.64*s, 10.4, CLAY),
            (9.13, -82, 22.89, 2.57, 14.28, 12.32, "#32547e"),
            (28.3, -82.8, 13.41, 4.13, 20.59-4*s, 12.6, "#246679"),
            (38.1, -63.52, 4, 2.39, 15+s*2.13, 9.91, "#b44040"),
        ):
            base = None
            if y == 4 or y == 8.18:
                if x < 10:
                    name, yaw = ("sunstone" if s<0 else "moonstone"), 0
                elif x < 30:
                    name, yaw = ("herald" if s<0 else "scribe"), s*pi/2
                else:
                    name, yaw = ("alchemy" if s<0 else "jeweler"), s*pi/2
                base = tower_lobby(city,m,t,s*x,z,name,yaw)
            spire(m,t,s*x,z,y,r,h,top,tile,True,x>18,base)
        keep(m, t, s*26, 4, -77, 13.96, 17.3, 21, CLAY,
             city=city, kind="library_royal" if s<0 else "banquet")
        keep(m, t, s*46.1, 4, -76, 25.9, 12.8, 19, NAVY,
             city=city, kind="chapel" if s<0 else "embassy")
    spire(m, t, -.64, -88, 34, 3.45, 10.86, 13.26, "#1a5a85", True, True)
    # Recessed entrance beyond the paired carved gateposts.
    for s in (-1, 1):
        t.block(s*3.86, 4, -60.25, 1.18, 8.56, 1.57, "#c4ab99", WALL, paint.STONE)
        city.obstacle(s*3.86, -60.25, 1.31, 1.58, 8.56, y=4)
    t.block(0, 11.77, -60.25, 8.71, .87, 1.59, "#c4ab99", WALL, paint.STONE)
    t.band(0, 10.43, -59.55, 4.08, .53, GOLD, METAL, 20, 0, pi, .91)
    t.block(0, 12, -60.18, 10.54, .59, 2.29, BONE)
    for s in (-1, 1):
        pennon(t, s*10.4, 13.3, -60.33, "red", 5.86, 2.36)
        for x in (4.62, 12, 16):
            city.obstacle(s*x, -60.19, 1.12, 1.12, 9, y=4)
            t.cyl(s*x, 4, -60.19, .422, .37, 8.36, BONE, WALL, 10)
            t.cyl(s*x, 4, -60.19, .567, .513, .669, "#b49689", WALL, 10)
    city.batches("palace", m, t)


def astral_steps(city):
    m, t = Mesh(), Mesh()
    # The central carriage ramp and the two stair flights share the same collision grade.
    city.grade(-10.2, 10.2, -34, -18, 4, 0)
    city.grade(-48, 48, -110, -34, 4, 4)
    m.path(-48, 48, -110, -34, 4, "#e5d6c6", ROAD, paint.ROAD, .287)
    m.path(-4.51, 4.51, -34, -18, 4, "#c8bbc2", ROAD, paint.ROAD, .319, 0)
    for s in (-1, 1):
        m.block(s*29, -.7, -26, 38, 4.7, 16, "#c9b9ad", WALL, paint.STONE, .213)
        city.grade(min(s*10, s*48), max(s*10, s*48), -34, -18, 4, 4)
        city.obstacle(s*29, -18.24, 38, .77, 5.1)
        city.obstacle(s*10, -26, .36, 16, 4.8)
        for k in range(32):
            z, y = -18-k*.5, k*.125
            m.block(s*7.25, y-.065, z-.25, 5.51, .19, .5, "#e7d8c6", WALL, paint.STONE)
            t.block(s*7.25, y+.089, z-.018, 5.51, .038, .05, BONE)
        t.path(s*3.93-.15, s*3.93+.15, -34, -18, 4.015, GOLD, ROAD, y1=.015)
        for x in (4.39, 9.797):
            t.rod((s*x, .11, -18), (s*x, 4.11, -34), .18, STONE, WALL, 6)
        for j in range(5):
            z = -18-j*4
            x = 9.71*s
            m.block(x, j-.03, z, .825, .918, .846, STONE, WALL, paint.STONE)
            t.block(x, j+.857, z, 1, .14, 1, BONE)
            lantern(t, x, j+.99, z, 1.16)
            # The post reaches above eye level. Stop the camera in front
            # of the lantern when crossing the street at the top landing.
            city.obstacle(x, z, .87, .87, 2.45, y=j)
        for j, x in enumerate((13.73, 21.13, 28.53, 35.93, 43.33)):
            with local(m, t, x=x*s, y=4, z=-25.319, yaw=pi):
                house(city, m, t, 7.19, 9.62, 1+(j+int(s==1))%2, j+int(s==1)*3, False)
            for k in (-1, 1):
                t.block(x*s+3.31*k, 0, -17.9, .55, 4.29, .536, STONE, WALL, paint.STONE)
            t.band(x*s, 1.9, -17.917, 2.01, .261, BONE, WALL, 14, 0, pi, .16)
            t.disc(x*s, 2.48, -17.849, .972, "#ffffff", FACADE, 18, "relief")
            t.block(x*s, 4, -18.461, 7.41, .523, .75, STONE, WALL, paint.STONE)
            t.block(x*s, 4.5, -18.461, 7.42, .144, .818, BONE)
    city.batches("astral_steps", m, t)


def gatehouse(city):
    m, t = Mesh(), Mesh()
    with local(m, t, z=-39):
        arch(m, t, 5.24, 8.52, 4.65, 14.463, 4.64, .638, 24)
    m.block(0, 14.44, -41.32, 19.56, .482, 5.24, "#f5d6ae", WALL, paint.STONE)
    t.block(0, 14.87, -41.32, 19.63, .146, 5.27, GOLD, METAL)
    t.disc(0, 14.456, -38.41, 1.39, "#ffffff", FACADE, 24, "dial")
    t.band(0, 14.456, -38.28, 1.54, .234, GOLD, METAL, 24, depth=.717)
    for s in (-1, 1):
        base = tower_lobby(city,m,t,s*8.46,-40.71,"sentinel" if s<0 else "warden")
        m.block(s*8.92, base, -41.32, 7.36, 14.46-base, 4.64, "#e4d7bd", WALL, paint.STONE)
        for xx, ww in ((5.406,.347),(11.966,1.263)):
            m.block(s*xx,4,-41.32,ww,base-4,4.64,STONE,WALL,paint.STONE)
            city.obstacle(s*xx,-41.32,ww,4.64,base-4,y=4)
        with local(m, t, x=s*26.35, y=4, z=-41.32):
            p = city.rooms.add(t, 27.5, 4.64, 10.46, "watch" if s<0 else "mint")
            skin(m, 27.5, 4.64, 10.46, p, "#e4d7bd", paint.STONE)
        spire(m, t, s*8.46, -40.71, 4, 2.926, 12.61, 8.95, NAVY, True, True, base)
        t.block(s*5.36, 4, -41.32, .437, 4.54, 4.85, BONE)
        t.block(s*5.51, 8.494, -41.32, .863, .247, 5.1, GOLD, WALL)
        pennon(t, s*8.46, 14.97, -37.423, "blue", 5.21, 2.16)
        with local(t, x=s*8.46, z=-44, yaw=pi):
            pennon(t, 0, 14.77, 0, "red", 5.43, 2.13)
        for x in range(2, 40, 2):
            t.block(s*x, 14.46, -39.38, 1.163, 1.391, .82, BONE)
        for x in range(13, 39, 3):
            t.panel("lancet", s*x, 8.79, -38.962, 1.13, 3.78)
            with local(t, x=s*x, z=-43.7, yaw=pi):
                t.panel("lancet", 0, 8.79, 0, 1.13, 3.78)
        with local(m, t, x=s*30.42, y=4, z=-52.135, yaw=-s*pi/2):
            p = city.rooms.add(t, 16.99, 23.86, 7.6, "armory" if s<0 else "archive")
            skin(m, 16.99, 23.86, 7.6, p, STONE, paint.STONE)
            for x in (-6.77, -3.64, 3.64, 6.77):
                t.panel("tall", x, 1.68, 11.99, 2.117, 4.66)
                t.block(x*.747, 0, 12.05, .428, 7.636, .57, BONE)
        for z in (-47, -56):
            x = 5.97 if z == -56 else 6.82
            lantern(t, x*s, 4, z, 1.227)
            city.obstacle(x*s, z, .46, .46, 3.26, y=4, low=True)
    for z in (-40.61, -42.446):
        t.rod((0, 12.7, z), (0, 11.6, z), .041, BRONZE)
        t.jewel(0, 11.43, z, .31, .737, "#ffe793", LAMP, 6)
    city.batches("triumphal_arch", m, t)


def court(city):
    m, t = Mesh(), Mesh()
    with local(m, t, y=4, z=-51.95):
        mosaic(t, 0, .013, 0, 6.41)
        t.pool(0, 0, 7.67, (.058, .52, .87))
        m.cyl(0, .012, 0, 3.06, 2.85, .293, "#aa9587", WALL, 24, paint.STONE)
        m.cyl(0, .3, 0, 2.76, 2.82, .42, "#e5ccb1", WALL, 24)
        t.band(0, .816, 0, 2.95, .38, BONE, WALL, 24, depth=.198, flat=True)
        t.disc(0, .756, 0, 2.712, "#3093b6", FACADE, 32, flat=True)
        m.cyl(0, .71, 0, 1.15, .41, 1.86, BONE, WALL, 12)
        t.cyl(0, 2.35, 0, .427, 1.66, .64, "#eba664", WALL, 16)
        t.cyl(0, 2.96, 0, 1.73, 1.73, .196, BONE, WALL, 16)
        t.disc(0, 3.164, 0, 1.701, "#58bde9", WALL, 20, flat=True)
        t.cyl(0, 3.11, 0, .42, .172, .747, GOLD, METAL, 8)
        t.jewel(0, 4.92, 0, .736, 2.146, "#3bebff", ARC, 7)
        t.band(0, 4.957, .066, 1.52, .12, GOLD, METAL, 30, depth=.133)
        for a, _ in around(8):
            for i in range(9):
                def drop(k):
                    v = k/9
                    r = 1.64 + .708*v
                    return (r*sin(a), 3.203-2.478*v*v, r*cos(a))
                t.rod(drop(i), drop(i+1), .033+.025*i/9, "#a6f1ff", LAMP, 4)
    city.obstacle(0, -51.95, 5.91, 5.91, 2.83, y=4)
    city.batches("orrery", m, t)


def crown(city):
    astral_steps(city)
    gatehouse(city)
    court(city)
    palace(city)
