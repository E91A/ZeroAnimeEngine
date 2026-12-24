"""Occupied floors above Glass Quay storefronts.

The lift opens onto the same clear cross-corridor on each floor. The front
window looks down onto the live avenue, with bookcases, beds and studios
fitted to the room on the other side of the corridor.
"""
from math import pi, sin

import asterfall_materials as paint
from asterfall_mesh import local, INK, GOLD, METAL, WALL, LAMP, NEON, ARC
from asterfall_furnish import (
    floor_art, frame, pendant, CHROME, BRASS, OAK, IVORY, NIGHT, WINE, MINT, FLAME, WALNUT,
)
from asterfall_heights import landing
from asterfall_modern import (
    fixture, led, counter, stocked, PORCELAIN, ICE, PINK, PLUM, GRAPHITE, TAN, SILVER, BLUE, FRESH, STEEL, SKY,
)
from asterfall_props import (
    couch, book, books, plant, bottle, bistro, display, teacup, table, chair, stool, sideboard,
    BOTTLES, BOOK_COLORS,
)
from asterfall_homes import bed
from asterfall_shops import tart


def wall_finish(m, w, z):
    """Layer dado, wall rails, accent strips and a continuous picture rail."""
    warm = m.kind in ("guest","study","salon")
    if warm:
        rail,accent = WALNUT, BRASS
        fill = dict(guest="#996251", study="#39516c", salon="#864e51")[m.kind]
        n = max(4, round(w/.904))
        m.face(0,.141,z+.017,w,.747,fill,WALL,paint.TIMBER,.443)
        for i in range(1,n):
            x = w*(i/n-.5)
            m.face(x,.137,z+.036,.049,.76,rail)
        m.block(0,.819,z+.053,w,.077,.128,rail)
        m.face(0,.846,z+.119,w,.023,accent,METAL)
        m.block(0,m.h-.301,z+.057,w,.086,.129,rail)
        m.face(0,m.h-.284,z+.125,w,.028,accent,METAL)
    else:
        studio = m.kind=="recording"
        m.face(0,.142,z+.017,w,.82,GRAPHITE if studio else "#75b2bc")
        m.block(0,.938,z+.039,w,.054,.083,INK if studio else SILVER)
        m.face(0,.831,z+.027,w,.061,PINK if studio else IVORY,NEON if studio else WALL)
        if studio:
            for i in range(1, round(w/.6)):
                x = w*(i/round(w/.6)-.5)
                m.face(x,.996,z+.018,.031,m.h-1.304,"#404960")


def shop_window(m, z):
    """Interior face of the street wall in a frame looking toward -Z."""
    left, right = -1.26, 4.25
    center = (left+right)*.5
    trim = WALNUT if m.kind in ("guest", "study", "salon") else INK
    for a,b in ((-m.a, left), (right, m.a)):
        m.block((a+b)*.5, 0, z, b-a, m.h, .139, PORCELAIN)
    for y,h in ((0,.624),(3.079,m.h-3.078)):
        m.block(center,y,z,right-left,h,.147,trim)
    for y in (.586,3.023):
        m.block(center,y,z+.035,right-left+.142,.108,.327,trim)
        m.block(center,y+.033,z+.201,right-left+.144,.035,.026,BRASS,METAL)
    for i in range(5):
        x = left+(right-left)*i/4
        m.block(x,.59,z,.084 if i%4 else .169,2.519,.144,trim)
    m.block(center,2.604,z,right-left,.041,.086,trim)
    if m.kind not in ("clinic","recording"):
        for x in (left+.141, right-.118):
            for i in (-1,0,1):
                m.cyl(x+.107*i,.285,z+.144,.092,.057,3.143,
                      (WINE,"#d35862","#992349")[i+1],WALL,6)
            m.block(x,1.176,z+.13,.408,.087,.197,BRASS,METAL)
    m.pane(center,.65,z,right-left,2.41)
    m.light(center,1.71,z+.137,6.356,(.631,1.,1.24))


