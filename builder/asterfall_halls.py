"""Crown Terrace's ceremonial, civic and service interiors."""
from math import cos, sin, pi, tau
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
    bottle, candle, plant, register, BOOK_COLORS, BOTTLES, PETALS, couch,
)
from asterfall_canal import arch

PORPHYRY = "#694465"
MARBLE = "#f2dfcd"
GILT = "#ebac43"
AZURE = "#244274"
STORM = "#5f7195"
RUBY = "#bf2242"


def column(m,x,z,h,r=.433):
    m.solid(x,z,r*2.913,r*2.913,h)
    m.block(x,.044,z,r*3.13,.321,r*3.13,STORM,WALL,paint.STONE)
    m.block(x,h-.41,z,r*3.22,.526,r*3.22,BONE)
    m.cyl(x,.34,z,r*1.27,r*.969,h-.64,MARBLE,WALL,10,paint.STONE)
    for y, radius, height, c in ((.33,1.64,.121,GILT),(.448,1.47,.54,AZURE),(.978,1.42,.155,GOLD),
                                 (1.11,1.365,.174,BONE),(h-.828,1.12,.127,GILT),
                                 (h-.716,1.264,.185,STORM),(h-.548,1.48,.152,GOLD)):
        m.cyl(x,y,z,r*radius,r*radius,height,c,METAL if c in (GOLD,GILT) else WALL,10)
    for a,_ in around(6):
        with local(m,x=x,z=z,yaw=a):
            m.rod((0,1.186,r*1.253),(0,h-.747,r*1.027),.038,GOLD,METAL,5)
            m.jewel(0,.692,r*1.481,.141,.434,BRASS,METAL,4)


def glass(m,x,y,z,w,h,accent=AZURE):
    """Tall lancet with a recessed stained-glass fanlight."""
    radius = w*.5
    spring = y+h-radius
    m.block(x,y-.144,z,w+.45,spring-y+.15,.27,accent)
    m.panel("lancet",x,y,z+.145,w,spring-y,mat=FACADE)
    m.disc(x,spring,z+.153,radius+.16,accent,WALL,28)
    m.disc(x,spring,z+.163,radius,"#ffffff",NEON,32,"opal")
    m.band(x,spring,z+.218,radius+.115,.115,GILT,METAL,28,depth=.117)
    m.block(x,y-.181,z+.18,w+.731,.238,.649,MARBLE)
    for s in (-1,1):
        m.cyl(x+(radius+.114)*s,y,z+.142,.111,.11,spring-y,GOLD,METAL,6)
    m.pane(x,y,z,w,h,True)
    m.light(x,y+h*.54,z+.89,w*1.67+2.35,(.61,.841,1.426))


def chandelier(m,x,y,z,r=1.27,drop=2.58,n=10):
    with local(m,x=x,y=y-drop,z=z):
        m.cyl(0,.24,0,.063,.071,drop-.24,GILT,METAL,8,cap=False)
        m.band(0,.063,0,r,.119,BRASS,METAL,n*2,depth=.154,flat=True)
        m.band(0,.208,0,r*.689,.079,GILT,METAL,n*2,depth=.072,flat=True)
        m.cyl(0,.003,0,.171,.293,.51,GILT,METAL,8)
        m.jewel(0,-.224,0,.324,1.371,FLAME,ARC,8)
        for i,(a,_) in enumerate(around(n)):
            u,v = (r-.064)*sin(a),(r-.064)*cos(a)
            if not i%2:
                m.rod((u,.053,v),(0,min(drop-.107,1.414),0),.021,BRASS,METAL,4)
            m.cyl(u,.056,v,.079,.063,.285,IVORY,WALL,6)
            m.jewel(u,.461,v,.087,.33,"#ffbe53",ARC,5)
            m.jewel(u,-.266,v,.071,.413,"#ffeb9f",LAMP,4)
        m.light(0,0,0,r*2.42+4.059,(1.28,.717,.277))


