"""Glass Quay. Shops, workplaces, station concourse and observatory."""
from math import cos, sin, tau, pi

import asterfall_materials as paint
from asterfall_mesh import (
    local, around, rectangle, tint, GOLD, BRONZE, INK, BONE, STONE, NAVY,
    METAL, WALL, ROAD, LAMP, FACADE, NEON, ARC,
)
from asterfall_furnish import (
    frame, window, pendant, floor_art, drape, WALNUT, CARAMEL, OAK, PINE, PLASTER,
    IVORY, NIGHT, CHROME, CYAN, COPPER, BRASS, WINE, VELVET, MINT, FLAME,
)
from asterfall_props import (
    sideboard, chair, stool, table, teacup, plate, bistro, book, manuscript, shelf, books,
    bottle, candle, plant, register, BOOK_COLORS, BOTTLES, PETALS, couch, display,
)
from asterfall_rooms import RETAIL, TOWERS
from asterfall_homes import bed
from asterfall_shops import dress, tart

PORCELAIN = "#e7edf4"
SKY = "#56c6ed"
BLUE = "#3250a1"
AZURE = "#55519a"
ICE = "#50f4ff"
PINK = "#fb5eb9"
MAGENTA = "#ec4bce"
VIOLET = "#977aff"
FRESH = "#77f7aa"
STEEL = "#495675"
GRAPHITE = "#212337"
SILVER = "#bacfe4"
TAN = "#efa365"
PLUM = "#663561"
LIGHTS = (TAN,ICE,FRESH,PINK,"#f3fd71",MAGENTA,"#f79068",VIOLET)


def led(m,x,y,z,w,c,depth=.217,h=.032):
    m.block(x,y,z,w,h,depth,c,NEON)
    m.light(x,y-.25,z,2.4+w*.14,tuple(v/207 for v in bytes.fromhex(c[1:])))


def fixture(m,x,z,width,depth,color=ICE,y=None):
    y = (y or m.h)-.136
    m.block(x,y,z,width,.148,depth,STEEL)
    led(m,x,y-.021,z,width-.067,color,depth-.068,.027)


def counter(m,x,z,w,height=1.031,accent=ICE,body=STEEL):
    sideboard(m,x,z,w,height,.805,body,max(2,round(w/.867)),True,modern=True)
    m.face(x,.216,z+.464,w-.022,.061,accent,ARC)
    m.face(x,height-.164,z+.441,w-.022,.038,accent,NEON)