def basin(m,x,z):
    sideboard(m,x,z,1.491,.882,.722,BLUE,2,True,modern=True)
    m.cyl(x,.88,z+.031,.241,.315,.13,IVORY,WALL,12)
    m.disc(x,1.011,z+.031,.241,"#97cbde",WALL,12,flat=True)
    m.cyl(x,.881,z-.243,.037,.036,.419,CHROME,METAL,8)
    m.rod((x,1.281,z-.243),(x,1.281,z+.02),.038,CHROME,METAL,6)
    m.rod((x,1.281,z+.02),(x,1.195,z+.02),.035,CHROME,METAL,6)
    for s in (-1,1):
        m.cyl(x+s*.176,.884,z-.249,.044,.049,.112,CHROME,METAL,6)
        m.disc(x+s*.176,.999,z-.249,.043,BLUE if s<0 else WINE,WALL,6,flat=True)
    bottle(m,x+.516,.884,z,SKY,.87)
    m.block(x,1.384,z-.317,1.208,1.26,.072,INK)
    m.panel("glass",x,1.428,z-.277,1.127,1.174)
    led(m,x-.643,1.38,z-.318,.036,ICE,.113,1.241)


def bath(m):
    """Tiled en suite. Walk between the screen and the vanity."""
    z = -m.b+.671
    m.path(.746,4.729,-m.b+.2,-1.521,.061,"#b7dcee",WALL,paint.STONE,.672)
    for x,xw in ((1.317,1.219),(3.941,1.58)):
        m.block(x,.052,-1.462,xw,m.h-.057,.164,PORCELAIN,WALL,paint.STONE)
        m.solid(x,-1.462,xw,.161,m.h)
    m.block(.74,.026,-3.337,.162,m.h-.031,3.885,PORCELAIN,WALL,paint.STONE)
    m.solid(.74,-3.337,.169,3.885,m.h)
    for x in (1.937,3.167):
        m.block(x,.071,-1.451,.104,2.584,.209,INK)
    m.block(2.535,2.544,-1.455,1.215,1.113,.206,SILVER)
    basin(m,2.641,z)
    m.cyl(1.37,.079,z+.351,.237,.328,.372,IVORY,WALL,12)
    m.disc(1.37,.454,z+.351,.221,"#abbad1",WALL,12,flat=True)
    m.block(1.37,.329,z-.113,.687,.509,.363,IVORY)
    m.block(1.37,.834,z-.113,.736,.059,.401,IVORY)
    m.solid(1.37,z+.231,.741,1.169,.913,camera=False)
    # Shower controls and frosted stripe screen.
    x = 4.293
    m.block(x,.061,-2.62,.811,.134,1.913,IVORY)
    m.block(x,.196,-2.511,.067,2.27,.064,CHROME,METAL)
    m.cyl(x,2.421,-2.511,.198,.087,.087,CHROME,METAL,9)
    for s in (-1,1):
        m.cyl(x+.122*s,1.036,-2.511,.062,.066,.094,CHROME,METAL,7)
    for j in range(6):
        m.block(3.802,.308+j*.285,-2.215,.041,.214,1.176,"#96d0d5")
    for v in (-1.771,-2.824):
        m.block(3.797,.133,v,.057,2.176,.059,CHROME,METAL)
    m.solid(3.808,-2.282,.067,1.185,2.231)
    m.solid(x,-2.511,.226,.277,2.466)
    m.rod((x,2.241,-2.511),(4.697,2.241,-2.511),.042,CHROME,METAL,6)
    m.rod((x,.417,-2.511),(4.697,.417,-2.511),.042,CHROME,METAL,6)
    floor_art(m,"ocean",2.623,-3.497,1.107,.688,.073)
    with local(m,x=.933,z=-2.998,yaw=pi/2):
        m.rod((-.616,1.688,0),(.616,1.688,0),.029,CHROME,METAL,8)
        for s in (-1,1):
            m.block(s*.281,.966,-.012,.476,.743,.094,IVORY if s<0 else SKY)
            m.face(s*.281,1.017,.043,.461,.037,BLUE if s<0 else IVORY)
            m.rod((s*.583,1.688,0),(s*.583,1.688,-.118),.034,CHROME,METAL,6)
    for i in range(3):
        m.block(1.271,.98+.117*i,-1.769,.689,.111,.24,IVORY if i!=1 else SKY)
    m.block(1.271,.914,-1.747,.817,.076,.336,INK)
    m.view("bath", (2.546,1.55,-1.001), (2.441,1.124,-4.41), 72)


