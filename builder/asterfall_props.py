"""Meters-scale furniture, shop fittings and tabletop props."""
from math import cos, sin, pi, tau

import asterfall_materials as paint
from asterfall_mesh import (
    local, around, rectangle, tint, GOLD, BRONZE, INK, BONE, STONE, WOOD, NAVY,
    METAL, WALL, ROAD, LAMP, FACADE, NEON, ARC, WHITE,
)
from asterfall_furnish import (
    frame, floor_art, WALNUT, CARAMEL, OAK, PINE, PLASTER, IVORY,
    NIGHT, CHROME, CYAN, COPPER, BRASS, WINE, VELVET, MINT, FLAME,
)

BOOK_COLORS = ("#1c6970", "#ac453e", "#62456a", "#34558a", "#ab8248", "#ebd9b2", "#468763")
PETALS = ("#ffac34", "#fff1bd", "#ff6889", "#c695ff", "#ed4871")
BOTTLES = ("#326c53", "#8e3633", "#b56331", "#288b92", "#455d88")


def sideboard(m, x, z, w, height, d=.65, color=PINE, drawers=3, stone=False, y=0, modern=False):
    """Recessed panels, bevel line, brass pulls and contrasting counter surface."""
    top = IVORY if stone else OAK
    frame_col = INK if modern else WALNUT
    with local(m, x=x, z=z, y=y):
        m.block(0, .057, 0, w-.069, height-.137, d-.059, frame_col)
        m.block(0, .035, 0, w, .102, d, frame_col)
        m.block(0, height-.084, 0, w+.106, .084, d+.11, top, WALL,
                paint.STONE if stone else paint.TIMBER, .51)
        m.block(0, height-.117, 0, w+.054, .035, d+.064, CHROME if modern else BRASS, METAL)
        for i in range(drawers):
            u, fw = w*((i+.5)/drawers-.5), w/drawers-.067
            m.face(u, .161, d*.5+.002, fw, height-.31, color, WALL,
                   paint.LIME if modern else paint.TIMBER)
            m.face(u, .197, d*.5+.009, fw-.112, height-.38, tint(color, 1.15))
            m.block(u, height-.284, d*.5+.022, min(.189, fw*.41), .046, .083, CHROME if modern else GOLD, METAL)
        m.solid(0, 0, w+.076, d+.083, height, camera=height>1.17)


def stool(m, x, z, color=WINE, height=.51):
    m.cyl(x,.047,z,.23,.163,.07,INK,METAL,8)
    m.cyl(x,.11,z,.067,.041,height-.17,BRASS,METAL,7,cap=False)
    m.cyl(x,height-.079,z,.25,.23,.084,color,WALL,9)
    m.solid(x,z,.391,.391,height,camera=False)


def chair(m, x, z, yaw=0, color=WINE, wood=WALNUT, y=0):
    """The occupied side faces +Z."""
    with local(m, x=x, z=z, y=y, yaw=yaw):
        m.block(0, .452, 0, .527, .071, .496, wood)
        m.block(0, .516, .012, .514, .077, .425, color)
        for s in (-1, 1):
            m.block(s*.207, .047, .191, .066, .411, .066, wood)
            m.block(s*.207, .047, -.209, .066, 1.049, .066, wood)
            m.block(s*.207, 1.076, -.209, .081, .054, .081, BRASS, METAL)
        m.block(0, .733, -.211, .416, .275, .046, color)
        m.block(0, 1, -.211, .508, .074, .089, wood)
        m.solid(0, 0, .51, .49, 1.087, camera=False)


def couch(m, x, z, w, color=VELVET, accent=GOLD, y=0):
    with local(m, x=x, y=y, z=z):
        m.block(0, .11, 0, w-.14, .29, .804, INK)
        m.block(0, .187, 0, w, .269, .915, tint(color, .79))
        m.block(0, .319, -.37, w-.086, .726, .184, color)
        n = max(2, round(w/.786))
        for i in range(n):
            u = (w-.217)*((i+.5)/n-.5)
            m.block(u,.429,.083,(w-.217)/n-.014,.126,.742,tint(color, 1.12))
            m.block(u,.56,-.256,(w-.217)/n-.026,.411,.138,color)
            m.block(u,.539,.429,(w-.217)/n-.012,.019,.067,tint(color, 1.46))
        for s in (-1,1):
            m.block(s*(w/2-.078),.34,0,.166,.417,.91,color)
            m.ball(s*(w/2-.394),.77,-.098,.246,.254,.166,accent,WALL,7,4)
        m.solid(0,0,w,.927,1.04,camera=False)


