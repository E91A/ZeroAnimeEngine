"""Two-level terrace homes. Loft rail, floor and stairs are all walkable volumes."""
from math import cos, sin, pi
import asterfall_materials as paint
from asterfall_mesh import local, rectangle, tint, GOLD, BRONZE, INK, BONE, STONE, NAVY, METAL, WALL, NEON, ARC
from asterfall_furnish import (
    frame, window, pendant, floor_art, WALNUT, CARAMEL, OAK, PINE, PLASTER,
    IVORY, NIGHT, CHROME, CYAN, COPPER, BRASS, WINE, VELVET, MINT, FLAME,
)
from asterfall_props import (
    sideboard, chair, stool, table, teacup, plate, bistro, book, manuscript, shelf, books,
    bottle, candle, plant, register, BOOK_COLORS, BOTTLES, PETALS, couch,
)
from asterfall_shops import oven, dress

UPPER = 3.04
COLORS = dict(hearth=WINE, studio=MINT, herbalist="#538248", weaver="#a14666", scholar=VELVET,
              songbird="#705282")


def loft(m, narrow=False):
    # The walk surface and the last tread meet at the front of the landing.
    z0, z1 = -1.02, 2.441
    xa, xb = (1.271 if narrow else 1.77), m.a-.223
    n = 18
    pitch = (z1-z0)/n
    m.block(0, UPPER-.193, (z0-m.b+.191)/2, m.w-.378, .193, m.b+z0-.191,
            OAK, WALL, paint.TIMBER, .56)
    m.block(0, UPPER-.219, z0-.059, m.w-.38, .234, .163, WALNUT)
    m.face(0, UPPER-.107, z0+.028, m.w-.38, .024, BRASS)
    # Thin slab for the camera. The open space below remains usable.
    m.solid(0, (z0-m.b+.196)/2-.151, m.w-.38, m.b+z0-.496, .108, UPPER-.314)
    m.grades.append((-m.a, m.a, -m.b, z0+.012, UPPER, UPPER))
    m.grades.append((xa-.043, xb+.18, z0, z1, UPPER, 0))
    rail = xa+.032
    for i in range(n):
        z, h = z0+pitch*(i+.5), UPPER*(n-i)/n
        m.block((xa+xb)/2, h-.198, z, xb-xa, .197, pitch+.008, WALNUT)
        m.block((xa+xb)/2, h-.054, z+.012, xb-xa+.044, .058, pitch+.032, OAK)
        if i%3==0:
            m.block(rail,h-.032,z,.081,.955,.081,PINE)
            m.block(rail,h+.74,z,.112,.104,.112,GOLD,METAL)
    for x in (rail, xb):
        m.rod((x,UPPER+.913,z0),(x,.91,z1),.072,WALNUT,WALL,6)
        m.rod((x,UPPER-.164,z0),(x,-.14,z1),.123,WALNUT,WALL,6)
    m.block(rail, .023, z1, .147, 1.017, .144, PINE)
    m.jewel(rail, 1.161,z1,.116,.274,GOLD)
    m.solid(rail,(z0+z1)/2,.118,z1-z0,UPPER+.93)
    # The closet closes off the underside. The low edge is a camera blocker too.
    m.block((xa+xb)/2,.048,-1.11,xb-xa,2.822,.189,WALNUT,WALL,paint.TIMBER)
    m.solid((xa+xb)/2,-1.11,xb-xa,.167,2.761)
    span = rail+xb
    center = (rail-xb)/2
    m.block(center,UPPER+.933,z0-.092,span,.097,.149,WALNUT)
    m.block(center,UPPER+.361,z0-.092,span,.071,.089,PINE)
    for i in range(19):
        x = rail-i*span/18
        m.block(x,UPPER,z0-.092,.065,.982,.065,PINE)
        if not i%3:
            m.block(x,UPPER+.813,z0-.092,.094,.091,.094,GOLD,METAL)
    m.solid(center,z0-.092,span,.113,1.151,UPPER)
    if narrow:
        return
    for x in (-2.544,-.522,.983):
        m.block(x,.044,-1.123,.175,2.932,.196,WALNUT,WALL,paint.TIMBER)
        m.solid(x,-1.123,.167,.19,2.99)
        m.block(x,2.526,-1.123,.241,.12,.246,BRASS,METAL)


def bed(m, x, z, color=WINE, cover="quilt", base=0):
    with local(m,x=x,z=z,y=base):
        m.block(0,.122,0,1.771,.241,2.227,WALNUT,WALL,paint.TIMBER)
        m.block(0,.34,0,1.713,.271,2.203,IVORY)
        m.block(0,.098,-1.051,1.82,1.009,.187,PINE,WALL,paint.TIMBER)
        m.block(0,1.023,-1.041,1.914,.103,.236,OAK)
        m.block(0,.478,.29,1.744,.198,1.665,color)
        floor_art(m,cover,0,.373,1.669,1.448,.683)
        m.block(0,.64,-.326,1.796,.075,.252,tint(color,1.333))
        for s in (-1,1):
            m.ball(s*.417,.659,-.684,.366,.16,.28,IVORY,WALL,9,5)
            m.block(.846*s,.044,.998,.139,.719,.141,PINE)
            m.jewel(.846*s,.815,.998,.109,.213,GOLD)
        m.solid(0,0,1.8,2.21,.77,camera=False)