def guest(m, small):
    z = -m.b+1.513
    floor_art(m,"plum",-2.765,z+.833,3.451,2.647)
    bed(m,-2.799,z,WINE)
    for x in (-4.146,-1.484):
        sideboard(m,x,z-.579,.739,.629,.643,WALNUT,1)
        m.cyl(x,.633,z-.579,.106,.066,.288,BRASS,METAL,6)
        m.cyl(x,.919,z-.579,.212,.147,.289,FLAME,LAMP,9)
        m.light(x,1.091,z-.57,2.79,(1.187,.564,.219))
    frame(m,"vista",-2.839,1.536,-m.b+.297,2.49,1.242,INK)
    if small:
        frame(m,"motel",.24,1.261,-m.b+.291,1.764,1.293,BRASS,NEON)
        sideboard(m,.25,z-.752,1.588,.84,.661,BLUE,2,True)
        teacup(m,.674,.841,z-.739)
        book(m,.063,.844,z-.753)
        m.view("guest_nook", (1.191,1.398,1.132),(-2.87,1.106,z-.181),72,1)
        return
    bath(m)
    # Wardrobe facing the guest bed, fitted to the bathroom wall.
    with local(m,x=.421,z=-2.567,yaw=-pi/2):
        sideboard(m,0,0,1.487,2.277,.441,WALNUT,2)
        for s in (-1,1):
            m.block(.13*s,1.013,.253,.054,.409,.073,BRASS,METAL)
    floor_art(m,"ocean",-1.164,.824,3.126,1.798)
    with local(m,x=-4.029,z=.057,yaw=pi/2):
        counter(m,0,0,2.856,.769,TAN,WALNUT)
        display(m,0,1.039,-.452,2.141,1.076,"sunrise")
        teacup(m,-.967,.774,.194)
        for i in range(3):
            book(m,.846,.773+i*.094,0,BOOK_COLORS[i])
    couch(m,-1.136,-.436,2.881,BLUE,TAN)
    table(m,-1.064,.913,1.991,.918,.521)
    book(m,-1.383,.524,.935)
    teacup(m,-.79,.525,.863)
    plant(m,-4.013,.071,3.805,.404,True,IVORY,True)
    with local(m,x=.628,z=-4.353,yaw=-pi/2):
        frame(m,"maproom",0,1.277,0,1.024,1.146)
    m.view("guest",(-3.144,1.561,3.417),(-1.24,1.116,-3.333),66,1)
    m.view("pillow",(-.263,1.266,-1.39),(-3.184,1.078,-4.89),66)


def sound_desk(m,x,z):
    """Two active monitors, audio meters, mixing faders and a keyboard."""
    with local(m,x=x,z=z):
        table(m,0,0,3.737,.981,.834,STEEL,GRAPHITE)
        m.block(0,.841,.093,1.97,.094,.653,INK)
        for i in range(12):
            cx = (i-5.5)*.151
            m.block(cx,.935,.155,.018,.012,.391,SILVER)
            m.block(cx,.946,.119+.108*sin(i*1.711),.106,.037,.092,IVORY)
            m.block(cx,.937,-.111,.108,.023,.052,(ICE,PINK,TAN)[i%3],NEON)
        for side in (-1,1):
            m.block(side*.574,.85,-.327,.095,.363,.087,CHROME,METAL)
            display(m,side*.574,1.137,-.269,1.096,.759,"wave" if side<0 else "scanner")
            xx=side*1.536
            m.block(xx,.846,-.211,.471,.767,.472,NIGHT)
            for py,r in ((1.08,.182),(1.428,.088)):
                m.disc(xx,py,.034,r,"#475084",WALL,12)
                m.disc(xx,py,.047,r*.39,PINK,NEON,9)
            led(m,xx,.862,.037,.339,ICE,.017)
        chair(m,0,.967,pi,PLUM,INK)