def table(m, x, z, w=1.46, d=.82, height=.828, top=OAK, legs=WALNUT, y=0):
    with local(m, x=x, z=z, y=y):
        m.block(0, height-.09, 0, w, .09, d, top, WALL, paint.TIMBER, .747)
        m.block(0, height-.164, 0, w-.083, .079, d-.083, legs)
        for sx in (-1, 1):
            for sz in (-1, 1):
                m.block((w*.5-.125)*sx, .04, (d*.5-.114)*sz, .103, height-.138, .093, legs)
        m.solid(0, 0, w, d, height, camera=False)


def teacup(m, x, y, z, color=IVORY):
    m.cyl(x, y, z, .082, .132, .025, color, WALL, 10)
    m.cyl(x, y+.024, z, .062, .091, .117, color, WALL, 9)
    m.cyl(x, y+.129, z, .092, .092, .014, BRASS, METAL, 9)
    m.disc(x, y+.145, z, .081, "#632a23", WALL, 10, flat=True)
    m.band(x+.093, y+.089, z+.006, .052, .017, color, WALL, 8, -pi/2, pi/2, .024)


def plate(m, x, y, z, food=True):
    m.cyl(x, y, z, .164, .224, .034, IVORY, WALL, 12)
    m.band(x, y+.038, z, .221, .017, GOLD, METAL, 12, flat=True)
    if food:
        m.ball(x, y+.078, z, .124, .068, .117, "#f5b444", WALL, 7, 3)
        m.ball(x-.054, y+.128, z, .066, .038, .046, "#cf3e27", WALL, 6, 3)


def bistro(m, x, z, color=WINE, modern=False):
    m.cyl(x,.052,z,.295,.22,.102, INK,METAL,9)
    m.cyl(x,.12,z,.086,.055,.673,BRASS,METAL,8)
    m.cyl(x,.758,z,.565,.57,.062,IVORY if modern else OAK,WALL,16)
    m.cyl(x,.729,z,.56,.564,.033,INK if modern else WALNUT,WALL,16)
    m.solid(x,z,1.014,1.014,.82,camera=False)
    for s in (-1, 1):
        chair(m,x,z+.884*s,pi if s>0 else 0,color,INK if modern else WALNUT)
        teacup(m,x+.104*s,.82,z+s*.324)
    bottle(m,x-.21,.82,z,MINT,.87)


def book(m, x, y, z, color=NAVY, yaw=.134):
    with local(m, x=x, y=y, z=z, yaw=yaw):
        m.block(0, .01, 0, .319, .073, .246, IVORY)
        m.block(0, 0, 0, .336, .019, .255, color)
        m.block(0, .081, 0, .336, .019, .255, color)
        m.block(0, 0, .119, .337, .099, .032, color)
        m.face(0, .044, .137, .193, .023, GOLD, METAL)


def manuscript(m, x, y, z, yaw=0):
    with local(m, x=x, y=y, z=z, yaw=yaw):
        m.block(0, 0, 0, .713, .047, .421, WINE)
        m.block(0, .043, 0, .679, .087, .4, IVORY)
        floor_art(m,"folio",0,0,.682,.404,.131)
        m.block(.019,.126,.184,.023,.009,.197,WINE)


def shelf(m, x, z, w, height, rows=4, depth=.432, color=PINE, y=0, solid=True):
    with local(m, x=x, y=y, z=z):
        m.block(0, .042, -depth*.5+.031, w-.07, height-.056, .064, tint(color, .52))
        for s in (-1,1):
            m.block(s*(w*.5-.043), .036, 0, .089, height-.029, depth, color)
        m.block(0, height-.076, 0, w+.086, .077, depth+.065, color)
        for k in range(rows):
            by = .139+(height-.216)*k/rows
            m.block(0, by-.081, .01, w-.113, .081, depth-.008, color)
            m.face(0, by-.03, depth*.5+.019, w-.139, .021, tint(color, 1.48))
        if solid:
            m.solid(0, 0, w+.026, depth, height)
    return [.139+y+(height-.216)*k/rows for k in range(rows)]


