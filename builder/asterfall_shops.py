"""Market artisans. Individual trades stock real displays at street level."""
from math import cos, sin, pi
import asterfall_materials as paint
from asterfall_mesh import local, rectangle, tint, GOLD, BRONZE, INK, BONE, STONE, NAVY, METAL, WALL, NEON, ARC
from asterfall_furnish import (
    frame, window, pendant, floor_art, WALNUT, CARAMEL, OAK, PINE, PLASTER,
    IVORY, NIGHT, CHROME, CYAN, COPPER, BRASS, WINE, VELVET, MINT, FLAME,
)
from asterfall_props import (
    sideboard, chair, stool, table, teacup, plate, bistro, book, manuscript, shelf, books,
    bottle, candle, plant, register, BOOK_COLORS, BOTTLES, PETALS,
)


def loaf(m, x, y, z, s=1., round_loaf=False):
    a, d = .197*s, (.164 if round_loaf else .121)*s
    color = m.rng.choice(("#f3a347", "#e98237", "#f7b762", "#e69439"))
    m.ball(x, y+.089*s, z, a, .115*s, d, color, WALL, 8, 4)
    for k in (-1, 0, 1):
        u, h = x+k*a*.453, y+s*(.204-abs(k)*.013)
        m.rod((u-.021*s,h-.01*s,z-d*.42),(u+.021*s,h-.01*s,z+d*.42),
              .014*s, "#ffdda0", WALL, 4)


def tart(m, x, y, z, kind=0):
    m.cyl(x, y, z, .118, .145, .068, "#db8941", WALL, 9)
    m.cyl(x, y+.056, z, .132, .119, .051, "#fff1bd", WALL, 9)
    for i in range(3):
        m.ball(x+.063*cos(i*2.094), y+.117, z+.063*sin(i*2.094), .051, .053, .049,
               ("#e13449", "#673c81", "#ff9348")[kind%3], WALL, 5, 3)


def rack(m, x, z, style, w, h=2.27):
    with local(m, x=x, z=z):
        levels = shelf(m,0,0,w,h,4,.518,PINE)
        for k, y in enumerate(levels):
            if style == "bread":
                for j in range(3):
                    loaf(m,w*(j-1)/3.41,y+.018,0,.92,k%2)
            elif style == "tea":
                for j in range(4):
                    u = w*(j-1.5)/4.59
                    color = BOOK_COLORS[(j+3*k)%7]
                    m.cyl(u,y,0,.126,.126,.274,color,WALL,8)
                    m.cyl(u,y+.266,0,.134,.134,.048,BRASS,METAL,8)
                    m.face(u,y+.087,.124,.144,.105,IVORY)
                    m.face(u,y+.125,.13,.106,.019,WINE)
            elif style == "cloth":
                for j in range(3):
                    for i in range(3):
                        color = BOOK_COLORS[(k+j+i*2)%7]
                        m.block((j-1)*w*.291,y+i*.105,0,w*.278,.101,.409,color)
                        m.face((j-1)*w*.291,y+i*.105+.024,.209,w*.267,.018,tint(color,1.26))
            elif style == "bottles":
                for j in range(6):
                    bottle(m,(j-2.5)*w/6.81,y,0,BOTTLES[(j+k)%5],m.rng.uniform(.72,1.035))


def oven(m, x, z):
    with local(m, x=x, z=z):
        m.solid(0,0,1.684,1.083,3.54)
        if m.h > 4:
            m.solid(0,-.118,1.035,.781,m.h-3.54,3.54)
            m.block(0,3.575,-.118,1.035,m.h-3.591,.781,"#915342",WALL,paint.STONE,.645)
            m.block(0,3.641,-.118,1.096,.167,.849,"#e8a768")
        m.block(0,.039,0,1.652,1.862,1.032,"#b25439",WALL,paint.STONE,.731)
        m.block(0,1.88,0,1.831,.167,1.122,"#f7d8aa")
        m.block(0,2.035,-.118,1.035,1.547,.781,"#915342",WALL,paint.STONE,.645)
        m.face(0,.511,.521,1.164,.667,NIGHT)
        m.disc(0,1.182,.526,.58,NIGHT,WALL,18)
        m.band(0,1.182,.616,.712,.149,"#e8a768",WALL,18,0,pi,.145)
        for s in (-1,1):
            m.block(s*.649,.412,.544,.146,.793,.146,OAK)
        m.block(0,.421,.577,1.724,.139,.55,"#a76d58")
        m.face(0,.56,.54,1.061,.224,"#ed592d",NEON)
        for k in range(9):
            u = (k-4)*.105
            y = .851+.104*sin(k*2.49)
            m.jewel(u,y,.563,.121,.644-.056*abs(k-4),"#ff752e",ARC,5)
            m.jewel(u+.046,.712,.625,.086,.371+.1*sin(k*1.65),FLAME,ARC,5)
        m.light(0,1.06,1.31,3.317,(1.573,.488,.08))