def stocked(m, x, z, width, height, rows=4, pharmacy=False, drinks=False):
    """Thin merchandise boxes include print, colored bands and shelf-edge labels."""
    with local(m,x=x,z=z):
        levels = shelf(m,0,0,width,height,rows,.457,STEEL)
        count = round(width/.222) if not drinks else round(width/.267)
        step = (width-.213)/count
        palette = (MINT,SKY,SILVER,VELVET,PINK,AZURE) if pharmacy else (
            VELVET,WINE,TAN,MINT,SKY,PINK,CARAMEL)
        for k,y in enumerate(levels):
            for i in range(count):
                u = (i+.5-count/2)*step
                h = ((height-.196)/rows-.1)*m.rng.uniform(.764,.974)
                col = palette[(k*2+i//2)%len(palette)]
                if drinks:
                    bottle(m,u,y,.041,BOTTLES[(k+i//2)%5],h/.386)
                else:
                    m.block(u,y,.031,step-.014,h,.284,IVORY if pharmacy else col)
                    m.face(u,y+h*.54,.177,step-.026,h*.281,col if pharmacy else IVORY)
                    m.face(u,y+h*.175,.178,step*.534,.026,NAVY if pharmacy else GOLD)
                if i%2==0:
                    m.face(u,y-.074,.251,step*.623,.046,FRESH if pharmacy else FLAME,NEON)


def machine(m,x,z,kind="metro"):
    with local(m,x=x,z=z):
        m.block(0,.041,0,1.176,2.138,.731,STEEL,WALL,paint.LIME)
        m.block(0,1.86,.373,1.19,.326,.124,GRAPHITE)
        m.marquee(kind,0,1.937,.438,1.053,.19)
        display(m,0,1.117,.391,.978,.698,"rail" if kind=="metro" else "scanner")
        m.block(0,.977,.47,1.116,.104,.276,SILVER)
        m.face(-.166,.703,.381,.569,.119,INK)
        m.face(-.166,.752,.385,.386,.034,ICE,NEON)
        for i in range(3):
            m.block(.364,.659+.084*i,.382,.123,.032,.049,ICE if i==2 else PINK,NEON)
        m.block(0,.164,.362,1.143,.047,.048,CYAN,ARC)
        m.solid(0,.113,1.217,.973,2.193)


def coffee(m, small):
    z = -m.b+.623
    sideboard(m,-.224,z,5.738,.952,.638,WALNUT,6,True)
    with local(m, x=-.071,z=z):
        for i in range(3):
            frame(m,("coffee","breadboard","teaboard")[i], (i-1)*1.842,1.787,-.327,
                  1.601,.989,INK,NEON if i==1 else WALL,.063)
        m.block(-1.839,.961,0,1.017,.643,.569,STEEL,METAL)
        m.block(-1.839,1.051,.287,.826,.435,.291,INK)
        for x in (-2.033,-1.647):
            m.cyl(x,1.368,.457,.051,.041,.091,BRASS,METAL,7)
            teacup(m,x,1.056,.474)
        for i in range(7):
            x = .669+i*.28
            color = BOOK_COLORS[i]
            m.cyl(x,.959,.019,.106,.106,.347,color,WALL,8)
            m.cyl(x,1.297,.019,.111,.111,.044,GOLD,METAL,8)
    z = -.337 if small else -2.212
    counter(m,.029 if small else 1.132,z,2.389 if small else 4.657,.976,TAN,PINE)
    register(m,.837 if small else 2.847,.977,z,True)
    for i in range(3 if small else 6):
        tart(m,-.761+i*.379,.977,z,i%3)
    if not small:
        for i in range(2):
            teacup(m,1.719+.32*i,.977,z+.095,NAVY)
    for i in range(1 if small else 3):
        pendant(m,.002+i*1.12,3.051,z,.833,.196,FLAME,True)
    if small:
        bistro(m,-3.577,.028,WINE,True)
    else:
        for x,v in ((-3.462,-2.083),(-3.326,1.181),(1.691,.402)):
            bistro(m,x,v,MINT,True)
        with local(m, x=4.507,yaw=-pi/2):
            window(m,.217,.716,0,3.134,1.908,modern=True)
        plant(m,-3.419,.052,4.438,.39,False,PORCELAIN,True)
        m.view("coffee",(-1.431,1.542,4.671),(.314,1.291,-1.421),65,1)


def transit_office(m, small):
    z = -m.b+.436
    frame(m,"rail",.024,.747,z,3.26,1.826,INK,NEON)
    for side in (-1,1):
        for k in range(2):
            machine(m,side*(2.567+k*1.281),z+.21)
    if small:
        couch(m,-3.34,1.116,1.921,BLUE,SKY)
    else:
        for side in (-1,1):
            with local(m,x=3.884*side,yaw=-side*pi/2):
                couch(m,-.327,0,3.21,BLUE,SKY)
                frame(m,"maproom",0,1.247,-.716,2.419,1.463)
        plant(m,-3.745,.047,3.791,.412,False,NAVY,True)
        for k in range(2):
            x = -.169+1.12*k
            m.block(x,.044,2.154,.389,.892,1.577,STEEL)
            led(m,x,.936,2.154,.336,FRESH,1.407)
            m.solid(x,2.154,.417,1.599,.957,camera=False)
        m.view("tickets",(-1.249,1.503,4.378),(.099,1.226,-2.76),61)


def convenience(m,small):
    pharmacy = m.kind=="pharmacy"
    z = -m.b+.498
    for i in (-1,0,1):
        stocked(m,i*2.761,z,2.624,2.249,4,pharmacy,not pharmacy and i==1)
    if pharmacy:
        m.face(0,2.311,z, .119,.496,FRESH,ARC)
        m.face(0,2.472,z+.009,.44,.121,FRESH,ARC)
        col = MINT
    else:
        m.marquee("ribbon",0,2.329,z,3.41,.379)
        col = NAVY
    if small:
        counter(m,.109,-.368,2.425,1.014,FRESH if pharmacy else FLAME,col)
        register(m,-.571,1.018,-.376,True)
        for j in range(3):
            bottle(m,.215+.341*j,1.02,-.351,BOTTLES[j%5])
        with local(m,x=-4.249,z=.211,yaw=pi/2):
            stocked(m,0,0,1.698,1.952,4,pharmacy)
    else:
        counter(m,1.641,-2.634,4.492,1.013,FRESH if pharmacy else FLAME,col)
        register(m,.342,1.019,-2.585,True)
        for k in range(4):
            book(m,2.362,1.018+.101*k,-2.51,BOOK_COLORS[k])
        for x in (-3.31,1.007,3.621):
            with local(m,x=x,z=.418 if x>2 else 1.017,yaw=pi/2 if x<0 else -pi/2):
                stocked(m,0,0,2.786 if x>2 else 3.838,1.538,3,pharmacy)
        m.view("pharmacy" if pharmacy else "mart",(-1.619,1.556,4.86),(.204,1.397,-3.873),63)


def studio(m, small):
    music = m.kind == "music"
    z = -m.b+.384
    if music:
        for i in range(7):
            x = (i-3)*1.194
            frame(m,("vinyl","album","prism","wave")[i%4],x,1.251,z,.973,.973,GRAPHITE,NEON)
        sideboard(m,-.116,z+.276,8.371,.971,.682,PLUM,7,modern=True)
        # Spines in slotted bins; sleeved records lean against the back lips.
        for i in range(15):
            x = (i-7)*.529
            m.block(x,.971,z+.318,.482,.321,.287,BOOK_COLORS[i%7])
            m.panel(("vinyl","prism","album")[i%3],x-.006,.986,z+.47,.42,.279,mat=NEON)
        m.marquee("music",0,2.417,z+.157,3.185,.406)
        for side in (-1,1):
            with local(m,x=side*4.148,z=.017,yaw=-side*pi/2):
                count = 1 if small else 3
                for j in range(count):
                    u = (j-(count-1)*.5)*2.276
                    if side>0 and (small or u>1):
                        continue
                    counter(m,u,0,2.068,.829,PINK,PLUM)
                    for k in range(4):
                        m.block(u+(k-1.5)*.484,.831,0,.446,.411,.611,BOOK_COLORS[k+j])
                        m.panel(("vinyl","album","prism")[(j+k)%3],u+(k-1.5)*.484,.841,.313,
                                .398,.393,mat=WALL)
                    frame(m,"wave",u,1.631,-.456,1.914,.698,INK,NEON)
        if not small:
            counter(m,.777,-1.447,3.21,1.011,PINK,GRAPHITE)
            led(m,.777,.204,-1.028,3.072,ICE,.049)
            register(m,1.788,1.021,-1.44,True)
            for x in (-.348,.464):
                floor_art(m,"vinyl",x,-1.411,.687,.687,1.017)
            m.view("records",(-1.652,1.594,4.249),(.953,1.344,-2.677),65,2)
    else:
        m.marquee("night",0,2.371,z,3.464,.479)
        display(m,0,.676,z,4.894,1.469,"wave")
        for s in (-1,1):
            m.block(s*3.323,.068,z+.387,1.21,2.434,.725,INK)
            m.solid(s*3.323,z+.387,1.253,.725,2.541)
            for k in range(2):
                m.disc(s*3.323,.77+1.073*k,z+.755,.429,PLUM)
                m.band(s*3.323,.77+1.073*k,z+.793,.46,.046,PINK if k else ICE,ARC)
                m.disc(s*3.323,.77+1.073*k,z+.807,.184,GRAPHITE)
        for s in (-1,1):
            if small and s>0:
                continue
            with local(m,x=3.773*s,z=.733 if small else -.718 if s>0 else .092,yaw=-s*pi/2):
                couch(m,0,0,1.682 if small else 3.971 if s>0 else 6.079,PLUM,MAGENTA)
        if not small:
            table(m,0,.284,2.361,1.674,.537,STEEL,GRAPHITE)
            floor_art(m,"prism",0,.284,1.831,1.561,.546,mat=NEON)
            for i in range(4):
                bottle(m,-.676+i*.454,.557,.401,BOTTLES[i],.952)
            m.band(0,2.842,0,2.209,.057,ICE,ARC,36,flat=True,depth=.043)
            m.view("club",(-1.113,1.367,4.787),(.826,1.353,-3.797),63,2)


def lobby(m, small):
    gate = m.kind=="gate"
    col = VIOLET if gate else TAN
    z = -m.b+.332
    if gate:
        display(m,0,.512,z,3.047,2.1,"star_chart")
        for s in (-1,1):
            display(m,3.121*s,.617,z,2.493,1.861,"flight" if s<0 else "scanner")
        if not small:
            m.band(0,1.462,-2.631,1.33,.139,VIOLET,ARC,36,depth=.34)
            m.band(0,1.462,-2.618,1.431,.079,GOLD,METAL,36,depth=.373)
            m.jewel(0,1.458,-2.807,.528,1.843,ICE,ARC,9)
            m.cyl(0,.036,-2.807,1.164,.824,.321,STEEL,WALL,18)
            m.solid(0,-2.76,2.84,1.987,2.879)
            m.light(0,1.547,-2.283,4.027,(.269,.499,1.39))
        for s in (-1,1):
            if small and s>0:
                continue
            with local(m,x=3.951*s,z=.451,yaw=-s*pi/2):
                machine(m,0,0,"gate")
                if not small:
                    if s<0:
                        machine(m,1.684,0,"gate")
                    machine(m,-1.684,0,"gate")
        if not small:
            m.view("gatehouse",(-1.437,1.388,4.627),(.452,1.484,-2.577),61,2)
    else:
        frame(m,"motel",0,1.196,z,2.597,1.384,BRASS,NEON)
        for s in (-1,1):
            frame(m,"sunrise" if s>0 else "vista",s*3.121,1.082,z,1.793,1.49)
        counter(m,.045 if small else .742,z+1.771,2.432 if small else 5.401,1.102,col,WALNUT)
        for x in ((-.341,) if small else (-.371,1.586)):
            register(m,x,1.103,z+1.756,True)
        plant(m,.779 if small else 2.873,1.104,z+1.746,.164,True,INK)
        if not small:
            floor_art(m,"plum",0,1.568,4.465,4.681)
            for s in (-1,1):
                with local(m,x=s*3.784,z=.043 if s>0 else 1.518,yaw=-s*pi/2):
                    couch(m,0,0,3.439,WINE,GOLD)
                    table(m,0,1.339,1.277,.792,.529)
                    book(m,0,.533,1.338)
                plant(m,s*3.749,.051,-2.573,.392,False,COPPER,True)
            m.view("hotel",(-1.353,1.448,4.382),(.74,1.423,-3.105),64,1)


def shop(m):
    small = m.d<6
    accent = LIGHTS[RETAIL.index(m.kind)]
    back = m.b-.339
    for s in (-1,1):
        m.block(s*4.631,.044,0,.111,2.995,.123,STEEL)
        m.block(s*4.543,.141,0,.033,2.793,.073,accent,ARC)
        for z in ((.058,) if small else (-2.464,2.464)):
            if s>0 and z>=0:
                continue
            fixture(m,2.311*s,z,3.597,.267,accent)
            with local(m,x=4.632*s,yaw=-s*pi/2):
                m.face(z,2.688,0,4.12,.096,accent,NEON)
    if not small:
        with local(m,yaw=pi):
            window(m,2.841,.694,-back,2.919,1.641,modern=True)
            window(m,-.674,.694,-back,1.535,1.641,modern=True)
    m.light(.256,1.797,-back+.549,6.17,tuple(v/227 for v in bytes.fromhex(accent[1:])))
    makers = dict(cafe=coffee, metro=transit_office, pharmacy=convenience, ribbon=convenience,
                  music=studio, night=studio, motel=lobby, gate=lobby)
    makers[m.kind](m,small)
    from asterfall_heights import landing
    landing(m)


def exhibition(m):
    for i, x in enumerate((-3.25,.214,3.58)):
        m.cyl(x,.059,-2.276,.836,.746,1.16,NIGHT,WALL,12)
        m.cyl(x,1.173,-2.276,.771,.771,.087,GOLD,METAL,12)
        m.solid(x,-2.276,1.46,1.44,2.865)
        with local(m,x=x,z=-2.276,y=2.112):
            m.jewel(0,0,0,.438,1.669,(PINK,ICE,GOLD)[i],NEON,7)
            m.band(0,0,.084,.832,.067,BRASS,METAL,24,depth=.102)
        for s in (-1,1):
            with local(m,x=s*5.818,yaw=-s*pi/2):
                frame(m,("sunrise","prism","vista")[i],x,1.051,0,2.442,1.936,INK)
    couch(m,2.697,2.127,3.122,STEEL,GOLD)
    m.view("gallery",(-1.121,1.537,4.729),(1.436,1.703,-2.143),60)


def apartment(m):
    # Glazed upper transom above a half-open sleeping alcove.
    m.block(-3.876,.032,-1.218,4.071,2.93,.178,STEEL)
    m.block(-3.876,2.949,-1.216,4.07,.869,.187,INK)
    m.panel("glass",-3.876,3.041,-1.104,3.884,.734)
    m.solid(-3.876,-1.218,4.062,.193,3.78)
    bed(m,-3.841,-4.579,VELVET)
    sideboard(m,-2.272,-5.205,.922,.763,.682,WALNUT,1)
    pendant(m,-2.274,3.919,-5.235,2.116,.245,TAN,True)
    display(m,-3.793,1.147,-1.047,2.781,1.412,"sunrise")
    with local(m,x=-3.578,z=2.073,yaw=pi):
        couch(m,0,0,3.752,BLUE,TAN)
    floor_art(m,"ocean",-3.544,.667,4.279,3.795)
    table(m,-3.561,.38,1.733,.936,.531,IVORY,INK)
    book(m,-3.021,.535,.46)
    teacup(m,-3.979,.535,.457)
    with local(m,x=5.471,z=-2.943,yaw=-pi/2):
        sideboard(m,0,0,4.931,.97,.693,STEEL,6,True,modern=True)
        for i in range(-2,3):
            bottle(m,i*.38,.979,.063,BOTTLES[i])
        frame(m,"vista",0,1.396,-.31,2.846,1.533)
    table(m,2.967,-1.391,1.824,2.384,.893,OAK,INK)
    for s in (-1,1):
        chair(m,2.911,-1.39+s*1.506,pi if s>0 else 0,MINT,INK)
        plate(m,2.901,.901,-1.39+s*.769)
    plant(m,2.832,.894,-1.397,.175,True,MINT)
    m.view("apartment",(.491,1.607,4.853),(-1.292,1.429,-1.349),69)


def courier(m):
    for side in (-1,1):
        for j in range(3):
            if side > 0 and j == 2:
                continue  # Lift lobby.
            x,z = 3.262*side, (j-1)*3.544
            table(m,x,z,2.937,1.366,.823,IVORY,CHROME)
            for k in (-1,1):
                monitor = x+k*.721
                m.block(monitor,.826,z-.421,.409,.037,.339,INK)
                m.block(monitor,.853,z-.421,.069,.378,.074,STEEL)
                display(m,monitor,1.137,z-.359,1.082,.679,"flight" if j%2 else "scanner")
                m.block(monitor,.828,z+.174,.716,.036,.237,STEEL)
                chair(m,monitor,z+1.049,pi,BLUE,STEEL)
            plant(m,x,.827,z-.279,.149,False,BLUE)
    if m.kind == "office":
        m.view("office",(.028,1.53,5.542),(-2.154,1.303,-2.825),67)


def tower(m):
    from asterfall_heights import landing
    landing(m)
    for side in (-1,1):
        with local(m,x=5.872*side,yaw=-side*pi/2):
            for dz in (-3.412,3.412):
                if m.kind not in ("gallery", "loft", "atelier") and (side<0 or dz<0):
                    window(m,dz,.711,0,4.252,2.568,modern=True)
        for z in (-3,1,4.439):
            if side < 0 or z < 3:
                fixture(m,2.833*side,z,4.296,.392,ICE if m.kind!="diner" else FLAME)
        if side < 0:
            plant(m,5.113*side,.066,5.086,.352,False,INK,True)
    for i in range(3):
        window(m,(i-1)*3.823,.897,-5.895,3.126,2.376,modern=True)
    if m.kind=="gallery":
        exhibition(m)
    elif m.kind=="loft":
        apartment(m)
    elif m.kind=="office":
        courier(m)
    elif m.kind=="lounge":
        floor_art(m,"plum",0,-1.713,6.497,4.194)
        for i in (-1,1):
            with local(m,x=3.413*i,z=-1.783,yaw=-i*pi/2):
                couch(m,0,0,4.354,PLUM,PINK)
                table(m,0,1.631,2.233,1.217,.559,IVORY,INK)
                for k in range(3):
                    book(m,.529,.56+.104*k,1.61,BOOK_COLORS[k])
                teacup(m,-.397,.561,1.673)
            if i<0:
                machine(m,3.973*i,3.157,"night")
        m.band(0,3.41,-1.693,2.364,.086,MAGENTA,ARC,28,depth=.105,flat=True)
    elif m.kind=="diner":
        counter(m,0,-3.479,9.264,1.112,TAN,WINE)
        register(m,.177,1.114,-3.348,True)
        for j in range(5):
            x = (j-2)*1.759
            stool(m,x,-2.419,BLUE,.782)
            plate(m,x+.502,1.118,-3.47)
        for x in (-3.361,3.361):
            for z in (.226,3.416):
                if x < 0 or z < 3:
                    bistro(m,x,z,WINE,True)
    else:
        for i in (-1,0,1):
            for k in (-1,1):
                x = (2.923+i*1.719)*k
                m.cyl(x,.05,-2.896,.794,.796,.215,STEEL,WALL,16)
                dress(m,x,-2.896,BOOK_COLORS[(i+2)*k],.266)
                m.solid(x,-2.896,1.387,1.387,.311,camera=False)
                with local(m,x=5.78*k,yaw=-k*pi/2):
                    frame(m,("prism","album","sunrise")[i],i*2.761,1.368,0,1.932,1.744)
        counter(m,2.786,2.387,3.693,1.04,PINK,PLUM)
        register(m,2.458,1.044,2.371,True)
        couch(m,-2.923,2.406,3.993,WINE,BRASS)


def station(m):
    # A continuous public concourse with staffed-desk geometry, ticket
    # vending, travel boards, a passenger lounge and a row of luggage carts.
    for s in (-1,1):
        for i in range(3):
            x = s*(5.729+i*4.642)
            window(m,x,4.633,-5.921,3.911,3.661,modern=True)
            m.block(x,8.209,0,.371,.888,11.876,STEEL)
            for q in (-1,1):
                m.rod((x,8.758,q*2.236),(x,6.728,q*5.639),.149,CHROME,METAL,5)
            fixture(m,x,0,.682,8.932,ICE,8.146)
        with local(m,yaw=pi):
            for i in range(3):
                window(m,s*(6.036+i*4.23),4.452,-5.827,3.891,3.737,modern=True)
        for x in (4.144,12.516):
            px=x*s
            for z in (-3.937,3.932):
                m.block(px,0,z,.893,8.696,.894,STEEL,WALL,paint.STONE)
                m.block(px,.044,z,1.119,1.143,1.121,INK)
                m.block(px,1.149,z,1.106,.084,1.119,ICE,ARC)
                m.block(px,3.516,z,.992,.147,.986,ICE,ARC)
                m.solid(px,z,1.1,1.135,8.729)
                m.light(px,1.558,z,3.628,(.18,.591,1.162))
        display(m,7.939*s,1.098,-5.832,5.51,2.789,"rail")
        counter(m,7.928*s,-3.639,5.613,1.071,CYAN,INK)
        for k in (-1,0,1):
            register(m,7.928*s+k*1.847,1.073,-3.548,True)
            machine(m,14.894*s+1.293*k,-5.364,"metro")
        with local(m,x=15.958*s,yaw=-s*pi/2):
            couch(m,.417,0,5.886,BLUE,SILVER)
            frame(m,"maproom",0,1.691,-1.043,4.988,2.673)
        for j in range(5):
            x = (5.337+j*1.24)*s
            with local(m,x=x,z=1.595,yaw=pi):
                couch(m,0,0,1.198,BLUE,SKY)
        for k in (3.263,13.804):
            plant(m,k*s,.049,4.939,.527,False,PORCELAIN,True)
        m.rod((s*3.47,8.906,.866),(s*3.47,5.953,.866),.057,STEEL)
        for x in (2.183,2.551):
            m.path(x*s-.05,x*s+.05,-5.916,6.01,.072,ICE,NEON)
    for z in (-1.133,3.192):
        m.path(-16.875,16.875,z-.117,z+.117,.065,TAN)
    m.block(0,4.096,.864,8.016,2.014,.303,GRAPHITE)
    m.marquee("metro",0,4.397,1.024,7.486,1.428)
    m.face(0,4.131,1.033,7.986,.081,ICE,ARC)
    with local(m,z=.696,yaw=pi):
        m.marquee("metro",0,4.398,0,7.486,1.426)
    m.disc(0,6.339,-5.69,2.075,IVORY,NEON,32,"clock")
    m.band(0,6.339,-5.618,2.211,.148,ICE,ARC,36,depth=.18)
    display(m,0,1.594,-5.758,5.909,2.211,"rail")
    for x in (-2.228,-.77,.77,2.228):
        m.block(x,.044,-2.729,.353,.979,1.846,NAVY)
        m.block(x,.982,-2.729,.377,.063,1.787,ICE,NEON)
        m.block(x,.969,-2.018,.283,.111,.319,INK)
        m.block(x,1.079,-2.025,.139,.014,.196,FRESH,ARC)
        m.solid(x,-2.729,.394,1.897,1.113,camera=False)
    m.view("concourse",(-.384,1.694,5.616),(1.28,2.923,-3.966),70,2)
    m.view("station_lounge",(-15.27,1.421,2.273),(-.273,2.421,-1.866),62,2)


def observatory(m):
    m.disc(0,.067,0,3.116,"#ffffff",NEON,40,"star_chart",True)
    from asterfall_heights import landing
    landing(m, True)
    with local(m, x=2.664, z=-1.944):
        m.cyl(0,.062,-.391,1.138,1.134,.179,STEEL,WALL,20)
        m.cyl(0,.196,-.391,1.063,.727,.482,BLUE,WALL,20)
        m.cyl(0,.644,-.391,.791,.828,.109,ICE,ARC,20)
        m.solid(0,-.391,2.11,2.109,2.79)
        with local(m,z=-.391):
            m.ball(0,2.015,0,.619,.619,.619,FLAME,ARC,20,10)
            m.band(0,2.017,0,1.138,.041,GOLD,METAL,36,flat=True,depth=.043)
            m.band(0,2.017,0,1.447,.038,ICE,NEON,40,flat=True,depth=.039)
            for j,(a,_) in enumerate(around(9)):
                r = 1.138 if j%2 else 1.447
                s = .087+.074*(j%3)
                m.ball(r*sin(a),2.02,r*cos(a),s,s,s,(PINK,MINT,VIOLET,BLUE,TAN,ICE)[j%6],NEON,12,6)
            for j in range(4):
                with local(m,yaw=j*.616):
                    m.band(0,2.015,0,1.019+j*.021,.027,BRASS,METAL,32,depth=.025)
            m.light(0,2.027,0,5.512,(1.229,.617,.166))
    for k in range(5):
        display(m,(k-2)*1.716,1.092,-4.217,1.673,2.488,("wave","prism","star_chart","scanner","wave")[k])
    for s in (-1,1):
        with local(m,x=4.416*s,yaw=-s*pi/2):
            for i in (-1,0,1):
                if s>0 and i<0:
                    continue
                display(m,i*2.384,2.08,-.113,2.181,1.495,"star_chart" if i else "scanner")
                counter(m,i*2.38,.19,2.296,1.143,VIOLET,NAVY)
                register(m,i*2.38,1.148,.354,True)
    for r in (1.4,2.38,3.336):
        m.band(0,5.484,-.249,r,.083,ICE,ARC,32,depth=.047,flat=True)
    m.view("observatory",(3.018,1.453,1.241),(2.676,1.709,-2.312),69,2)
    m.view("lift_lobby",(-.185,1.539,3.896),(0,1.739,-.789),72,2)


def commercial(m):
    if m.kind in RETAIL:
        shop(m)
    elif m.kind in TOWERS:
        tower(m)
    elif m.kind == "station":
        station(m)
    elif m.kind == "needle":
        observatory(m)
    elif m.kind == "kiosk":
        stocked(m,0,-.674,3.236,2.234,4)
        counter(m,.904,.335,1.339,.914,ICE,BLUE)
        register(m,.886,.917,.242,True)
        fixture(m,0,0,2.542,.258)
        m.view("kiosk",(-1.341,1.411,.872),(.171,1.373,-.667),71)
    else:
        raise ValueError(f"No commercial fit-out for {m.kind}")
