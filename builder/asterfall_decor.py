"""Small painted surfaces for the buildings. Pigment and emission are separate."""
from math import cos, sin, tau

from asterfall_materials import rgba, tone, ring, star, label, rosette, IVORY, GOLD, INK

GLOW = rgba("#91f9ff", 220)
PAPER = rgba(IVORY)
EDGE = rgba("#33314a")
GILT = rgba(GOLD, 38)
WHITE = rgba("#fff8e4", 147)


def pane(d, rng, modern=False):
    """Sun through leaded lights or the blue glass of the quay."""
    for y in range(256):
        t = y/255
        d.line((0, y, 255, y), (int(88+155*t), int(169+69*t), int(237-38*t), 238))
    for j in range(11):
        x, y = rng.randrange(255), rng.randrange(150)
        for k in range(7):
            q, v = x+rng.randrange(-42, 42), y+rng.randrange(-9, 9)
            d.ellipse((q-24, v-7, q+24, v+8), fill=rgba("#fffbdf", 243))
    for j, col in enumerate(("#90a9cc", "#68869e")):
        for i in range(-1, 13):
            x = i*24+9*j
            y = rng.randint(141, 215) + 32*j
            if modern:
                y -= rng.randrange(69)
                d.rectangle((x, y, x+23, 255), fill=rgba(col, 123))
                for u in range(x+3, x+22, 6):
                    for v in range(y+5, 245, 9):
                        d.rectangle((u, v, u+2, v+6), fill=rgba("#abcddb", 147))
            else:
                d.rectangle((x, y, x+24, 255), fill=rgba("#ebd29c", 108))
                d.polygon(((x-3, y), (x+12, y-24), (x+27, y)), fill=rgba(col, 117))
                for u in (x+4, x+15):
                    d.rectangle((u, y+5, u+5, y+17), fill=rgba("#6487ab", 115))
    if not modern:
        for i in range(-300, 300, 48):
            d.line((i, 0, i+177, 255), rgba("#657286", 85), 2)
            d.line((i, 0, i-177, 255), rgba("#657286", 85), 2)
    for i, size in ((44, 13), (69, 3), (229, 17)):
        d.polygon(((i, 255), (i+121, 0), (i+121+size, 0), (i+size, 255)), fill=rgba("#e8ffff", 250))
    d.rectangle((0, 0, 255, 255), outline=rgba("#543e41" if not modern else "#273662"), width=9)
    for x in (86, 169) if not modern else (128,):
        d.line((x, 0, x, 255), EDGE, 6)
    d.line((0, 68, 255, 68), EDGE, 5)


def textile(d, name):
    col = {"runner": "#a82b45", "ocean": "#23547c", "quilt": "#196861",
           "plum": "#733b61"}[name]
    d.rectangle((0, 0, 255, 255), fill=rgba(col))
    for j in range(16):
        for i in range(16):
            star(d, 8+i*16, 8+j*16, 8, tone(col, 13 if (i+j)%2 else -9), ratio=.67)
    for pad, color, size in ((2, EDGE, 5), (7, GILT, 2), (11, PAPER, 1),
                             (14, GILT, 1), (24, PAPER, 2), (28, EDGE, 2), (30, GILT, 2)):
        d.rectangle((pad, pad, 255-pad, 255-pad), outline=color, width=size)
    for k in range(23):
        x = 18+k*10
        for y in (19, 236):
            star(d, x, y, 4, GILT)
            star(d, y, x, 4, GILT)
    for x in (51, 205):
        for y in (51, 205):
            star(d, x, y, 22, GILT, 8, ratio=.4)
            star(d, x, y, 11, PAPER)
            ring(d, x, y, 15, GILT)
    if name == "quilt":
        for i in range(4):
            for j in range(4):
                star(d, 73+36*i, 73+36*j, 18, PAPER, 4, ratio=.52)
                star(d, 73+36*i, 73+36*j, 15, rgba(col), 4, ratio=.52)
        return
    for radius, color in ((96, GILT), (93, EDGE), (90, GILT), (88, rgba(col))):
        star(d, 128, 128, radius, color, 8, ratio=.65)
    for i in range(8):
        a = i*tau/8
        star(d, 128+cos(a)*69, 128+sin(a)*69, 12, PAPER)
    for size, color in ((48, GILT), (39, EDGE), (37, PAPER)):
        ring(d, 128, 128, size, color, 2)
    star(d, 128, 128, 42, GILT, 8, ratio=.43)
    star(d, 128, 128, 31, PAPER, 4)
    star(d, 128, 128, 14, EDGE, 4)