def kitchen(m):
    sideboard(m,-1.428,-3.223,3.546,.878,.696,PINE,5,True)
    with local(m,x=-1.593,z=-3.537):
        for k in range(2):
            h = 1.488+.517*k
            m.block(0,h,.077,3.091,.087,.383,WALNUT)
            for i in range(6):
                x = (i-2.5)*.479
                if (i+k)%3:
                    bottle(m,x,h+.087,.116,BOTTLES[(k*2+i)%5],.961)
                else:
                    m.cyl(x,h+.086,.121,.092,.146,.181,IVORY,WALL,9)
                    m.cyl(x,h+.266,.121,.147,.147,.046,COPPER,METAL,9)
    for k in range(2):
        plate(m,-2.542+.607*k,.883,-3.179, k==1)
    plant(m,-.047,.888,-3.127,.142,True,MINT)
    m.cyl(-1.106,.882,-3.202,.202,.253,.235,COPPER,METAL,12)
    m.cyl(-1.106,1.104,-3.202,.271,.124,.088,BRASS,METAL,12)
    m.cyl(-1.106,1.18,-3.202,.046,.054,.083,WALNUT,WALL,9)
    with local(m,x=3.248,z=-2.277,yaw=-pi/2):
        sideboard(m,0,0,1.916,1.814,.612,MINT,3)
    pendant(m,-1.63,2.849,-2.071,.527,.179)


def piano(m):
    m.solid(0,0,1.714,.62,1.375)
    m.block(0,.038,-.136,1.717,1.364,.363,NIGHT)
    m.block(0,.77,.097,1.733,.084,.524,INK)
    m.block(0,1.398,-.136,1.794,.08,.428,WALNUT)
    floor_art(m,"keys",0,.19,1.631,.315,.861)
    for s in (-1,1):
        m.block(.793*s,.052,.203,.093,.747,.097,WALNUT)
    m.face(0,1.073,.063,1.398,.028,GOLD)
    m.panel("folio",0,.886,.078,.678,.41,mat=WALL)
    stool(m,0,.855,VELVET)