def rug(m, x, z, width, length, color=RUBY, y=.06):
    left,right=x-width*.5,x+width*.5
    a,b=z-length*.5,z+length*.5
    m.path(left,right,a,b,y,color,WALL,paint.LIME)
    for side in (-1,1):
        for ofs,w in ((.031,.057),(.079,.014),(.116,.011)):
            xx=x+(width*.5-width*ofs)*side
            m.path(xx-width*w*.5,xx+width*w*.5,a,b,y+.002,GOLD,METAL)
        for j in range(round(length/.821)):
            z1=a+.389+.821*j
            if z1>b-.21:
                break
            u=x+side*width*.409
            v=width*.019
            m.quad((u,y+.005,z1+.151),(u+v,y+.005,z1),(u,y+.005,z1-.151),
                   (u-v,y+.005,z1),rectangle(0,0,1,1),IVORY,METAL)
    for j in range(int(length/width)):
        if j%2==0:
            floor_art(m,"runner" if color==RUBY else "ocean",x,a+(j+.5)*width,
                      width*.773,width*.772,y+.004)


def rose(m,x,y,z,r):
    m.disc(x,y,z,r+.307,AZURE,WALL,36)
    m.disc(x,y,z+.057,r,"#ffffff",NEON,56,"opal")
    for dx, width, c in ((.276,.097,GILT),(.133,.114,MARBLE),(.002,.047,GILT)):
        m.band(x,y,z+.19,r+dx,width,c,METAL,48,depth=.268)
    for a,_ in around(16):
        m.jewel(x+(r+.163)*sin(a),y+(r+.163)*cos(a),z+.21,.106,.294,GOLD)
    m.light(x,y,z+.694,r*2.82,(.594,.912,1.427))


def banner(m,x,y,z,w,h,red=False,ornate=False):
    m.rod((x-w*.65,y,z),(x+w*.65,y,z),.065,BRASS,METAL,7)
    for s in (-1,1):
        m.jewel(x+s*w*.65,y,z,.114,.409,GOLD)
    motif = "royal" if ornate else "red" if red else "blue"
    m.panel(motif,x,y-h,z-.008,w,h,mat=FACADE,both=True)
    m.tri((x-w/2,y-h,z),(x,y-h-w*.38,z),(x+w/2,y-h,z),
          ((0,0),(.5,1),(1,0)),(WINE if red or ornate else NAVY,)*3,WALL)
    for s in (-1,1):
        m.rod((x+s*w/2,y-h,z),(x,y-h-w*.38,z),.023,GOLD)
    m.jewel(x,y-h-w*.395,z,.109,.352,GOLD)


def dais(m):
    # A gentle ramp in collision matches the six broad treads.
    front, back = -5.548, -13.996
    n, pitch, height = 6,.418,1.044
    for i in range(n):
        by = (i+1)*height/n
        width = 10.317-i*.414
        m.block(0,.042,front-pitch*(i+.5),width,by-.039,pitch+.009,MARBLE,WALL,paint.STONE)
        m.block(0,by-.059,front-pitch*i,width,.058,.068,GILT,METAL)
        m.block(0,by-.186,front-pitch*(i+.5),3.974,.198,pitch+.078,RUBY)
        for s in (-1,1):
            m.block(s*1.839,by-.186,front-pitch*(i+.5),.091,.204,pitch+.081,GILT)
    edge = front-pitch*n
    m.grades.extend(((-3.936,3.936,edge,front,height,0),
                     (-4.037,4.037,back,edge,height,height)))
    m.block(0,.02,(edge+back)*.5,8.107,height-.023,edge-back,STORM,WALL,paint.STONE)
    rug(m,0,(edge+back)*.5,3.974,edge-back,RUBY,height+.009)
    for s in (-1,1):
        m.solid(4.136*s,(front+back)*.5,.457,front-back,height+.716)
        m.block(s*4.102,.058,(back+edge)*.5,.482,height+.586,edge-back,MARBLE)
        m.block(s*4.102,height+.646,(back+edge)*.5,.588,.088,edge-back,BRASS,METAL)
        m.rod((s*4.09,.748,front),(s*4.09,height+.739,edge),.109,BRASS)
        for z,y in ((front,.091),(edge,height)):
            m.block(s*4.09,y,z,.58,.917,.58,AZURE)
            m.block(s*4.09,y+.874,z,.719,.081,.719,BRASS)
            m.jewel(s*4.09,y+1.492,z,.319,.953,FLAME,ARC,7)
    return height