def glasswork(d, name):
    d.rectangle((0, 0, 255, 255), fill=EDGE)
    for j, (base, radius, count) in enumerate(((0, 66, 12), (66, 107, 24), (107, 184, 32))):
        for k in range(count):
            angle = tau*k/count
            def p(a, r):
                return 128+sin(a)*r, 128-cos(a)*r
            color = ("#4e8efe", "#5a38b8", "#d55c79", "#28cdd9", "#c12f52", "#76c6ff")
            points = (p(angle, base), p(angle+tau/count*.5, radius*.86), p(angle, radius),
                      p(angle-tau/count*.5, radius*.86))
            d.polygon(points, fill=rgba(color[(j*3+k)%len(color)], 212), outline=INK, width=2)
            star(d, *p(angle, (radius+base)/2), 8, rgba(IVORY, 234), 4, angle)
    for r in (62, 108, 121):
        ring(d, 128, 128, r, GILT, 4)
        ring(d, 128, 128, r-4, EDGE)
    star(d, 128, 128, 72, GILT, 8)
    star(d, 128, 128, 51, rgba(IVORY, 249), 4)
    star(d, 128, 128, 20, GLOW, 4)


def landscapes(d, name, rng):
    gold = name in ("sunrise", "album")
    for y in range(256):
        t = min(1., y/169)
        color = (int(105+150*t), int(65+t*134), int(153-t*12)) if gold else (
                 int(53+175*t), int(125+t*120), int(219+28*t))
        d.line((0, y, 255, y), (*color, 6))
    d.ellipse((150, 41, 211, 102), fill=WHITE)
    for i in range(32):
        x, y = rng.randrange(255), rng.randrange(150)
        d.ellipse((x-23, y-2, x+28, y+3), fill=rgba("#ffe1cd" if gold else "#ffffff", 47))
    for j, color in enumerate(("#9878aa", "#556394", "#294764")):
        for i in range(5):
            x = 66*i+rng.randrange(-37, 36)
            y = 81 + j*36+rng.randrange(-34, 20)
            d.polygon(((x-112, y+123), (x, y), (x+122, y+123)), fill=rgba(color))
            if not j:
                d.polygon(((x-27, y+30), (x, y), (x+37, y+37), (x+3, y+17)), fill=PAPER)
    for i in range(170):
        x, y = rng.randrange(261), rng.randrange(166, 256)
        d.line((x-32, y, x+rng.randrange(26), y), rgba(rng.choice(("#38a5bf", "#1a7f96", "#88ccd6"))), 3)
    for i in range(6):
        x, y = 173+rng.randrange(21), 168+i*12
        d.line((x-15, y, x+15, y), WHITE, 3)
    for i in range(19):
        x, y = 8*i-6, 185+int(sin(i*.37)*14)
        h = rng.randrange(32, 111)
        d.polygon(((x, y-h), (x-12, y+24), (x+12, y+24)), fill=rgba("#183f50"))
    d.rectangle((0, 0, 255, 255), outline=EDGE, width=5)