def guitar(m, x, z, color):
    """Wall-hung electric guitar. Two lobes, pick guard, strings and tuners."""
    with local(m,x=x,z=z):
        m.block(0,.989,0,.149,1.719,.096,WALNUT)
        for y,r in ((1.327,.317),(1.673,.268)):
            m.disc(0,y,.044,r,color,WALL,14)
            m.disc(0,y,.051,r*.778,INK,WALL,14)
            m.disc(0,y,.062,r*.666,color,WALL,14)
        m.block(0,1.731,.077,.136,.813,.073,INK)
        m.block(0,2.526,.081,.176,.3,.088,OAK)
        for i in range(10):
            m.face(0,1.83+.064*i,.119,.122,.009,SILVER,METAL)
        for i in range(3):
            m.block(0,2.573+.094*i,.059,.257,.038,.045,CHROME,METAL)
            m.block(0,1.291+.157*i,.093,.198,.067,.067,IVORY)
            for s in (-1,1):
                m.face(s*(i+.54)*.019,1.29,.132,.007,1.414,CHROME,METAL)
        m.rod((-.227,2.549,0),(.227,2.549,0),.026,INK,WALL,6)


def recording(m, small):
    z = -m.b+.977
    sound_desk(m,-2.433,z)
    with local(m,x=-4.565,z=(.11 if small else .568),yaw=pi/2):
        for k in range(-1,2):
            guitar(m,k*.865,0,(PINK,TAN,ICE)[k])
        led(m,0,2.949,.044,2.751,PINK,.139,.043)
    for i in range(14 if small else 21):
        x = -4.227+i*.414
        m.block(x,.331,z-.713,.321,2.77,.111,PLUM if i%2 else STEEL)
        m.block(x,2.614+.124*sin(i*.713),z-.648,.239,.038,.03,PINK if i%3 else ICE,NEON)
    if small:
        frame(m,"album",.718,1.013,z-.606,1.237,1.321,NIGHT,NEON)
        m.view("mixing",(.643,1.621,.891),(-2.446,1.179,z),70,2)
        return
    frame(m,"vinyl",1.353,1.015,z-.598,1.637,1.648,NIGHT,NEON)
    floor_art(m,"prism",-2.297,z+1.564,4.264,1.834)
    with local(m,x=3.246,z=-3.357,yaw=-pi/2):
        counter(m,0,0,2.676,.852,ICE,GRAPHITE)
        for i in range(22):
            x = (i-10.5)*.103
            m.block(x,.858,.067,.095,.054,.567,IVORY)
            if i%7 not in (2,6) and i<21:
                m.block(x+.047,.908,-.057,.058,.081,.303,INK)
        m.block(0,.853,-.311,2.47,.183,.105,PLUM)
        for x in (-.58,.58):
            led(m,x,.926,-.253,.725,PINK,.025)
        stool(m,0,.941,PLUM,.554)
    floor_art(m,"ocean",-2.91,.533,3.028,2.34)
    # Small drum kit in the live room.
    with local(m,x=-2.949,z=.54):
        m.disc(0,.53,.416,.512,PINK,METAL,18,"vinyl")
        m.band(0,.53,.427,.521,.063,CHROME,METAL,18,depth=.68)
        for x,r,z in ((-.676,.313,.361),(-.293,.279,-.273),(.337,.292,-.268),(.762,.359,.41)):
            y = .816 if z>0 else 1.134
            m.cyl(x,.059,z,.046,.054,y,CHROME,METAL,6)
            m.cyl(x,y-.273,z,r,r,.267,PLUM,WALL,12)
            m.cyl(x,y-.031,z,r+.016,r+.016,.041,STEEL,METAL,12)
            m.disc(x,y+.017,z,r-.028,IVORY,WALL,12,flat=True)
        for s in (-1,1):
            m.cyl(s*.983,.053,-.367,.042,.022,1.567,CHROME,METAL,6)
            m.cyl(s*.983,1.507,-.367,.431,.073,.086,BRASS,METAL,16)
        m.solid(0,.018,2.397,1.483,1.536)
    with local(m,x=3.833,z=-.183,yaw=-pi/2):
        couch(m,0,0,3.43,PLUM,PINK)
        frame(m,"album",0,1.288,-.721,1.723,1.553,INK,NEON)
    m.view("recording",(-.392,1.547,3.281),(-1.627,1.162,-3.356),71,2)
    m.view("soundboard",(-.213,1.674,-2.129),(-2.716,1.123,-4.273),61,2)