def throne(m, x, y, z):
    with local(m,x=x,z=z,y=y):
        m.solid(0,0,2.426,1.667,3.776)
        m.block(0,.032,0,2.486,.31,1.73,NAVY,WALL,paint.STONE)
        m.block(0,.314,0,2.552,.107,1.798,GOLD,METAL)
        m.block(0,.42,0,1.944,.267,1.527,RUBY)
        m.block(0,.347,-.651,2.178,2.654,.348,GOLD,METAL)
        m.block(0,.622,-.593,1.742,2.281,.343,"#8d2646")
        m.disc(0,2.934,-.559,1.085,GOLD,WALL,24)
        m.disc(0,2.934,-.406,.882,WINE,WALL,24)
        m.disc(0,2.773,-.389,.622,IVORY,NEON,20,"crest_room")
        for i in range(5):
            x = (i-2)*.372
            m.jewel(x,3.724-.146*abs(i-2),-.593,.201,1.268-.214*abs(i-2),GILT,METAL)
        for j in range(4):
            for i in range(4):
                m.jewel((i-1.5)*.352,.97+.303*j,-.409,.049,.156,BRASS)
        for s in (-1,1):
            m.block(s*1.013,.42,0,.256,.681,1.497,AZURE)
            m.block(s*1.013,1.071,.024,.293,.135,1.539,GILT,METAL)
            m.cyl(s*1.013,.392,.729,.126,.159,.867,BRASS,METAL,8)
            m.jewel(s*1.013,1.336,.729,.163,.377,"#55e8ff",ARC)
            m.cyl(s*1.083,.144,-.611,.148,.135,3.031,BRASS,METAL,10)
            m.jewel(s*1.083,3.448,-.611,.214,.703,BRASS,METAL,6)
        m.light(0,2.472,1.911,4.46,(1.341,.71,.231))


def palace(m):
    # A double colonnade separates the nave, procession aisles and side galleries.
    rows = (-10.23,-4.23,1.77,7.77,12.41)
    spring = 5.94
    for z in rows[:-1]:
        with local(m,z=z+.293):
            arch(m,m,5.291,spring,3.073,m.h,.586,.261,20,AZURE,MARBLE)
            for x in (-5.35,5.35):
                m.rod((x,spring,.077),(x,9.441,.067),.048,BRASS)
            m.jewel(0,9.023,.156,.193,.631,GOLD,METAL)
    for s in (-1,1):
        for x in (5.643,12.416):
            for i,z in enumerate(rows):
                column(m,x*s,z,spring,.452 if x<6 else .389)
                if i < len(rows)-1:
                    length = rows[i+1]-z
                    with local(m,x=(x-.29)*s,z=z+length*.5,yaw=-s*pi/2):
                        arch(m,m,length*.5-.099,spring,1.981,m.h,.58,.196,14,STORM,MARBLE)
                if i<4 and x<6:
                    with local(m,x=s*x,z=z+.502):
                        banner(m,0,spring-.189,0,1.267,2.577,i%2==0)
                        m.jewel(0,2.013,.152,.161,.599,FLAME,LAMP)
                        m.light(0,2.016,.246,3.885)
        for i,z in enumerate((-10.4,-5.27,-.14,4.99,10.12)):
            with local(m,x=s*17.578,z=z,yaw=-s*pi/2):
                glass(m,0,1.617,0,3.159,6.628)
                if i%2==0:
                    couch(m,0,1.256,3.27,VELVET,GOLD)
                else:
                    sideboard(m,0,.787,3.536,1.176,.794,AZURE,3,True)
                    for k in (-1,1):
                        plant(m,k*1.147,1.179,.774,.318,True,NAVY)
                    candle(m,0,1.184,.761,.671)
        with local(m,x=9.051*s):
            rug(m,0,0,3.274,25.32,AZURE)
            for z in (-6.745,4.346):
                chandelier(m,0,9.426,z,1.057,4.025,8)
            glass(m,0,1.463,-13.859,3.522,6.817)
            for dz in (-11.397,11.286):
                plant(m,0,.049,dz,.633,True,IVORY,True)
        banner(m,4.13*s,8.489,-13.547,1.914,5.889,True,True)
        drape(m,5.91*s,1.121,-13.533,2.173,7.885,RUBY,s)
        with local(m,yaw=pi):
            glass(m,8.941*s,1.313,-13.786,3.24,6.652)
        for x in (5.619,12.441):
            m.block(s*x,8.971,0,.678,.497,27.788,NAVY)
            m.block(s*x,8.968,0,.763,.108,27.803,GOLD,METAL)
    for z in (-7.319,-1.23,4.77,10.117):
        chandelier(m,0,9.36,z,1.506,2.944,12)
        floor_art(m,"inlay",0,z,10.467,5.619,9.532)
    rose(m,0,6.423,-13.867,2.714)
    rug(m,0,4.223,4.081,19.577)
    for s in (-1,1):
        x = 3.276*s
        m.path(x-.044,x+.044,-4.914,14,.063,GOLD,METAL)
        for z in (-3.095,1.067,5.229,9.391):
            m.disc(x,.066,z,.619,IVORY,WALL,20,"crest_room",True)
    y = dais(m)
    throne(m,0,y,-11.421)
    m.view("palace",(0,2.084,10.453),(0,3.915,-8.836),54)
    m.view("throne",(2.381,2.292,-4.059),(-.273,3.411,-11.841),57,1)
    m.view("colonnade",(-9.958,1.891,10.36),(-5.279,3.814,-3.369),61,1)