def books(m, x, z, w=1.6, h=2.31, y=0, detail=True, color=PINE):
    n = max(3, round(h/.489))
    with local(m, x=x, z=z, y=y):
        levels = shelf(m, 0, 0, w, h, n, color=color)
        for k, by in enumerate(levels):
            if not detail or (k%3==2 and k!=2):
                tex, (a,b,c,d) = paint.panel("stacks")
                top = b+(d-b)*(k%5)/5
                m.quad((.09-w/2,by,.137),(w/2-.09,by,.137),
                       (w/2-.09,by+(h-.216)/n-.073,.137),(.09-w/2,by+(h-.216)/n-.073,.137),
                       rectangle(a,top,c,top+(d-b)*.19),IVORY,WALL,tex)
                continue
            count = max(4, round((w-.24)/.131))
            for j in range(count):
                color = m.rng.choice(BOOK_COLORS)
                thick = (w-.233)/count
                up = ((h-.216)/n-.087)*m.rng.uniform(.647,.988)
                u = (w-.233)*((j+.5)/count-.5)
                d = m.rng.uniform(.24,.336)
                m.block(u,by,0,thick-.006,up,d,color)
                m.face(u,by+.039,d*.5+.004,thick-.021,.017,GOLD)
                if j%3!=0:
                    m.face(u,by+up-.064,d*.5+.005,thick-.018,.023,IVORY)


def bottle(m,x,y,z,color=MINT,scale=1):
    r = .083*scale
    m.cyl(x,y,z,r,r,.204*scale,color,WALL,7,cap=False)
    m.cyl(x,y+.204*scale,z,r,r*.44,.063*scale,color,WALL,7,cap=False)
    m.cyl(x,y+.267*scale,z,r*.44,r*.44,.093*scale,color,WALL,7,cap=False)
    m.cyl(x,y+.35*scale,z,r*.49,r*.48,.038*scale,GOLD,METAL,6)
    m.face(x,y+.044*scale,z+r*.984,.104*scale,.101*scale,IVORY)


def candle(m,x,y,z,size=.28):
    m.cyl(x,y,z,.097,.083,.061,BRASS,METAL,7)
    m.cyl(x,y+.047,z,.05,.05,size,IVORY,WALL,7)
    m.jewel(x,y+.091+size,z,.043,.15,FLAME,ARC)
    m.light(x,y+.12+size,z,1.59,(1.27,.64,.18))


def plant(m, x, y, z, r=.257, flowers=False, pot=IVORY, solid=False):
    """A faceted planter with paired folded leaves. R is the pot radius."""
    m.cyl(x,y,z,r*.72,r,1.52*r,pot,WALL,9)
    m.cyl(x,y+r*1.35,z,r*1.05,r*1.04,.164*r,BRASS,METAL,9)
    m.disc(x,y+r*1.521,z,r*.921,WALNUT,WALL,9,flat=True)
    base = (x,y+r*1.51,z)
    for i, (a,_) in enumerate(around(11)):
        c,s = cos(a),sin(a)
        rise = r*(2.14+.62*sin(i*3.94))
        spread = r*(1.16+.48*sin(i*1.66))
        joint = (x+c*spread*.532,base[1]+rise*.87,z+s*spread*.532)
        end = (x+c*spread,base[1]+rise*(.842 if i%2 else 1.26),z+s*spread)
        for direction in (-1,1):
            q = (joint[0]+s*r*.316*direction,joint[1]-.33*r,joint[2]-c*r*.316*direction)
            color = ("#478548","#3d9572","#85b443","#477442")[(i+direction)%4]
            m.quad(base, joint, end, q, rectangle(0,0,1,1), color, WALL, doublesided=True)
        if flowers and i%2==0:
            m.ball(*end,r*.427,r*.461,r*.43,PETALS[(i//2)%5],WALL,5,3)
            m.jewel(end[0],end[1]+.28*r,end[2],r*.23,r*.58,FLAME)
    if solid:
        m.solid(x,z,r*2.15,r*2.15,r*3.9,y,r>.32)


def display(m,x,y,z,w,h,motif="scanner",body=INK):
    m.block(x,y,z,w,h,.101,body)
    m.panel(motif,x,y+.042,z+.056,w-.102,h-.082,mat=NEON)
    m.face(x,y+.011,z+.056,w*.122,.014,CYAN,ARC)


def register(m,x,y,z,modern=False):
    if modern:
        m.block(x,y,z,.356,.033,.297,INK)
        m.block(x,y+.028,z,.058,.24,.093,CHROME,METAL)
        display(m,x,y+.223,z,.493,.309)
        m.block(x+.332,y,z+.118,.183,.081,.271,NAVY)
        m.face(x+.332,y+.046,z+.259,.114,.019,CYAN,ARC)
    else:
        m.block(x,y,z,.416,.193,.34,WALNUT)
        m.block(x,y+.18,z-.048,.394,.153,.218,BRASS,METAL)
        m.face(x,y+.207,z+.068,.302,.093,INK)
        for i in range(5):
            m.cyl(x+(i-2)*.064,y+.188,z+.114,.024,.024,.037,BRASS,METAL,6)
            m.face(x+(i-2)*.056,y+.237,z+.074,.031,.038,IVORY)
        m.block(x,y+.071,z+.172,.122,.043,.048,GOLD,METAL)
