"""Meridian Heights. Reusable lift, landings and furnished sky floors."""
from math import cos, sin, pi, tau

import numpy as np

import asterfall_materials as paint
from asterfall_mesh import Mesh, local, rectangle, GOLD, INK, BONE, NAVY, METAL, WALL, LAMP, NEON, ARC
from asterfall_furnish import (
    frame, pendant, floor_art, OAK, WALNUT, IVORY, NIGHT, CHROME, BRASS, WINE, MINT, FLAME,
)
from asterfall_props import (
    sideboard, chair, stool, table, teacup, plate, bistro, book, books, bottle,
    plant, couch, display, BOOK_COLORS, BOTTLES,
)
from asterfall_modern import STEEL, PINK, PLUM, ICE, BLUE, TAN, SILVER, FRESH, fixture, courier, counter
from asterfall_homes import bed

def cab_center(plan):
    """The same shaft center is used for collision, scenery and travel."""
    if plan.w < 11:
        return 3.09, plan.d*.5-1.785
    return 4.48, 4.476


def cabin():
    """The cabin is a separate moving mesh. Doors retract into both jambs."""
    m = Mesh()
    m.block(0,.022,0,2.748,.047,2.756,STEEL)
    m.block(0,2.694,0,2.74,.139,2.759,INK)
    m.block(0,2.675,0,1.711,.027,1.914,IVORY,LAMP)
    m.disc(0,.072,0,.782,IVORY,WALL,24,"crest_room",True)
    m.block(1.34,.049,0,.094,2.644,2.761,STEEL)
    for side in (-1,1):
        m.block(0,.041,1.323*side,2.804,2.712,.11,STEEL)
        m.block(0,.918,1.2*side,2.31,.068,.071,GOLD,METAL)
        for x in (-1.177,1.165):
            m.block(x,.119,1.239*side,.087,2.42,.09,ICE,NEON)
        for x in (-.68,0,.68):
            m.block(x,.153,1.266*side,.651,2.318,.042,"#364472")
        with local(m,z=side*1.236,yaw=pi if side>0 else 0):
            m.block(0,1.133,0,1.882,1.112,.057,INK)
            m.panel("vista" if side<0 else "sunrise",0,1.185,.033,1.773,1.011,mat=NEON)
            for py in (1.147,2.209):
                m.block(0,py,.039,1.813,.028,.021,GOLD,METAL)
            m.block(0,.204,.014,2.18,.043,.039,ICE,NEON)
        m.block(-1.32,.014,side*1.142,.127,2.686,.535,INK)
        m.block(-1.249,.134,side*.917,.045,2.349,.058,GOLD,METAL)
    with local(m,x=1.279,yaw=-pi/2):
        m.face(0,.144,0,2.317,2.381,INK)
        m.panel("star_chart",-.267,.668,.047,1.321,1.321,mat=NEON)
        m.block(.799, .857,.034,.366,1.146,.089,NIGHT)
        for n in range(10):
            m.disc(.728+.144*(n%2),1.032+(n//2)*.154,.093,.037,ICE if n==0 else GOLD,NEON,8)
        m.face(.802,1.767,.089,.242,.123,FRESH,ARC)
        for y in (.244,2.276):
            m.face(0,y,.041,2.17,.029,GOLD,METAL)
    m.block(-1.353,2.499,0,.183,.291,2.734,INK)
    m.block(-1.343,.028,0,.224,.049,2.017,GOLD,METAL)
    travel = np.zeros((len(m.pos), 4), dtype=np.int16)
    for s in (-1,1):
        z = s*.464
        start = len(m.pos)
        m.block(-1.324,.035,z,.063,2.489,.933,"#536489",METAL)
        for k in (-1,1):
            m.block(-1.324+k*.034,.04,z+s*.367,.014,2.463,.044,ICE,NEON)
            for y in (.279,1.504,2.313):
                m.block(-1.324+k*.036,y,z,.012,.026,.912,GOLD,METAL)
        # The halves of the compass slide apart with the door leaves.
        tex, (u, v, right, bottom) = paint.panel("crest_room")
        mid = (right + u)*.5
        uv = rectangle(u if s>0 else mid, v, mid if s>0 else right, bottom)
        with local(m, x=-1.273, yaw=pi/2):
            x0, x1 = (-.632, -.004) if s>0 else (.004, .632)
            m.quad((x0,.831,0),(x1,.831,0),(x1,2.096,0),(x0,2.096,0),
                   uv,"#ffffff",NEON,tex)
            m.block(-s*.758,.338,0,.026,1.883,.016,GOLD,METAL)
            m.block(-s*.326,.611,0,.583,.028,.013,ICE,NEON)
            m.jewel(-s*.324,.619,.01,.067,.137,GOLD,METAL,4)
        panel = np.zeros((len(m.pos)-start,4), dtype=np.int16)
        for j, (_, _, pz) in enumerate(m.pos[start:]):
            panel[j,2] = s * round(32767 * min(.94, 1.39-s*pz))
        travel = np.vstack((travel,panel))
    m.packed_tangents = travel
    m.ambient = np.full(len(m.pos), 209, np.uint8)
    return m


def landing(m, central=False):
    """Fixed shaft returns leave a 1.74 m door and an unobstructed approach."""
    h = m.h
    x, z = (0, 0) if central else cab_center(m.p)
    yaw = pi/2 if central else 0
    with local(m,x=x,z=z,yaw=yaw):
        for s in (-1,1):
            m.block(.031,.01,1.445*s,2.882,h-.012,.135,NIGHT)
            m.solid(.033,1.445*s,2.882,.131,h-.01)
            m.block(-1.459,0,1.204*s,.157,h-.001,.695,STEEL)
            m.solid(-1.459,1.204*s,.16,.697,h)
            m.block(-1.564,.082,.939*s,.094,2.516,.093,ICE,NEON)
        m.solid(1.414,0,.151,2.898,h-.01)
        m.block(1.411,.05,0,.074,h-.051,2.892,STEEL)
        m.block(-1.461,2.521,0,.157,h-2.521,2.719,STEEL)
        bottom, top = (2.558, 2.948) if h < 3.5 else (2.649,3.381)
        for y in (bottom, top):
            m.block(-1.539,y,0,.087,.052,2.611,BRASS,METAL)
        with local(m,x=-1.571,yaw=-pi/2):
            m.panel("lift",0,bottom+.062,.022,1.775,top-bottom-.117,mat=NEON)
        if central:
            with local(m,x=1.472,yaw=pi/2):
                frame(m,"star_chart",0,1.173,0,1.76,1.756,INK,NEON)
        with local(m,x=-1.571,yaw=-pi/2):
            m.block(-1.257,1.105,.015,.183,.447,.088,NIGHT)
            for i in (-1,1):
                m.disc(-1.257,1.335+i*.091,.066,.048,ICE,ARC,8)
        m.light(-1.9,1.53,0,2.122,(.276,.922,1.4))


def panorama(m):
    """Clear sightline to the real city. The structural wall still stops movement."""
    z = -m.b+.205
    for side in (-1,1):
        m.block(side*(m.a-.688),0,z,1.397,4.,.147,STEEL)
        m.block(side*(m.a-1.397),.408,z,.139,3.225,.189,NIGHT)
        m.block(side*(m.a-1.318),.408,z+.111,.035,3.177,.027,ICE,NEON)
    m.block(0,0,z,9.842,.442,.159,STEEL)
    m.block(0,3.543,z,9.779,.457,.159,STEEL)
    for y in (.423,3.526):
        m.block(0,y,z+.064,9.892,.088,.329,NIGHT)
        m.block(0,y+.016,z+.234,9.902,.022,.023,BRASS,METAL)
    for x in (-2.411,2.411):
        m.block(x,.45,z,.088,3.146,.15,NIGHT)
    for y in (.785,2.964):
        m.block(0,y,z,9.744,.044,.123,CHROME,METAL)
    m.pane(0,.471,z,9.324,3.08)
    m.light(0,2.18,z+.08,7.44,(.61,.952,1.258))


def suite(m):
    # Partial-height sleeping and dressing alcove. Leave both ends of the
    # gallery open so the city view carries all the way to the entrance hall.
    with local(m,x=-3.76,z=4.703,yaw=pi):
        bed(m,0,0,PLUM,"quilt")
        for s in (-1,1):
            sideboard(m,1.477*s, -.691, .821, .71, .654, WALNUT, 1)
            pendant(m,1.477*s,3.98,-.667,2.411,.236,FLAME,True)
        frame(m,"sunrise",0,1.66,-1.153,2.026,1.29)
    m.block(-4.419,.038,2.258,3.05,2.947,.201,PLUM)
    m.solid(-4.419,2.258,3.05,.212,3)
    with local(m,x=-4.387,z=2.133,yaw=pi):
        display(m,0,1.207,0,2.516,1.413,"vista")
    floor_art(m,"plum",-3.389,-.123,4.318,4.129)
    with local(m,x=-3.587,z=-1.613):
        couch(m,0,0,3.71,PLUM,GOLD)
        table(m,0,1.476,2.276,1.192,.463,OAK,INK)
        book(m,.413,.471,1.369)
        teacup(m,-.267,.465,1.644)
    with local(m,x=5.471,z=-1.121,yaw=-pi/2):
        sideboard(m,0,0,5.183,.974,.692,STEEL,6,True,modern=True)
        for k in range(5):
            bottle(m,1.632-k*.287,.978,.023,BOTTLES[k])
        m.cyl(-1.688,.975,0,.319,.276,.317,NIGHT,METAL,12)
        m.cyl(-1.688,1.279,0,.298,.188,.064,CHROME,METAL,12)
        frame(m,"inlay",0,1.32,-.325,4.716,.691,STEEL)
        for i in (-1,1):
            m.block(i*1.217,2.275,-.128,2.381,1.06,.448,OAK)
            m.face(i*1.217,2.396,.101,2.29,.797,WALNUT)
            m.block(i*.172,2.594,.159,.05,.459,.084,GOLD,METAL)
    table(m,1.935,-1.983,1.787,2.328,.879,IVORY,STEEL)
    for s in (-1,1):
        chair(m,1.939,-1.983+1.512*s,pi if s>0 else 0,MINT,STEEL)
        plate(m,1.937,.881,-1.984+s*.778)
        teacup(m,2.413,.886,-1.983+s*.668)
    plant(m,1.931,.888,-1.983,.174,True,IVORY)
    pendant(m,1.933,3.942,-1.983,1.638,.367,FLAME,True)
    m.view("suite",(-.666,1.553,3.286),(.079,1.386,-4.272),72,1)


def conservatory(m):
    # Porcelain planters, a trellis and an indoor ornamental cherry.
    for side in (-1,1):
        for j in (-1,1):
            x, z = 4.859*side, -1.285+j*2.114
            m.block(x,.044,z,1.719,.511,3.719,IVORY)
            m.block(x,.534,z,1.748,.068,3.804,BRASS,METAL)
            m.block(x,.594,z,1.554,.073,3.612,"#513638")
            m.solid(x,z,1.74,3.746,1.174,camera=False)
            for k in range(7):
                a = k*2.399
                h = .668+(k%4)*.16
                xx, zz = x+sin(a)*.435,z+.473*(k-3)
                m.rod((xx,.58,zz),(xx,h+.52,zz),.027,"#41825a",WALL,4)
                for si in (-1,1):
                    m.ball(xx+.133*si,h+.224,zz,.245,.15,.166,
                           ("#82be50","#399568","#81daa5")[k%3],WALL,5,3)
                m.jewel(xx,h+.53,zz,.113,.246,("#ffd052","#ff698f",BONE)[k%3],WALL)
        for z in (-4.825,-1.295,2.224):
            m.block(side*5.777,.068,z,.104,3.767,.097,BRASS)
            m.rod((5.761*side,3.013,z),(3.671*side,3.932,z),.075,CHROME,METAL,5)
    x,z = -.245,-.454
    m.cyl(x,.044,z,1.26,1.423,.51,IVORY,WALL,16)
    m.cyl(x,.535,z,1.46,1.46,.079,GOLD,METAL,16)
    m.cyl(x,.609,z,1.331,1.331,.069,"#60ac68",WALL,16)
    m.solid(x,z,2.385,2.357,2.617)
    m.rod((x,.654,z),(x+.172,2.565,z),.156,WALNUT,WALL,7)
    for i in range(11):
        a = i*2.399
        r = 1.177-.079*i
        px,pz = x+r*cos(a),z+r*sin(a)
        y = 2.062+i*.144
        m.rod((x+.087,1.43+i*.075,z),(px,y,pz),.073,OAK,WALL,5)
        m.ball(px,y,pz,.78,.529,.711,("#fda4b2","#f68cb3","#ffdcc9")[i%3],WALL,7,5,.11)
    for i in range(19):
        a=i*2.399
        m.jewel(x+cos(a)*(1.934+.407*sin(a*7)),.079,z+sin(a)*1.937,.076,.065,"#ff80af",WALL)
    with local(m,x=-3.76,z=4.02,yaw=pi):
        couch(m,0,0,3.044,MINT,GOLD)
    m.view("conservatory",(2.046,1.613,3.887),(-.906,1.721,-1.705),73)


def recital(m):
    from asterfall_homes import piano
    m.block(0,.044,-3.769,7.86,.203,2.622,WALNUT,WALL,paint.TIMBER)
    m.block(0,.125,-2.433,7.856,.061,.092,GOLD,METAL)
    with local(m, y=.252, z=-4.236):
        piano(m)
        for s in (-1,1):
            x = 3.339*s
            m.block(x,0,0,.82,1.936,.688,INK)
            m.solid(x,0,.839,.69,1.936)
            for i in range(2):
                m.disc(x,.524+i*.882,.354,.343,STEEL,WALL,16)
                m.disc(x,.524+i*.882,.367,.229,NIGHT,WALL,16)
                m.disc(x,.524+i*.882,.374,.108,BRASS,METAL,12)
            u = s*1.892
            m.cyl(u,0,.851,.219,.213,.082,NIGHT,METAL,10)
            m.rod((u,0,.851),(u,1.301,.851),.028,CHROME)
            m.rod((u,1.301,.851),(u,1.49,.632),.068,INK)
            m.ball(u,1.495,.627,.083,.086,.093,CHROME,METAL,6,3)
    m.solid(0,-3.751,7.848,2.62,.23,camera=False)
    for s in (-1,1):
        for j in range(3):
            with local(m,x=s*5.813,z=(j-1)*3.266,yaw=-s*pi/2):
                frame(m,"wave" if j!=1 else "vinyl",0,1.021,0,2.089,1.817,INK,NEON)
            x = s*2.131
            if j<2:
                for k in (-1,0,1):
                    chair(m,x+.829*k,j*1.584-.469,pi,WINE,STEEL)
    floor_art(m,"runner",0,1.269,1.412,6.967)
    m.view("recital",(-.265,1.591,3.761),(0,1.765,-4.217),65,1)


def console(m, x, z, angle, i):
    glow = (PINK,ICE,FRESH)[i%3]
    with local(m,x=x,z=z,yaw=angle):
        m.solid(0,0,1.21,.957,2.24)
        m.block(0,.044,0,1.223,.77,.886,INK)
        m.block(0,.801,.176,1.224,.139,.976,PLUM)
        m.block(0,1.002,-.139,1.227,1.06,.586,NIGHT)
        m.panel(("racer","comet","garden_game")[i%3],0,1.069,.171,.999,.822,mat=NEON)
        m.block(0,2.021,0,1.223,.262,.874,STEEL)
        m.panel("sky_arcade_room",0,2.047,.445,.962,.205,mat=NEON)
        for side in (-1,1):
            m.block(side*.61,.072,-.027,.073,2.253,.965,STEEL)
            m.block(side*.587,.116,.462,.035,2.159,.027,glow,ARC)
        for k in range(3):
            m.cyl(.111+.14*k,.94,.464,.047,.045,.051,glow,NEON,8)
        m.cyl(-.264,.932,.434,.022,.021,.157,SILVER,METAL,6)
        m.ball(-.264,1.117,.434,.077,.077,.077,glow,NEON,6,4)
        m.face(0,.36,.452,.391,.211,STEEL)
        m.face(0,.44,.459,.17,.028,glow,NEON)
        stool(m,0,1.176,glow,.714)
        m.light(0,1.681,.69,2.61,(.37,.752,1.41))


def arcade(m):
    for side in (-1,1):
        for i in range(4):
            console(m,5.201*side,-4.274+1.749*i,-side*pi/2,i+(side>0))
        for y in (2.585,2.747):
            m.block(5.773*side,y,-1.611,.114,.072,6.892,PINK if side>0 else ICE,ARC)
    # Table arcade with an illuminated playing field.
    m.block(0,.111,-1.358,1.359,.653,2.83,PLUM)
    m.block(0,.752,-1.358,1.854,.132,3.376,NIGHT)
    m.path(-.876,.876,-2.995,.279,.892,"#264f85",NEON)
    m.path(-.876,.876,-1.379,-1.337,.896,ICE,NEON)
    m.band(0,.899,-1.358,.361,.028,IVORY,NEON,24,flat=True)
    m.solid(0,-1.358,1.879,3.405,.985,camera=False)
    for s,glow in ((-1,ICE),(1,PINK)):
        m.block(.934*s,.876,-1.358,.05,.101,3.399,glow,NEON)
        for r,y,h in ((.136,.895,.036),(.077,.931,.126)):
            m.cyl(.247*s,y,-1.358+s*1.117,r,r,h,glow,NEON,10)
    m.cyl(.136,.897,-1.053,.091,.092,.032,NIGHT,WALL,10)
    m.view("arcade_room",(-1.018,1.424,3.741),(-.384,1.375,-2.523),75,2)


def skylounge(m):
    floor_art(m,"ocean",0,-.415,7.088,6.064)
    for s in (-1,1):
        with local(m,x=3.19*s,z=-.534,yaw=-s*pi/2):
            couch(m,0,0,4.478,BLUE,BRASS)
            table(m,0,1.387,2.466,.811,.542,IVORY,INK)
            for i in (-1,0,1):
                if i:
                    teacup(m,.827*i,.546,1.379)
                else:
                    plant(m,0,.546,1.381,.152,True,WINE)
        with local(m,x=5.544*s,z=-1.173,yaw=-s*pi/2):
            for i in range(3):
                books(m,(i-1)*1.889,0,1.772,2.846,detail=False)
    with local(m,x=-2.56,z=5.431,yaw=pi):
        sideboard(m,0,0,5.362,1.04,.84,STEEL,6,True)
        frame(m,"album",0,1.41,-.412,1.434,1.442,BRASS)
        for s in (-1,1):
            for k in range(5):
                bottle(m,s*(.959+k*.311),1.046,.043,BOTTLES[k])
    m.band(0,3.474,-.328,1.896,.096,FLAME,ARC,36,depth=.121,flat=True)
    m.view("skylounge",(.67,1.359,4.171),(-.787,1.584,-2.456),71,2)


def floor(m):
    landing(m)
    for x in (-3.472,0,3.472):
        for z in (-3.717,.631):
            fixture(m,x,z,2.693,.353,ICE if m.kind in ("arcade_room","sky_office") else FLAME)
    for s in (-1,1):
        plant(m,s*5.209,.067,-5.27,.381,True,IVORY,True)
    with local(m,z=5.877,yaw=pi):
        panel = "sign_office" if m.kind == "sky_office" else "sky_"+m.kind
        frame(m,panel,0,1.421,0,2.839,.722,INK,NEON)
    if m.kind == "sky_office":
        courier(m)
        m.view("sky_office",(-.263,1.597,4.075),(.649,1.486,-3.445),70)
    else:
        dict(suite=suite, conservatory=conservatory, recital=recital,
             arcade_room=arcade, skylounge=skylounge)[m.kind](m)

def telescope(m,x,z,yaw):
    """Tripod, swivel, drawtube, focus ring, hood and coated objective."""
    with local(m,x=x,z=z,yaw=yaw):
        m.cyl(0,.044,0,.427,.407,.071,STEEL,METAL,12)
        for k in range(3):
            a = k*tau/3
            m.rod((.367*sin(a),.101,.367*cos(a)),(0,1.08,0),.044,BRASS,METAL,6)
        m.cyl(0,.904,0,.097,.097,.289,INK,METAL,10)
        m.cyl(0,1.173,0,.181,.177,.097,GOLD,METAL,10)
        m.rod((0,1.254,0),(0,1.464,0),.086,STEEL)
        def tube(z):
            return 0,1.403-z*.226,z
        for a,b,r,c,mat in ((.524,.36,.065,INK,METAL),(.369,.127,.089,GOLD,METAL),
                            (.131,-.519,.144,"#237399",METAL),(-.514,-.68,.189,BRASS,METAL),
                            (-.676,-.733,.164,ICE,NEON),(.14,.062,.157,GOLD,METAL)):
            m.rod(tube(a),tube(b),r,c,mat,12)
        m.disc(0,1.285,.524,.061,NIGHT,METAL,10)
        m.solid(0,0,.842,1.023,1.587)


def lookout(m):
    """Open observation deck inside the glazed ring above Meridian Station."""
    landing(m, True)
    m.disc(0,.05,0,6.472,"#bccde5",WALL,48,flat=True)
    m.quad((-6,m.h,-6),(6,m.h,-6),(6,m.h,6),(-6,m.h,6),rectangle(0,0,1,1),NIGHT,WALL)
    for r in (2.247,3.636,5.331):
        m.band(0,.061,0,r,.067,BRASS,METAL,48,flat=True)
        m.band(0,m.h-.021,0,r,.114,ICE,NEON,48,depth=.113,flat=True)
    for i in range(24):
        a = i*tau/24
        x,z = 5.617*sin(a),5.617*cos(a)
        m.cyl(x,.066,z,.049,.048,3.588,STEEL,METAL,6,cap=False)
        if i%3==0:
            m.jewel(4.671*sin(a),3.181,4.671*cos(a),.147,.617,FLAME,ARC)
        m.rod((x,1.008,z),(5.617*sin(a+tau/24),1.008,5.617*cos(a+tau/24)),.054,GOLD,METAL,6)
    for s in (-1,1):
        m.solid(4.849*s,0,.28,9,3.66)
        m.solid(0,s*4.416,10,.163,3.66)
        with local(m,x=s*3.856,yaw=-s*pi/2):
            counter(m,0,0,2.833,.914,ICE,STEEL)
            for i in (-1,1):
                display(m,.643*i,1.09,-.071,1.235,.646,"scanner" if i>0 else "star_chart")
            m.light(0,1.467,.172,3.424,(.61,.841,1.426))
        for t in (-1,1):
            telescope(m,2.872*s,2.726*t,-s*(pi*.76 if t>0 else pi*.24))
    m.view("lookout",(-3.964,1.773,1.236),(-.571,1.031,5.939),69,1)
    m.view("city_lights",(.841,1.806,3.883),(-.146,.218,10.328),70,2)