def dinner(m, x, z, length, width, n):
    table(m,x,z,width,length,.959,CARAMEL,WALNUT)
    m.block(x,.963,z,width*.344,.011,length+.037,WINE)
    for i in range(n):
        pos = z+length*((i+.5)/n-.5)
        for side in (-1,1):
            chair(m,x+side*(width*.5+.437),pos,-side*pi/2,RUBY)
            cx = x+side*(width*.5-.373)
            plate(m,cx,.965,pos,i%3!=0)
            m.rod((cx-.038,.978,pos+.276),(cx+.176,.978,pos+.276),.023,GOLD)
            m.cyl(cx-side*.288,.966,pos-.312,.027,.027,.149,BRASS,METAL,5)
            m.cyl(cx-side*.288,1.095,pos-.312,.05,.083,.15,WINE,WALL,8)
        if i%3==0:
            plant(m,x,.974,pos,.179,True,IVORY)
        elif i%3==1:
            candle(m,x,.974,pos,.476)
        else:
            bottle(m,x,.974,pos,WINE,1.13)
    for side in (-1,1):
        chair(m,x,z+side*(length*.5+.494),pi if side>0 else 0,RUBY)


def library(m):
    for s in (-1,1):
        with local(m, x=6.38*s,yaw=-s*pi/2):
            for j in range(6):
                x = (j-2.5)*3.175
                for k in range(2):
                    books(m,x,.083,3.079,3.934,k*3.911,False,WALNUT)
                m.block(x,3.9,.271,3.161,.223,.793,OAK)
                if j%2==0:
                    m.block(x,0,.576,.191,8.689,.287,GILT,METAL)
        for z in (-6.969,-2.324,2.324,6.969):
            column(m,s*4.27,z,8.918,.288)
    for x in (-3.66,3.66):
        glass(m,x,1.619,-10.07,2.437,5.911)
    frame(m,"star_chart",0,2.089,-10.124,3.699,3.693,NAVY,NEON)
    for i in range(3):
        z = (i-1)*5.144
        chandelier(m,0,m.h,z,1.153,3.484)
        table(m,0,z,4.759,1.417,.941)
        for k in (-1,0,1):
            chair(m,k*1.46,z+1.168,pi,MINT)
            if k!=0:
                manuscript(m,k*1.46,.943,z+.237,k*.137)
                candle(m,k*1.824,.942,z-.43,.411)
            else:
                for j in range(5):
                    book(m,0,.947+.101*j,z+.076,BOOK_COLORS[j],sin(j)*.576)
        floor_art(m,"ocean",0,z,6.623,4.064)
    m.view("royal_library",(-2.906,1.758,8.994),(1.149,2.99,-4.729),61,1)