def study(m,small):
    z = -m.b+.509
    for i in range(3 if small else 5):
        x = -3.684+i*1.832
        books(m,x,z,1.804,2.839,detail=i==1,color=INK)
        led(m,x,2.903,z+.088,1.662,FLAME,.083)
    for x in ((-2.835,) if small else (-2.504,2.23)):
        v = z+(1.327 if small else 2.154)
        table(m,x,v,2.746,.86,.814,OAK,STEEL)
        for i in (-1,1):
            u=x+i*.748
            chair(m,u,v+.872,pi,BLUE,INK)
            book(m,u,.817,v,BOOK_COLORS[i],-.313*i)
            teacup(m,u+i*.323,.817,v-.159)
        m.cyl(x,.814,v-.21,.126,.118,.074,BRASS,METAL,7)
        m.cyl(x,.881,v-.21,.027,.027,.494,BRASS,METAL,6)
        m.block(x,1.288,v-.189,.66,.186,.206,MINT)
        m.block(x,1.263,v-.169,.609,.034,.114,IVORY,LAMP)
    if not small:
        with local(m,x=3.866,z=.046,yaw=-pi/2):
            couch(m,0,0,2.864,MINT,BRASS)
            frame(m,"star_chart",0,1.413,-.735,1.607,1.613,INK,NEON)
        with local(m,x=-3.814,z=2.208,yaw=pi/2):
            couch(m,0,0,3.213,WINE,GOLD)
            frame(m,"ocean",0,1.464,-.749,2.662,1.27)
        floor_art(m,"ocean",-1.492,1.041,2.889,3.019)
        plant(m,-4.002,.066,-.482,.344,True,IVORY,True)
        m.view("study",(-1.389,1.549,4.378),(-.358,1.268,-3.46),64,1)
    else:
        plant(m,.262,.064,z+.373,.36,False,BLUE,True)
        m.view("book_nook", (1.086,1.432,1.118),(-3.197,1.067,-.884),70,1)


def salon(m, small):
    z = -m.b+.767
    x = -.251 if small else .54
    counter(m,x,z,2.877 if small else 6.389,.96,TAN,WALNUT)
    for i in range(-1,2):
        teacup(m,x+.754*i,.964,z+.163)
        tart(m,x+.754*i-.273,.964,z+.051,i+1)
        bottle(m,x+.754*i+.141,.964,z-.249,BOTTLES[i],.981)
    frame(m,"teaboard",x,1.297,z-.457,1.327,1.463,WALNUT)
    if small:
        bistro(m,-3.249,0,WINE,True)
        pendant(m,-3.249,3.588,.013,1.212,.296,FLAME,True)
        return
    for s in (-1,1):
        frame(m,"coffee" if s>0 else "breadboard",x+1.787*s,1.296,z-.46,1.318,1.461,WALNUT)
        plant(m, x+s*2.805,.965,z,.219,True,BLUE)
    for x,v in ((-3.277,-2.36),(.213,-1.147),(2.764,-.274),(-3.283,2.168)):
        bistro(m,x,v,WINE,True)
        pendant(m,x,3.598,v,1.343,.281,FLAME,True)
    with local(m,x=4.586,z=-2.741,yaw=-pi/2):
        frame(m,"album",0,1.152,0,2.318,1.722,WALNUT)
    plant(m,3.936,.064,-4.333,.336,True,BLUE,True)
    with local(m,x=-4.53,yaw=pi/2):
        frame(m,"sunrise",0,1.035,0,3.47,1.793,WALNUT)
    m.view("salon",(-1.628,1.449,3.793),(.161,1.197,-3.841),65,1)
    m.view("window_table", (-1.229,1.253,.883), (-3.877,1.246,3.889), 66,1)