def workroom(m, color):
    with local(m, x=-2.976, z=.102, yaw=pi/2):
        kind = m.kind
        if kind == "hearth":
            oven(m,0,0)
        elif kind == "scholar":
            books(m,0,-.224,1.861,2.637)
        elif kind == "weaver":
            dress(m,-.32,.004,color)
            dress(m,.637,.042,VELVET)
        elif kind == "songbird":
            piano(m)
        elif kind == "studio":
            for x in (-.465,.465):
                m.rod((x,.048,.327),(x*.227,2.361,-.173),.054,PINE,WALL,5)
            m.rod((0,.048,-.431),(0,2.362,-.173),.055,PINE,WALL,5)
            m.block(0,.713,.188,1.354,.123,.307,WALNUT)
            frame(m,"sunrise",0,.924,.175,1.225,1.19)
            m.solid(0,0,1.384,.638,2.077)
        else:
            shelf(m,0,-.171,1.862,2.303,3)
            for i in range(9):
                plant(m,(i%3-1)*.579,.144+i//3*.696,-.134,.135,i%3!=0,BOOK_COLORS[i%7])
        if kind not in ("hearth","scholar","studio"):
            frame(m,"vista",0,2.357,-.407,1.638,1.319)
    # A clear lane from the front door to the kitchen and the staircase.
    table(m,-1.794,2.073,1.39,.864)
    chair(m,-2.783,2.084,pi/2,color)
    chair(m,-1.812,1.247,pi,color)
    if m.kind in ("scholar","studio"):
        manuscript(m,-1.793,.833,2.061)
        book(m,-1.447,.834,2.275,MINT)
    else:
        plate(m,-1.805,.835,2.004)
        teacup(m,-1.35,.833,2.046)
    candle(m,-2.21,.832,2.215)
    with local(m,yaw=pi):
        for s in (-1,1):
            window(m,s*2.193,1.046,-3.531,1.503,1.721,color)
    # Use the sill so the turn around the newel remains clear in narrow homes.
    plant(m,2.047,1.041,3.407,.129,True,color)
    with local(m, x=3.5, yaw=-pi/2):
        frame(m,"maproom" if m.kind=="scholar" else "vista",.317,3.639,0,2.316,1.623)


def mantel_clock(m, x, y, z, color):
    """Wall clock over the writing table, with a brass pendulum and a glazed face."""
    with local(m,x=x,y=y,z=z):
        m.block(0,-.789,.058,.493,.927,.132,WALNUT,WALL,paint.TIMBER)
        m.face(0,-.742,.126,.352,.59,color)
        m.block(0,-.823,.082,.588,.084,.173,OAK)
        m.block(0,-.741,.081,.54,.028,.157,BRASS,METAL)
        m.rod((0,-.231,.152),(.041,-.601,.152),.011,GOLD)
        m.disc(.041,-.601,.158,.099,GOLD,METAL,14)
        m.disc(.041,-.601,.164,.063,COPPER,METAL,14)
        m.band(0,0,.177,.418,.078,PINE,WALL,24,depth=.159)
        m.band(0,0,.182,.372,.036,BRASS,METAL,24)
        m.disc(0,0,.173,.337,IVORY,WALL,24,"dial")
        m.jewel(0,.468,.084,.07,.196,GOLD)


def writing_desk(m, color):
    table(m,2.078,-3.129,1.914,.728,.846,y=UPPER)
    manuscript(m,1.887,UPPER+.847,-3.123)
    plant(m,2.72,UPPER+.847,-3.125,.137,False,MINT)
    chair(m,1.31,-2.43,pi,color,y=UPPER)
    mantel_clock(m,2.163,5.301,-3.593,color)
    with local(m,x=2.354,y=UPPER+.847,z=-3.184):
        m.cyl(0,0,0,.072,.089,.092,NIGHT,WALL,8)
        m.cyl(0,.088,0,.085,.044,.033,CHROME,METAL,8)
        m.cyl(0,.122,0,.053,.054,.03,BRASS,METAL,8)
        m.rod((0,.145,0),(.091,.461,-.041),.008,IVORY)
        for i,s in enumerate((-1,1)):
            for k in range(3):
                y0 = .238+.057*k
                a = ((y0-.145)*.289, y0, -.017*k)
                b = (a[0]+s*(.047-.006*k), y0+.045, a[2]-.031)
                c = (b[0]+.012, y0+.093, b[2]-.005)
                d = (a[0]+.027, y0+.094, a[2]-.02)
                m.quad(a,b,c,d,rectangle(0,0,1,1),IVORY if i else "#f2c578",WALL,doublesided=True)
    for k,c in enumerate((color,OAK,NAVY)):
        book(m,1.331,UPPER+.847+.099*k,-3.227,c,.09*k-.053)


def bedside_hanging(m, color):
    motif = dict(hearth="royal",studio="sunrise",weaver="rosewall",songbird="crest_room",
                 herbalist="celadon",scholar="star_chart")[m.kind]
    with local(m,x=-3.516,z=-1.944,y=4.041,yaw=pi/2):
        m.rod((-.771,1.563,.039),(.771,1.563,.039),.026,PINE)
        m.panel(motif,0,.083,.045,1.115,1.382,mat=WALL)
        for side in (-1,1):
            m.jewel(side*.793,1.564,.039,.061,.16,BRASS)
            m.block(side*.517,.066,.049,.097,1.515,.037,color)
            m.block(side*.528,.063,.071,.014,1.417,.014,GOLD)
        m.rod((-.612,.079,.049),(.612,.079,.049),.022,GOLD)
        for i in range(-4,5):
            m.jewel(i*.121,.014,.049,.022,.129,BRASS)


def home(m):
    color = COLORS[m.kind]
    loft(m)
    kitchen(m)
    workroom(m,color)
    bed(m,-2.109,-2.329,color, "runner" if m.kind=="hearth" else "quilt",UPPER)
    sideboard(m,-.636,-3.081,.781,.692,.613,CARAMEL,1,y=UPPER)
    candle(m,-.636,UPPER+.693,-3.059)
    window(m,-2.094,4.291,-3.505,1.793,1.43,color)
    frame(m,"sunrise" if m.kind=="studio" else "vista",.001,4.563,-3.551,1.322,.988)
    writing_desk(m,color)
    bedside_hanging(m,color)
    floor_art(m,"ocean",.57,-1.988,2.839,1.091,UPPER+.008)
    for x,z,drop in ((-.96,1.488,2.356),(.39,-2.326,.827)):
        pendant(m,x,6.097,z,drop,.327)
    # Side-wall reading lights.
    for s in (-1,1):
        m.rod((3.521*s,2.917,1.342),(3.174*s,2.917,1.342),.035,BRASS)
        pendant(m,3.174*s,2.926,1.342,.337,.157)
    if m.kind=="hearth":
        m.view("house",(.12,1.699,3.355),(-.143,2.249,-1.691),72,1)
        m.view("bedroom",(2.841,4.646,-1.514),(-1.679,4.105,-2.291),56)
    if m.kind=="studio":
        m.view("studio",(1.283,1.529,2.869),(-2.446,1.558,-.186),63)