def signage(d, name):
    title, lines, bg, ink = {
        "breadboard": ("DAWN", ("SALT ROLL    2", "HONEY LOAF    4", "BERRY TART    5", "MILK BREAD    3"),
                       "#214344", IVORY),
        "chalk": ("THE LARK", ("ROOT STEW    8", "PIE & GRAVY    7", "PLUM CIDER    4", "HOT TEA    2"),
                  "#243447", IVORY),
        "teaboard": ("LEAF", ("GREEN MIST    4", "WINTER CHAI    5", "EARL GREY    3", "ROSE TEA    4"),
                     "#215751", IVORY),
        "coffee": ("EMBER", ("LATTE    4.5", "ESPRESSO    3", "COLD BREW    4", "MOCHA    5"),
                   "#44293d", "#ffc27d"),
        "rail": ("DEPARTURES", ("08:14  LINDEN       4", "08:25  ASTER        2", "08:30  MEADOW    1", "08:43  HARBOR     6"),
                 "#122a49", "#54fff5"),
        "flight": ("COURIER", ("01   MERIDIAN", "02   NORTH WARD", "03   HARBOR", "04   GLASS QUAY"),
                   "#291b5e", "#d2a4ff"),
    }[name]
    modern = name in ("rail", "coffee", "flight")
    letter = rgba(ink, 209 if modern else 14)
    d.rectangle((0, 0, 255, 255), fill=rgba(bg))
    d.rectangle((5, 5, 250, 250), outline=letter, width=3)
    label(d, (128, 41), title, 36, 216, letter, "arialbd.ttf" if modern else "georgiab.ttf", height=29)
    d.line((16, 74, 240, 74), letter, 2)
    for i, text in enumerate(lines):
        label(d, (128, 99+i*39), text, 19, 197, WHITE, "arialbd.ttf", height=17)
        if i%2==0:
            star(d, 17, 100+i*39, 6, GILT)
            star(d, 239, 100+i*39, 6, GILT)