def clinic(m, small):
    z = -m.b+.873
    # Adjustable examination couch, chart screen, IV stand and wash station.
    for x in ((-3.452,) if small else (-3.067,2.449)):
        m.block(x,.039,z+.996,1.123,.133,1.792,SILVER)
        m.block(x,.162,z+.996,.684,.471,1.383,STEEL)
        m.block(x,.606,z+.996,1.111,.189,2.378,IVORY)
        m.block(x,.799,z+1.356,1.193,.148,1.528,"#6bd4b0")
        m.ball(x,.896,z+.233,.471,.131,.318,IVORY,WALL,8,4)
        m.solid(x,z+.997,1.198,2.36,.957,camera=False)
        display(m,x,1.339,z-.536,1.744,1.052,"scanner")
        m.cyl(x+.898,.062,z+.483,.067,.027,2.147,SILVER,METAL,8)
        m.block(x+.902,2.184,z+.483,.426,.051,.056,SILVER)
        m.block(x+.733,1.687,z+.483,.201,.491,.096,ICE)
        m.block(x+.733,1.761,z+.483,.214,.114,.11,IVORY)
        m.rod((x+.733,1.684,z+.464),(x+.46,.941,z+.81),.014,IVORY,WALL)
        m.solid(x+.879,z+.489,.211,.211,2.266)
    basin(m,-.576,z-.24)
    with local(m,x=-4.579,z=-.592 if small else -2.985,yaw=pi/2):
        # Medicine cabinet with rows of blister boxes and two frosted dividers.
        m.block(0,1.211,0,1.849,1.324,.152,STEEL)
        for i in range(3):
            y = 1.262+i*.401
            m.block(0,y,.146,1.794,.054,.311,IVORY)
            for j in range(8):
                x = (j-3.5)*.212
                m.block(x,y+.059,.155,.187,.281,.191,IVORY)
                m.face(x,y+.181,.253,.183,.081,(BLUE,MINT,WINE)[(i+j//4)%3])
        m.block(0,2.461,.151,1.846,.093,.368,SILVER)
        led(m,0,2.471,.345,1.771,FRESH,.023)

    if small:
        m.view("first_aid",(.962,1.473,1.292),(-3.433,1.222,-.71),71)
        return
    with local(m,x=4.401,z=-2.543,yaw=-pi/2):
        stocked(m,0,0,2.411,2.468,5,True)
    counter(m,-.083,-.156,3.97,.991,FRESH,BLUE)
    for i in range(5):
        cx = -1.279+i*.297
        bottle(m,cx,.995,-.22,BOTTLES[i])
    book(m,.626,.991,-.081)
    with local(m,x=-3.842,z=2.392,yaw=pi/2):
        couch(m,0,0,3.16,BLUE,FRESH)
        frame(m,"ocean",0,1.251,-.736,2.664,1.291,INK)
    for x in (2.863,3.671):
        stool(m,x,.337,MINT)
    m.view("clinic",(.27,1.591,3.806),(-1.843,1.147,-3.414),71)


def upstairs(m):
    small = m.d < 6
    landing(m)
    shade = dict(guest=FLAME, recording=PINK, study=FLAME, salon=FLAME, clinic=ICE)[m.kind]
    for z in ((-.413,) if small else (-3.579,.144,3.476)):
        for x in (-2.573,2.356):
            if x>0 and z>m.b-3.5:
                continue
            fixture(m,x,z,3.073,.251,shade)
    if m.kind == "recording":
        for sign in (-1,1):
            led(m,sign*4.54,3.283,0,.053,ICE,.88*m.d,.066)
    dict(guest=guest, recording=recording, study=study, salon=salon, clinic=clinic)[m.kind](m, small)