def banquet(m):
    for s in (-1,1):
        with local(m, x=6.588*s,yaw=-s*pi/2):
            for k in range(4):
                z = (k-1.5)*4.91
                glass(m,z,1.612,0,2.63,5.774)
                sideboard(m,z,.929,2.944,1.091,.817,WINE,3,True)
                for i in range(3):
                    bottle(m,z+.211*(i-1),1.094,1.013,BOTTLES[(k+i)%5])
                for i in (-1,1):
                    candle(m,z+1.021*i,1.094,.941,.466)
        banner(m,s*3.087,7.987,-9.937,2.063,5.725,True,True)
    dinner(m,0,0,11.762,2.026,9)
    rose(m,0,5.161,-10.129,1.988)
    for i,z in enumerate((-5.88,0,5.88)):
        chandelier(m,0,8.872,z,1.54,4.761,12)
        for s in (-1,1):
            column(m,s*4.327,z,8.773,.369)
    for s in (-1,1):
        rug(m,s*3.058,0,1.544,17.42)
    m.view("banquet",(-2.81,1.568,7.861),(.429,1.949,-3.07),62,1)


def chapel(m, council=False):
    rose(m,0,6.886,-9.097,2.994)
    for s in (-1,1):
        for x in (4.729,9.183):
            banner(m,x*s,9.462,-8.868,1.923,6.247,red=council,ornate=council)
        with local(m, x=12.482*s, yaw=-s*pi/2):
            for i in range(-2,3):
                glass(m,i*3.58,1.498,0,2.514,7.862)
                if i%2==0:
                    plant(m,i*3.58,1.411,.063,.567,True,NAVY,True)
        for z in (-6.2,-2.066,2.066,6.2):
            column(m,7.286*s,z,9.92,.449)
            m.cyl(7.286*s,9.654,z,.734,.771,.923,MARBLE,WALL,8)
        m.block(s*7.288,9.644,0,1.118,1.249,18.55,AZURE)
        if council:
            for z in (-4.2,0,4.2):
                couch(m,9.618*s,z,3.073,WINE,BRASS)
        else:
            for z in (-2.613,-.889,.835,2.559,4.283,6.007):
                x = 4.278*s
                m.block(x,.476,z,3.831,.124,.655,PINE,WALL,paint.TIMBER)
                m.block(x,.484,z+.301,3.824,.801,.079,WALNUT,WALL,paint.TIMBER)
                m.block(x,1.276,z+.301,3.926,.088,.106,GOLD)
                for k in (-1,1):
                    m.block(x+1.615*k,.036,z,.116,.484,.559,WALNUT)
                m.solid(x,z,3.867,.691,1.342)
        for z in (-4.74,4.74):
            chandelier(m,s*7.341,m.h,z,1.424,4.149)
    if council:
        floor_art(m,"plum",0,0,12.649,12.349)
        dinner(m,0,-.726,8.483,2.856,6)
        floor_art(m,"maproom",0,1.055,1.25,1.192,.976)
        m.view("embassy",(-3.276,1.752,7.512),(.627,2.686,-2.982),62)
    else:
        rug(m,0,1.658,3.66,14.866,AZURE)
        sideboard(m,0,-6.716,5.113,1.061,1.022,AZURE,5,True)
        for s in (-1,1):
            for j in range(5):
                candle(m,s*(.971+.296*j),1.062,-6.73,.307+j*.107)
            plant(m,s*3.452,.06,-6.612,.526,True,IVORY,True)
        manuscript(m,0,1.069,-6.537)
        m.band(0,3.039,-6.908,1.748,.146,BRASS,METAL,32,depth=.193)
        m.jewel(0,3.054,-6.938,.731,2.497,CYAN,ARC,8)
        m.light(0,3.071,-6.262,5.731,(.136,1.12,1.79))
        m.view("chapel",(1.156,1.559,6.224),(-.084,3.928,-5.631),61)
    for z in (-3.119,3.367):
        chandelier(m,0,m.h,z,1.718,3.682)


def rack(m,x,z):
    m.block(x,.156,z,2.667,.271,.464,WALNUT)
    m.block(x,1.476,z-.052,2.667,.256,.334,PINE)
    for s in (-1,1):
        m.block(x+1.253*s,.042,z,.134,2.329,.268,WALNUT)
        m.jewel(x+s*1.253,2.431,z,.157,.298,GILT)
    for i in range(6):
        u = x+(i-2.5)*.371
        m.block(u,.367,z+.142,.058,1.833,.073,WALNUT)
        m.block(u,1.238,z+.116,.149,1.087,.133,CHROME,METAL)
        m.block(u,1.467,z+.182,.181,.367,.089,MARBLE,METAL)
        m.jewel(u,2.415,z+.125,.139,.559,GOLD,METAL,4)
        m.block(u,.871,z+.167,.32,.053,.138,GILT,METAL)
    m.solid(x,z,2.749,.534,2.72)