def draw(d, name, rng):
    if name in ("runner", "ocean", "quilt", "plum"):
        textile(d, name)
    elif name in ("vista", "sunrise", "album"):
        landscapes(d, name, rng)
        if name == "album":
            label(d, (128, 205), "MERIDIAN", 36, 211, WHITE, height=29)
    elif name in ("daylight", "skypane"):
        pane(d, rng, name == "skypane")
    elif name == "opal":
        glasswork(d, name)
    elif name in ("rail", "coffee", "teaboard", "chalk", "breadboard", "flight"):
        signage(d, name)
    elif name == "slide":
        d.rectangle((0, 0, 255, 255), fill=rgba("#253051"))
        for x in (4, 132):
            d.rectangle((x, 7, x+119, 239), fill=rgba("#466594", 39), outline=rgba("#799bbb"), width=4)
            for k, color in ((0, "#7098bd"), (19, "#a9eaff")):
                d.polygon(((x+8, 151+k), (x+110, 22+k), (x+110, 34+k), (x+8, 163+k)), rgba(color, 76))
            d.line((x+3, 92, x+117, 92), GLOW, 3)
            d.line((x+3, 97, x+117, 97), GLOW, 2)
            d.line((x+4, 201, x+116, 201), GLOW, 2)
            star(d, x+60, 130, 23, GLOW)
            star(d, x+60, 130, 16, EDGE)
        for x in (114, 142):
            d.line((x, 110, x, 165), WHITE, 6)
    elif name == "maproom":
        d.rectangle((0, 0, 255, 255), fill=rgba("#edd295"))
        for x in range(24, 255, 30):
            d.line((x, 0, x, 255), rgba("#d0b38b"), 2)
            d.line((0, x, 255, x), rgba("#d0b38b"), 2)
        for _ in range(130):
            x, y = rng.randrange(9, 242), rng.randrange(11, 233)
            d.rectangle((x, y, x+9, y+13), fill=rgba(rng.choice(("#b57f59", "#975a4a", "#b06a39"))))
        d.line((0, 154, 111, 132, 196, 159, 255, 133), rgba("#6aa1a9"), 23)
        rosette(d, 185, 71, 48)
        label(d, (102, 232), "ASTERFALL", 24, 153, EDGE)
    elif name == "stacks":
        for j in range(5):
            x = 0
            d.rectangle((0, j*52, 255, j*52+51), fill=rgba("#37283a"))
            while x < 255:
                w, h = rng.randint(8, 16), rng.randint(26, 43)
                col = rng.choice(("#493469", "#276166", "#c66145", "#29787d", "#8b3c31", "#225187", "#977154"))
                y = j*52+45
                d.rectangle((x, y-h, x+w-1, y), fill=rgba(col))
                d.line((x, y-h, x, y), tone(col, 39), 2)
                for k in (3, 7, h-5):
                    d.line((x, y-k, x+w-2, y-k), GILT, 1)
                if w>11:
                    star(d, x+w/2, y-h*.52, 4, GILT)
                x += w+1
            d.rectangle((0, j*52+46, 255, j*52+51), fill=rgba("#815044"))
    elif name == "folio":
        d.rectangle((0, 0, 255, 255), fill=rgba("#ffe9b7"))
        for x in (10, 135):
            d.rectangle((x, 9, x+110, 244), outline=rgba("#985537"), width=3)
            for j in range(21):
                u, y = x+10, 24+10*j
                if x==10 and j<10:
                    continue
                while u<x+90:
                    w = rng.randrange(7, 23)
                    d.line((u, y, u+w, y), EDGE, 2)
                    u += w+3
        rosette(d, 64, 69, 43)
        d.line((127, 0, 127, 255), rgba("#b89b72"), 4)
    elif name in ("wave", "vinyl", "prism", "keys"):
        bg = {"vinyl": "#e88661", "wave": "#273758", "prism": "#712578", "keys": "#19253a"}[name]
        d.rectangle((0, 0, 255, 255), fill=rgba(bg))
        if name == "vinyl":
            for j in range(119, 31, -3):
                d.ellipse((128-j, 128-j, 128+j, 128+j), fill=rgba("#151a31"), outline=rgba("#424468"), width=1)
            d.ellipse((92, 92, 164, 164), fill=rgba("#38dacf", 115))
            star(d, 128, 128, 21, WHITE)
        elif name == "wave":
            for i in range(8, 255, 7):
                r = 9+89*(.4+.6*sin(i*.073))**2
                d.line((i, 123-r, i, 123+r), rgba("#ec90d0", 199) if i%2 else GLOW, 4)
        elif name == "keys":
            for k in range(21):
                d.rectangle((k*12, 0, k*12+10, 255), fill=PAPER)
                if k%7 not in (2, 6):
                    d.rectangle((k*12+7, 0, k*12+14, 155), fill=EDGE)
        else:
            for i in range(15, 245, 12):
                d.polygon(((128, i), (249-i*.5, 245-i), (6+i*.5, 245-i)), outline=GLOW, width=2)
            label(d, (128, 154), "NOVA", 70, 212, WHITE)
    elif name in ("rosewall", "inlay", "celadon", "paperwall"):
        bg = ("#d6a282" if name == "rosewall" else "#e2d5a5" if name == "paperwall" else
              "#1d3151" if name == "inlay" else "#287775")
        d.rectangle((0, 0, 255, 255), fill=rgba(bg))
        for y in range(-1, 283, 32):
            for x in range(-1, 280, 32):
                star(d, x, y, 17, tone(bg, 23), 4, ratio=.7)
                star(d, x, y, 12, tone(bg, -9), 4, ratio=.6)
                star(d, x+16, y+16, 9, GILT, 4)
                ring(d, x, y, 7, tone(bg, 27))
    elif name == "scanner":
        d.rectangle((0, 0, 255, 255), fill=rgba("#0c2849"))
        for i in range(16):
            d.line((12, i*16, 244, i*16), rgba("#216380", 36))
        for a in range(6):
            ring(d, 128, 122, 18+a*14, GLOW)
        for a in range(16):
            x, y = int(128+sin(a*.4)*99), int(122+cos(a*.4)*99)
            d.line((128, 122, x, y), GLOW)
        label(d, (128, 239), "MERIDIAN  /  04", 18, 191, WHITE, "arialbd.ttf")
    elif name == "royal":
        d.rectangle((0,0,255,255), fill=rgba("#6d2546"))
        for x in (6, 12, 21, 234, 243, 249):
            d.line((x, 0, x, 255), GILT, 3)
        rosette(d, 128, 104, 79, light=107)
        for i in range(8):
            x = 30+28*i
            star(d, x, 205+int(sin(i*.9)*11), 9, GILT)
        star(d, 128, 218, 29, WHITE)
    elif name in ("crest_room", "star_chart"):
        d.rectangle((0, 0, 255, 255), fill=rgba("#192444"))
        if name == "crest_room":
            rosette(d, 128, 128, 124, light=173)
        else:
            for i in range(153):
                x, y = rng.randrange(255), rng.randrange(255)
                star(d, x, y, rng.uniform(.7, 4), WHITE)
            for i in range(5):
                ring(d, 128, 128, 22+24*i, GLOW)
            star(d, 128, 128, 29, GILT, n=8)
            for i in range(6):
                a, r = rng.random()*tau, 22+24*(i%5)
                x, y = 128+cos(a)*r, 128+sin(a)*r
                rr = rng.uniform(4, 12)
                d.ellipse((x-rr, y-rr, x+rr, y+rr), fill=GLOW if i%2 else GILT)
    else:
        raise KeyError(name)