def bakery(m):
    # Scoring, berry tartlets, steel trays and the glowing brick oven.
    rack(m,-1.784,-3.672,"bread",1.58)
    rack(m,1.784,-3.672,"bread",1.58)
    oven(m,0,-3.427)
    sideboard(m,.397,-1.55,3.84,.962,.808,CARAMEL,4)
    for k in range(2):
        x = -.803+1.158*k
        m.block(x,.961,-1.552,1.085,.033,.69,INK)
        m.block(x,.99,-1.552,1.027,.013,.644,"#f7e6cc")
        for j in range(3):
            for i in range(2):
                px, pz = x+.329*(j-1), -1.55+.319*(i-.5)
                if k==1:
                    tart(m,px,1.004,pz,(j+i)%2)
                else:
                    loaf(m,px,1.018,pz,.826,True)
    register(m,1.986,.964,-1.526)
    m.cyl(1.194,.968,-1.514,.24,.25,.038,IVORY,WALL,12)
    m.cyl(1.194,1.006,-1.514,.223,.207,.19,"#e37273",WALL,12)
    m.cyl(1.194,1.185,-1.514,.218,.221,.053,IVORY,WALL,12)
    for j in range(7):
        m.jewel(1.194+.137*cos(j*.9),1.277,-1.514+.137*sin(j*.9),.056,.137,WINE,WALL,6)
    with local(m, x=-2.514, z=.027, yaw=pi/2):
        frame(m,"breadboard",0,1.279,0,1.277,1.673)
        sideboard(m,0,.254,1.477,.892,.469)
        for j in range(3):
            loaf(m,(j-1)*.395,.896,.221,.96,True)
    with local(m, x=2.517, z=.036, yaw=-pi/2):
        frame(m,"sunrise",0,1.498,0,1.717,1.173)
    for i in range(3):
        x = (i-1)*.589
        m.rod((x,3.611,-1.323),(x,2.818,-1.323),.014,INK)
    frame(m,"bakery",0,2.428,-1.321,2.208,.45,WALNUT)
    bistro(m,1.361,1.902,WINE)
    plant(m,2.216,.046,3.356,.277,True,MINT,True)
    m.view("bakery",(-1.705,1.541,3.746),(.097,1.376,-1.575),61)
    m.view("pastry",(.838,1.307,.09),(.337,1.077,-1.53),50,1)


def teashop(m):
    for x in (-1.721,1.721):
        rack(m,x,-3.669,"tea",1.64,2.414)
    frame(m,"teaboard",0,1.061,-3.826,1.395,1.597)
    sideboard(m,.474,-1.614,3.721,.964,.73,MINT,4,True)
    register(m,1.914,.966,-1.609)
    plant(m,1.39,.962,-1.534,.149,True,MINT)
    # Potted tea, a pair of cups and a porcelain tea service.
    for i in range(3):
        teacup(m,-1.018+.342*i,.965,-1.409)
    m.ball(.386,1.137,-1.581,.264,.217,.227,"#80b7af",WALL,10,6)
    m.cyl(.386,1.311,-1.581,.154,.068,.071,GOLD,METAL,9)
    m.band(.645,1.131,-1.556,.168,.042,MINT,WALL,12,-pi/2,pi/2,.048)
    m.rod((.207,1.114,-1.551),(-.038,1.306,-1.551),.051,MINT,WALL,8)
    for x,z in ((-1.477,.78),(1.485,.63),(1.586,2.845)):
        if z>2:
            plant(m,x,.044,z,.393,True,WINE,True)
        else:
            bistro(m,x,z,MINT)
    for s in (-1,1):
        with local(m, x=2.51*s, yaw=-s*pi/2):
            window(m,.271,1.06,0,2.023,1.72,MINT)
    m.view("tearoom",(-1.596,1.649,3.424),(.376,1.349,-1.61),66,1)