def garrison(m, archive):
    for s in (-1,1):
        with local(m, x=7.753*s,yaw=-s*pi/2):
            for j in range(6):
                x = (j-2.5)*3.411
                if archive:
                    books(m,x,.283,2.924,4.633,detail=False)
                else:
                    rack(m,x,.139)
                    m.disc(x,3.923,.161,.859,IVORY,FACADE,18,"crest_room")
                    m.band(x,3.923,.25,.916,.118,BRASS,METAL,20,depth=.16)
        for z in (-7.722,-2.576,2.576,7.722):
            column(m,4.887*s,z,6.941,.357)
        glass(m,4.856*s,1.724,-11.425,3.184,4.421)
    frame(m,"maproom" if archive else "royal",0,1.926,-11.513,4.228,4.024,NAVY)
    rug(m,0,1.05,3.05,20.79,AZURE)
    for x in (-2.901,2.901):
        for z in (-5.069,1.973,8.457):
            table(m,x,z,1.613,2.936,.963)
            candle(m,x-.539,.967,z-1.026)
            if archive:
                manuscript(m,x,.966,z+.481)
                for k in range(5):
                    book(m,x+.221,.966+k*.1,z-.37,BOOK_COLORS[k],.17*k)
            else:
                floor_art(m,"maproom",x,z,1.421,1.436,.966)
                m.cyl(x,.965,z+.921,.196,.168,.247,CHROME,METAL,9)
                m.ball(x,1.176,z+.921,.176,.207,.178,AZURE,WALL,9,4)
                m.band(x,1.049,z+.921,.22,.034,GOLD,METAL,10,flat=True)
            chair(m,x,z+1.913,pi,MINT)
    for z in (-7.46,0,7.46):
        chandelier(m,0,m.h,z,1.312,2.911)
    m.view("archives" if archive else "armory",(-.684,1.547,9.483),(2.806,1.632,-3.556),61)


def guardhouse(m, mint):
    for s in (-1,1):
        for j in range(3):
            x = s*(3.897+j*3.511)
            if mint:
                sideboard(m,x,-1.469,2.706,1.076,.814,AZURE,4,True)
                for k in range(6):
                    for i in range(1+k%3):
                        m.block(x-.96+k*.376,1.077+i*.104,-1.45,.331,.101,.207,GILT,METAL)
                frame(m,"maproom",x,1.91,-2.079,1.994,1.479)
            else:
                from asterfall_homes import bed
                bed(m,x,-.774,VELVET,"ocean")
                frame(m,"crest_room",x,1.788,-2.06,1.153,1.158)
            pendant(m,x,5.599,0,2.026,.482)
            m.block(x,5.084,0,.36,.404,4.196,WALNUT)
        banner(m,1.713*s,4.579,-2.031,1.457,2.473,True)
    rug(m,0,.867,2.287,2.648)
    table(m,0,-1.323,2.128,.858)
    manuscript(m,0,.832,-1.139)
    candle(m,.737,.835,-1.458)