def heights(d, name, rng):
    """Calligraphic enamel signs and three original arcade cabinets."""
    ink = rgba("#161d3e")
    pink, mint, amber = rgba("#fa53b1",197),rgba("#56f9db",178),rgba("#ffb845",188)
    d.rectangle((0,0,255,255), fill=ink)
    if name in ("racer","comet","garden_game"):
        for i in range(52):
            star(d,rng.randint(1,254),rng.randint(14,195),rng.randint(1,5),WHITE)
        if name == "racer":
            d.ellipse((54,38,202,183), fill=amber)
            for i in range(112,164,9):
                d.line((46,i,210,i),ink,4)
            d.rectangle((0,161,255,255),fill=rgba("#50216f"))
            for k in range(-4,5):
                d.line((128+19*k,161,128+91*k,255),pink,4)
            for y in (166,177,194,218,251):
                d.line((0,y,255,y),pink,3)
            d.polygon(((48,212),(72,179),(183,179),(211,212),(204,231),(55,231)),ink)
            d.line((58,213,94,213),mint,9)
            d.line((163,213,201,213),mint,9)
        elif name == "comet":
            for y in (56,94,132):
                for x in range(20,240,48):
                    d.polygon(((x-16,y),(x,y-17),(x+16,y),(x,y+11)),fill=pink if y==94 else mint)
                    d.line((x-8,y,x+8,y),ink,5)
            star(d,122,216,28,amber)
            for i in range(4):
                d.line((122,131+i*16,122,140+i*16),amber,4)
        else:
            for i in range(12):
                x = (97*i)%256
                d.rectangle((x,99+11*i,x+44,255),fill=rgba("#478296"))
                d.rectangle((x,102+11*i,x+44,119+11*i),fill=mint)
                star(d,x+14,81+11*i,9,amber)
            d.ellipse((110,63,137,96),fill=pink)
        label(d,(128,22),dict(racer="OVERDRIVE",comet="STARHOP",garden_game="PIXEL HILL")[name],
              22,206,WHITE,"arialbd.ttf",height=29)
        return
    names = {
        "sign_loft": ("SKYLINE",mint), "sign_office": ("COURIER",GLOW), "sign_gallery": ("MERIDIAN ART",amber),
        "sign_lounge": ("MOONRISE",pink), "sign_diner": ("CANAL DINER",amber), "sign_atelier": ("MODE",WHITE),
        "lift": ("LIFT",GLOW), "sky_suite": ("SKY SUITE",amber), "sky_conservatory": ("GLASS GARDEN",mint),
        "sky_recital": ("NOCTURNE",WHITE), "sign_needle": ("OBSERVATORY",GLOW),
        "sky_arcade_room": ("PIXEL ARCADE",pink), "sky_skylounge": ("SKY LOUNGE",amber),
    }
    text,color = names[name]
    for x in (4,244):
        d.rectangle((x,16,x+6,239),fill=color)
    for y in (11,242):
        d.line((6,y,250,y),color,8)
    if name=="lift":
        d.polygon(((24,152),(50,74),(76,152)),fill=mint)
        d.polygon(((180,103),(206,181),(232,103)),fill=amber)
    label(d,(128,128),text,43,86 if name=="lift" else 211,color,"arialbd.ttf",height=129)