def bookshop(m):
    for x in (-1.589,0,1.589):
        books(m,x,-3.702,1.606,2.922,detail=x==0)
    for s in (-1,1):
        with local(m, x=2.462*s, yaw=-s*pi/2):
            for i,z in enumerate((-2.534,-.86,.814,2.488)):
                books(m,z,0,1.627,2.818,detail=(i==1 and s>0))
    table(m,.49,-1.499,2.453,.988,.914)
    manuscript(m,.177,.916,-1.414,-.18)
    for i in range(6):
        book(m,1.239,.915+i*.101,-1.606,BOOK_COLORS[i],sin(i)*.416)
    candle(m,-.456,.914,-1.74,.371)
    chair(m,.556,-2.548,0,MINT)
    table(m,.965,1.279,1.462,1.866,.71)
    for i in range(4):
        for j in range(2+i):
            book(m,.641+i%2*.683,.713+.103*j,.861+i//2*.849,BOOK_COLORS[(i+j)%7],.226*cos(i+j))
    m.rod((-1.221,3.612,-2.706),(-1.221,2.871,-2.706),.021,BRASS)
    m.rod((1.221,3.612,-2.706),(1.221,2.871,-2.706),.021,BRASS)
    frame(m,"library",0,2.495,-2.71,2.754,.528)
    plant(m,1.884,.054,3.462,.251,False,MINT,True)
    m.view("books",(-1.701,1.481,3.631),(.327,1.604,-1.591),65)


def dress(m,x,z,color,base=.055):
    """Tailor's dress form, fluted hem and crossing sash."""
    with local(m,x=x,y=base,z=z):
        m.cyl(0,0,0,.259,.162,.09,WALNUT,WALL,8)
        m.cyl(0,.086,0,.032,.043,1.462,BRASS,METAL,7)
        m.cyl(0,1.526,0,.083,.073,.103,OAK,WALL,8)
        m.cyl(0,.939,0,.161,.262,.44,color,WALL,12)
        m.cyl(0,1.375,0,.262,.105,.15,color,WALL,12)
        m.cyl(0,.9,0,.197,.193,.112,GOLD,METAL,12)
        m.cyl(0,.322,0,.464,.177,.594,color,WALL,16)
        m.cyl(0,.312,0,.468,.444,.051,BRASS,METAL,16)
        for i in range(-3,4):
            a = i*.377
            m.rod((.45*sin(a),.37,.45*cos(a)),(.171*sin(a),.903,.171*cos(a)),.013,
                  tint(color,1.341),WALL,4)
        for s in (-1,1):
            m.rod((.196*s,1.414,.144),(0,1.207,.235),.038,IVORY,WALL,5)
        m.jewel(0,1.248,.242,.051,.157,BRASS)
        m.solid(0,0,.776,.79,1.583)


def tailor(m):
    for x in (-1.622,0,1.622):
        rack(m,x,-3.695,"cloth",1.58,2.411)
    for i,c in enumerate((WINE,MINT,"#a36dae")):
        x = i*1.135-1.144
        m.cyl(x,.059,-1.92,.574,.574,.194,WALNUT,WALL,12)
        m.cyl(x,.186,-1.92,.589,.586,.042,BRASS,METAL,12)
        dress(m,x,-1.92,c,.248)
    table(m,1.639,.653,1.419,1.757,.954)
    for k in range(6):
        x,z = 1.323+.311*(k%3),.413+k//3*.362
        m.cyl(x,.961,z,.133,.132,.277,BOOK_COLORS[k],WALL,9)
        m.cyl(x,1.236,z,.14,.141,.032,OAK,WALL,9)
    manuscript(m,1.58,.963,1.222,.125)
    for side in (-1,1):
        with local(m,x=side*2.514,yaw=-side*pi/2):
            window(m,.05,1.116,0,1.569,1.791,WINE)
    m.view("tailor",(-1.392,1.48,3.376),(.317,1.311,-1.481),60)


def inn(m):
    """The public taproom and the upstairs chamber share one open stairwell."""
    from asterfall_homes import loft, bed, UPPER
    loft(m, narrow=True)
    for x in (-1.739,1.739):
        rack(m,x,-3.679,"bottles",1.611,2.45)
    frame(m,"chalk",0,1.033,-3.895,1.375,1.545)
    sideboard(m,-.268,-1.681,2.827,1.075,.741,CARAMEL,4)
    for i in range(3):
        if i:
            stool(m,-.988+i*.765,-.873,MINT,.684)
        bottle(m,.526+i*.204,1.076,-1.681,BOTTLES[i])
    plate(m,.057,1.081,-1.52)
    teacup(m,-.434,1.08,-1.491)
    candle(m,-1.26,1.078,-1.678)
    table(m,.079,1.465,1.614,.995)
    for s in (-1,1):
        for k in (-1,1):
            chair(m,.079+k*.45,1.465+.824*s,0 if s<0 else pi,VELVET)
        plate(m,.079+s*.498,.829,1.465)
        teacup(m,.079+s*.383,.829,1.718)
    candle(m,.079,.83,1.48)
    with local(m,x=-2.055,z=.456,yaw=pi/2):
        oven(m,0,0)
    with local(m,x=2.515,yaw=-pi/2):
        frame(m,"maproom",.948,3.567,0,1.599,1.237)
    pendant(m,.079,6.11,1.476,3.286,.359)
    pendant(m,.234,2.845,-2.564,.434,.183)
    pendant(m,-.093,6.12,-2.133,.83,.249)
    # Guest chamber, bedside candle and a letter on the writing desk.
    bed(m,-1.407,-2.774,"#3d6c6d","quilt",UPPER)
    window(m,-1.411,4.269,-3.912,1.666,1.482,WINE)
    frame(m,"vista",1.312,4.369,-3.942,1.878,1.066)
    sideboard(m,.008,-3.545,.767,.764,.615,CARAMEL,1,y=UPPER)
    candle(m,-.161,UPPER+.765,-3.533)
    book(m,.132,UPPER+.765,-3.54)
    table(m,1.589,-3.506,1.774,.713,.779,y=UPPER)
    manuscript(m,1.477,UPPER+.781,-3.514,.122)
    plant(m,2.188,UPPER+.781,-3.453,.179,True,MINT)
    chair(m,.971,-2.815,pi,MINT,y=UPPER)
    floor_art(m,"plum",.721,-1.916,2.348,1.191,UPPER+.013)
    with local(m, x=-2.375,y=UPPER,z=-2.764,yaw=pi/2):
        frame(m,"rosewood",0,1.288,0,1.197,1.299)
    m.view("inn",(-.937,1.458,3.681),(-.116,1.966,-1.731),74,1)
    m.view("inn_suite",(2.381,4.66,-1.363),(-1.139,4.135,-3.042),68,1)


def florist(m):
    for s in (-1,1):
        with local(m,x=2.659*s,yaw=-s*pi/2):
            for j in range(3):
                x = (j-1)*1.695
                m.block(x,.046,.196,1.575,.672,.501,MINT,WALL,paint.TIMBER)
                m.block(x,.683,.196,1.605,.081,.545,OAK)
                m.solid(x,.196,1.606,.541,1.488)
                for k in (-1,1):
                    plant(m,x+.361*k,.766,.226,.183+.026*cos(j+k),True,IVORY if k>0 else WINE)
            window(m,.168,1.66,0,2.655,1.291)
    sideboard(m,0,-2.712,3.441,.892,.654,MINT,3)
    for j in (-1,0,1):
        plant(m,j*.929,.894,-2.712,.254,True,("#da8865",IVORY,MINT)[j])
    frame(m,"florist",0,2.285,-3.916,2.676,.594)
    table(m,.493,.264,1.423,1.852,.77)
    for k in range(4):
        plant(m,.188+.616*(k%2),.772,-.102+.744*(k//2),.207,k!=1,NAVY if k%2 else IVORY)
    m.view("flowershop",(-1.537,1.569,3.323),(.271,1.528,-1.668),66)


def guild(m):
    # The long window and door register with the openings of the shopfront.
    with local(m, yaw=pi):
        window(m,-.867,.587,-3.909,2.686,1.787)
    if m.kind != "lodge":
        for x,z in ((-1.244,.065),(1.275,.065),(.029,-2.224)):
            pendant(m,x,3.623,z,.756,.259)
    makers = dict(bakery=bakery, tea=teashop, library=bookshop, cloth=tailor, lodge=inn, florist=florist)
    makers[m.kind](m)