def tower_room(m):
    """Small ceremonial rooms with a different use for each gate tower."""
    back = .37-m.b
    color = AZURE if m.kind in ("sentinel","moonstone","herald","alchemy") else RUBY
    floor_art(m,"ocean" if color==AZURE else "runner",0,-.071,m.w*.618,m.d*.704)
    chandelier(m,0,m.h-.183,0,.649,1.023,6)
    if m.kind in ("sentinel","warden"):
        banner(m,0,3.985,back,1.041,2.589,color==RUBY,True)
        for side in (-1,1):
            glass(m,1.546*side,1.169,back,1.062,2.437)
        if m.kind=="sentinel":
            with local(m,x=-2.244,z=-.542,yaw=pi/2):
                rack(m,0,0)
            sideboard(m,1.638,-2.085,1.699,.889,.641,OAK)
            m.ball(1.603,1.116,-2.146,.322,.338,.311,CHROME,METAL,10,5)
            m.band(1.603,1.114,-2.146,.343,.066,GOLD,METAL,12,depth=.044,flat=True)
            m.jewel(1.604,1.566,-2.143,.085,.401,RUBY)
        else:
            table(m,0,-.894,3.141,1.206,.975)
            for x in (-.828,.828):
                chair(m,x,-1.843,0,color)
                manuscript(m,x,.978,-.917)
                candle(m,x-.424,.979,-1.052)
            with local(m,x=2.238,z=.104,yaw=-pi/2):
                books(m,0,0,2.072,2.673)
    elif m.kind in ("sunstone","moonstone"):
        gem = "#ffaf42" if m.kind=="sunstone" else "#5bcfff"
        rose(m,0,2.327,back,1.262)
        for i,(r,h,c) in enumerate(((.797,.204,STORM),(.683,.162,GOLD),(.534,.654,color),(.75,.086,GOLD))):
            m.cyl(0,(.063,.267,.429,1.083)[i],-.689,r,r,h,c,WALL,10)
        m.jewel(0,1.948,-.689,.364,1.269,gem,ARC,7)
        m.band(0,1.992,-.849,.744,.077,GOLD,METAL,20,depth=.105)
        m.solid(0,-.699,1.424,1.391,2.72)
        m.light(0,2.041,-.583,3.219,(1.6,.654,.25) if color==AZURE else (.241,1.131,1.559))
        for side in (-1,1):
            with local(m,x=2.111*side,yaw=-side*pi/2):
                banner(m,0,3.81,0,.913,2.522,color==RUBY)
            m.cyl(1.535*side,.06,-1.627,.264,.216,1.189,IVORY,WALL,8)
            candle(m,1.535*side,1.25,-1.627)
    elif m.kind in ("scribe","herald"):
        frame(m,"maproom" if m.kind=="herald" else "stacks",0,1.569,back,1.832,1.396)
        table(m,0,-1.187,2.064,1.062,.845)
        manuscript(m,.187,.846,-1.104)
        candle(m,-.781,.85,-1.339)
        for i in range(3):
            book(m,.742,.851+i*.094,-1.269,BOOK_COLORS[i])
        stool(m,-.661,-.174,color)
        for s in (-1,1):
            with local(m,x=1.332*s,yaw=-s*pi/2):
                frame(m,"folio" if s<0 else "royal",.443,1.053,0,1.198,1.694)
    else:
        sideboard(m,0,-1.765,3.647,.994,.763,OAK,4)
        work = m.kind=="alchemy"
        for s in (-1,1):
            with local(m,x=s*1.961,yaw=-s*pi/2):
                frame(m,"star_chart" if work else "crest_room",.192,1.279,0,1.341,1.381)
        for row in range(3):
            y = 1.091+row*.817
            if row:
                m.block(0,y-.093,-1.948,3.327,.093,.423,WALNUT)
            for j in range(7):
                x = (j-3)*.466
                if work:
                    bottle(m,x,y,-1.862,BOTTLES[(j+row)%len(BOTTLES)])
                else:
                    m.cyl(x,y,-1.834,.174,.179,.093,NIGHT,WALL,8)
                    m.jewel(x,y+.244,-1.841,.126,.288,("#63eaff",RUBY,MINT,GOLD,IVORY)[j%5],NEON)
        if work:
            for j in range(4):
                m.rod((-.87+j*.64,2.834,-1.849),(-.95+j*.64,3.623,-1.954),.037,BRASS)
        else:
            m.band(0,3.327,-1.928,.376,.064,BRASS,METAL,16)
    m.view(m.kind,(.13,1.469,m.b-.504),(0,1.581,-1.199),70,1)


def hall(m):
    if m.kind=="palace":
        palace(m)
    elif m.kind=="library_royal":
        library(m)
    elif m.kind=="banquet":
        banquet(m)
    elif m.kind in ("chapel","embassy"):
        chapel(m,m.kind=="embassy")
    elif m.kind in ("archive","armory"):
        garrison(m,m.kind=="archive")
    elif m.kind in ("mint","watch"):
        guardhouse(m,m.kind=="mint")
    else:
        tower_room(m)
