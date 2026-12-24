"""Paint the tile set for Asterfall. All motifs are drawn in texture space.

A tile's RGB supplies the pigment. On facades and signs the fourth channel is
a light mask, independent of coverage. The geometry is opaque even at night.
"""
import math
from pathlib import Path
from random import Random

import numpy as np
from PIL import Image, ImageDraw, ImageFont

from za_export import ZA_TEX_SRGB, ZA_TEX_CUTOUT, write_zatex


STONE, ROAD, ROOF, LIME, TIMBER = ("AF_" + s + ".zatex" for s in
                                  ("Stone", "Setts", "Slates", "Lime", "Oak"))
LEAVES = "AF_Canopy.zatex"
SHEETS = {
    "Guild": ("shutter", "rosewood", "sea", "lattice", "tall", "lancet", "dormer", "port",
              "door", "iron", "bread", "teas", "books", "tailor", "inn", "flowers"),
    "Crown": ("blue", "red", "crest", "dial", "spokes", "garden", "ivy", "awning",
              "bakery", "tea", "library", "cloth", "lodge", "florist", "clock", "relief"),
    "Quay": ("glass", "office", "tiles", "steel", "loft", "train", "stores", "tech",
             "cafe", "metro", "pharmacy", "music", "ribbon", "night", "motel", "gate"),
    "Rooms": ("slide", "daylight", "skypane", "opal", "runner", "ocean", "quilt", "plum",
              "vista", "sunrise", "royal", "maproom", "stacks", "folio", "paperwall", "inlay"),
    "Posters": ("rail", "coffee", "teaboard", "chalk", "breadboard", "flight", "vinyl", "wave",
                "prism", "keys", "scanner", "album", "rosewall", "celadon", "crest_room", "star_chart"),
    "Heights": ("sign_loft", "sign_office", "sign_gallery", "sign_lounge", "sign_diner", "sign_atelier",
                "sky_suite", "sky_conservatory", "sky_recital", "sign_needle", "sky_arcade_room",
                "sky_skylounge", "lift", "racer", "comet", "garden_game"),
    "Views": ("row0", "row1", "row2", "row3", "row4", "row5", "row6", "row7",
              "tower0", "tower1", "tower2", "tower3", "tower4", "tower5", "tower6", "tower7"),
}
INDEX = {name: ("AF_" + sheet + ".zatex", i)
         for sheet, names in SHEETS.items() for i, name in enumerate(names)}
IVORY, GOLD, INK = "#fff2c6", "#f7bd4c", "#243049"
SHOP_NAMES = ("DAWN BAKERY", "LEAF & KETTLE", "STAR BOOKS", "VELVET", "THE LARK", "IRIS")
SHOP_COLORS = ("#b14734", "#166d66", "#283f6b", "#67436a", "#164755", "#b55164")


def panel(name):
    tex, i = INDEX[name]
    # Each tile has a replicated border so bilinear samples stay within it.
    if tex == "AF_Heights.zatex":
        u, v = (i%2)*.5, (i//2)*.125
        return tex, (u+5.5/512, v+1.5/512, u+.5-5.5/512, v+.125-1.5/512)
    u = (i % 4) * .25
    v = (i // 4) * .25
    pad = 5.5 / 1024
    return tex, (u + pad, v + pad, u + .25 - pad, v + .25 - pad)


def rgba(color, strength=0):
    return (*bytes.fromhex(color.lstrip("#")), strength)


def tone(color, delta):
    return tuple(int(np.clip(x + delta, 0, 255)) for x in rgba(color)[:3]) + (0,)


def label(d, xy, text, size, maxwidth, color, font="georgiab.ttf", height=0):
    for file in (font, "arialbd.ttf", "DejaVuSans-Bold.ttf"):
        try:
            face = ImageFont.truetype(file, size)
            width = face.getlength(text)
            if width > maxwidth:
                face = ImageFont.truetype(file, max(8, int(size * maxwidth / width)))
            break
        except OSError:
            face = None
    face = face or ImageFont.load_default(size)
    if height:
        # Draw lettering to compensate for the aspect of the board in meters.
        mask = face.getmask(text, mode="L")
        w, h = mask.size
        glyphs = Image.frombytes("L", (w, h), bytes(mask))
        d.bitmap((xy[0]-w//2, xy[1]-height//2), glyphs.resize((w, height)), fill=color)
    else:
        d.text(xy, text, fill=color, font=face, anchor="mm")


def star(d, x, y, radius, color, n=4, angle=0, ratio=.32):
    pts = []
    for k in range(n * 2):
        a = angle + k * math.pi / n
        r = radius * (ratio if k % 2 else 1.0)
        pts.append((x + math.sin(a) * r, y - math.cos(a) * r))
    d.polygon(pts, fill=color)


def ring(d, x, y, r, color, w=2):
    d.ellipse((x - r, y - r, x + r, y + r), outline=color, width=w)


def rosette(d, x, y, r, clock=False, light=0):
    g, p = rgba(GOLD, light), rgba(IVORY, light)
    d.ellipse((x-r, y-r, x+r, y+r), fill=rgba("#1c3855"))
    for s, w, c in ((1, 5, g), (.93, 2, p), (.74, 3, g), (.58, 2, g), (.42, 2, p)):
        ring(d, x, y, r*s, c, w)
    for i in range(60):
        a = math.tau*i/60
        u, v = math.sin(a), -math.cos(a)
        q = .78 if i % 5 == 0 else .87
        d.line((x+u*r*q, y+v*r*q, x+u*r*.91, y+v*r*.91), fill=p, width=4 if q < .8 else 1)
        if i % 5 == 0:
            ring(d, x+u*r*.56, y+v*r*.56, .15*r, g, 2)
    if clock:
        for a, length in ((1.06, .72), (-.94, .51)):
            u, v = math.sin(a), -math.cos(a)
            d.line((x-u*r*.14, y+v*r*.14, x+u*r*length, y-v*r*length), p, 6)
        star(d, x, y, r*.18, g, 8)
    else:
        star(d, x, y, r*.78, g, 8, ratio=.28)
        star(d, x, y, r*.65, p, 4)
        star(d, x, y, r*.32, rgba("#19849b", light))
        star(d, x, y, r*.17, p)


def paint_window(d, style):
    sash = ("#397572", "#943e36", "#477590", "#614335")[style % 4]
    wood = rgba("#432e35")
    frame = rgba("#f7d8a2")
    d.rectangle((0, 0, 255, 255), fill=wood)
    l, r = (47, 209) if style < 4 else (12, 244)
    d.rectangle((l-6, 8, r+6, 247), fill=frame)
    d.rectangle((l, 10, r, 240), fill=rgba("#11223c"))
    for y in range(15, 235):
        t = 1 - y/235
        c = (int(26+50*t), int(51+75*t), int(70+93*t), 218)
        d.line((l+6, y, r-6, y), c)
    for x in range(l+9, r-10, 17):
        d.polygon(((x, 224), (x, 208), (x+7, 152+(x % 41)), (x+12, 231)), rgba("#242d4a", 148))
    for k in ((0, 20, 72) if style%3==0 else (46,)):
        d.polygon(((l+6, 123+k), (r-6, 20+k), (r-6, 32+k), (l+6, 135+k)), rgba("#94bdd0", 223))
    # Folded curtains and their tiebacks.
    for side in (-1, 1):
        a = (l+6) if side == 1 else (r-6)
        for k, color in ((1, "#b99b83"), (.8, "#f7dfb4"), (.55, "#e1c4a4"), (.30, "#fff1bd")):
            d.polygon(((a, 14), (a+side*54*k, 14), (a+side*10*k, 157),
                       (a+side*22*k, 230), (a, 230)), rgba(color, 40))
        d.line((a, 157, a+side*14, 157), wood, 4)
    for y in (68, 153):
        d.rectangle((l, y-3, r, y+3), fill=wood)
        d.line((l, y-3, r, y-3), frame, 2)
    for x in ((128,) if style <= 3 else (76, 128, 180)):
        d.rectangle((x-4, 12, x+4, 235), fill=wood)
        d.line((x-3, 12, x-3, 235), frame, 2)
    if style < 4:
        for x in (4, 218):
            d.rectangle((x, 10, x+34, 241), fill=rgba(sash))
            for y in range(16, 236, 10):
                d.line((x+4, y, x+30, y), tone(sash, -35), 3)
                d.line((x+4, y+3, x+30, y+3), tone(sash, 31), 2)
            for y in (46, 187):
                d.rectangle((x+1, y, x+33, y+6), fill=wood)
                d.ellipse((x+6, y, x+10, y+4), fill=frame)
    elif style == 5:
        for x in (43, 102, 158, 214):
            d.polygon(((x, 14), (x+25, 50), (x, 85), (x-25, 50)), fill=rgba("#2776a1", 250),
                      outline=rgba(GOLD), width=3)
            star(d, x, 50, 20, rgba(IVORY, 245))
        for y in range(83, 242, 32):
            for x in range(31, 240, 32):
                d.polygon(((x, y), (x+16, y+16), (x, y+32), (x-16, y+16)),
                          outline=rgba("#d1a96e"), width=2)
    elif style == 7:
        d.rectangle((0, 0, 255, 255), fill=rgba("#975237"))
        rosette(d, 128, 128, 119, light=115)
    d.rectangle((1, 1, 254, 254), outline=wood, width=4)


def paint_door(d, style):
    for x in range(0, 256, 16):
        d.rectangle((x, 0, x+14, 255), fill=tone(("#684335", "#225562")[style], x % 9 - 5))
    for x in (8, 131):
        for y0, y1 in ((8, 74), (83, 171), (184, 245)):
            d.rectangle((x, y0, x+116, y1), outline=rgba("#342433"), width=6)
            d.rectangle((x+7, y0+5, x+109, y1-5), outline=rgba("#b38657"), width=3)
        d.rectangle((x+10, 15, x+106, 68), fill=rgba("#28516c", 185))
        for j in range(2):
            for k in range(4):
                star(d, x+24+23*k, 28+24*j, 11, rgba("#c39b61"))
        d.rectangle((x+3, 169, x+111, 178), fill=rgba("#302a35"))
    for x in (106, 150):
        ring(d, x, 139, 12, rgba(GOLD), 5)
    d.line((128, 0, 128, 255), rgba("#322632"), 4)


def shop_window(d, k, rng):
    base = SHOP_COLORS[k]
    d.rectangle((0, 0, 255, 255), fill=rgba("#222038"))
    for y in range(15, 232):
        d.line((6, y, 250, y), (40+int(y*.35), 42+int(y*.21), 49+int(y*.10), 212))
    for y in (117, 200):
        for j in range(0, 10):
            x = 14+23*j
            col = rng.choice(("#f3aa59", "#ffcb7c", "#c26348", "#589d85", "#f6d6aa", "#f2aeac"))
            if k == 0:
                d.ellipse((x, y-22, x+14, y), fill=rgba(col, 168))
                d.line((x, y-12, x+10, y-16), rgba(IVORY, 184), 2)
            elif k == 2:
                for i in range(3):
                    h = rng.randint(29, 68)
                    d.rectangle((x+i*7, y-h, x+i*7+6, y), fill=rgba(rng.choice((base, col, "#ba7865")), 58))
                    d.line((x+i*7, y-h+6, x+i*7+5, y-h+6), rgba(GOLD, 115), 2)
            elif k == 5:
                d.polygon(((x-8, y-22), (x+12, y-22), (x+8, y), (x-3, y)), fill=rgba("#ae5c40", 100))
                for i in range(11):
                    a, b = x+rng.randint(-9, 11), y-rng.randint(27, 50)
                    d.ellipse((a-5, b-5, a+6, b+5), fill=rgba(col, 115))
            else:
                h = rng.randint(12, 35)
                d.rounded_rectangle((x, y-h, x+15, y), 5, fill=rgba(col, 108))
                d.rectangle((x+4, y-h-8, x+11, y-h), fill=rgba(col, 110))
                d.line((x, y-h//2, x+14, y-h//2), rgba(IVORY, 139), 5)
        d.rectangle((6, y, 250, y+7), fill=rgba("#342536"))
        d.line((6, y, 250, y), rgba("#c49167"), 2)
    d.polygon(((8, 78), (110, 9), (159, 9), (8, 118)), fill=rgba("#796064", 160))
    for x in (62, 128, 194):
        d.rectangle((x-2, 0, x+2, 232), fill=rgba("#3f2930"))
        d.line((x, 6, x, 28), rgba(GOLD), 2)
        d.ellipse((x-9, 23, x+9, 44), fill=rgba("#fff895", 255))
    d.rectangle((0, 220, 255, 255), fill=rgba(base))
    d.rectangle((0, 0, 255, 255), outline=rgba(base), width=11)
    d.rectangle((5, 5, 250, 250), outline=rgba(GOLD), width=2)


def crown_tile(d, name, rng):
    if name in SHEETS["Crown"][8:14]:
        i = SHEETS["Crown"].index(name)-8
        paint = rgba(SHOP_COLORS[i])
        d.rectangle((0, 0, 255, 255), fill=paint)
        for pad in (6, 14):
            d.rounded_rectangle((pad, pad, 255-pad, 255-pad), 12, outline=rgba(GOLD), width=3)
        for x in (30, 226):
            for y in (36, 220):
                star(d, x, y, 11, rgba(IVORY, 110))
        for y in (60, 196):
            d.line((50, y, 206, y), rgba(GOLD), 3)
            star(d, 128, y, 17, rgba(IVORY, 100))
        # Lettering stretches to a wide shop fascia on the mesh.
        label(d, (128, 126), SHOP_NAMES[i], 36, 207, rgba(IVORY, 210), height=74)
        return
    if name in ("blue", "red", "crest"):
        base = {"blue":"#145998", "red":"#bd2948", "crest":"#116363"}[name]
        for x in range(256):
            d.line((x, 0, x, 255), tone(base, 12*math.sin(x*.085)+6*math.sin(x*.24)))
        for x in (12, 20, 236, 244):
            d.line((x, 0, x, 255), rgba(GOLD), 3)
        for y in (23, 197):
            d.line((10, y, 246, y), rgba(GOLD), 3)
            for x in range(36, 231, 23):
                star(d, x, y, 9, rgba(IVORY))
        for x in (61, 195):
            for k in range(7):
                s = 1 if x < 128 else -1
                d.polygon(((x+s*k*6, 106+k*7), (x-s*12+s*k*6, 83+k*8), (x+s*k*6+5*s, 110+k*7)),
                          rgba(GOLD))
        star(d, 128, 107, 68, rgba(GOLD), 8, ratio=.25)
        star(d, 128, 107, 52, rgba(IVORY), 4, ratio=.26)
        star(d, 128, 107, 27, rgba(base))
        star(d, 128, 107, 15, rgba(GOLD))
        for y in (163, 177, 219):
            star(d, 128, y, 8, rgba(IVORY))
    elif name in ("dial", "clock", "spokes", "relief"):
        d.rectangle((0, 0, 255, 255), fill=rgba("#b89261"))
        rosette(d, 128, 128, 127, name == "clock", 210 if name == "clock" else 80)
    elif name in ("ivy", "garden"):
        d.rectangle((0, 0, 255, 255), fill=rgba("#174037"))
        for k in range(850):
            x, y = rng.randrange(256), rng.randrange(256)
            r = rng.randint(3, 13)
            color = rng.choice(["#35744c", "#79a651", "#3d8d69", "#acbe59", "#48724e"])
            if name == "garden" and k > 550:
                color = rng.choice(("#fff1ba", "#f2788d", "#db3e5a", "#faaaa2", "#fffafa"))
            d.ellipse((x, y, x+r, y+r), fill=rgba(color))
    elif name == "awning":
        d.rectangle((0, 0, 255, 255), fill=rgba("#fff1c7"))
        for x in range(0, 256, 64):
            d.rectangle((x, 0, x+30, 255), fill=rgba("#bb4840"))


def facade(d, index, rng, *, highrise=False):
    """Cool mirror glass with occasional lighted rooms and reflected skylines."""
    colors = ("#5c92ae", "#568598", "#669dc1", "#546b85", "#787ba9",
              "#7098bd", "#48789c", "#6a8494")
    mullions = ("#223651", "#e7e6d9", "#cfc8c4", "#30445e", "#6c626a",
                "#c4ccce", "#394668", "#243551")
    col = colors[index]
    trim = rgba(mullions[index])
    nx, ny = (8 + 2*(index % 2), 8) if highrise else (4, 2)
    d.rectangle((0, 0, 255, 255), fill=trim)
    heights = [rng.randint(82, 205) for _ in range(nx)]
    for j in range(ny):
        for i in range(nx):
            x0, x1 = i*256//nx+2, (i+1)*256//nx-2
            y0, y1 = j*256//ny+2, (j+1)*256//ny-3
            lit = rng.choice((32, 32, 32, 49, 64, 130, 180, 214))
            delta = rng.randrange(-18, 19)
            for y in range(y0, y1+1):
                k = delta + 22*(1-y/255) - 46*(y>heights[i]) + 14*(y-y0)/(y1-y0)
                c = (*tone(col, k)[:3], lit)
                d.line((x0, y, x1, y), c)
                if (y+x0*2) % 147 < 43:
                    d.line((x0, y, x1, y), (*tone(col, k+18)[:3], lit))
            d.line((x0, y0, x1, y0), rgba("#344359"), 2)
            d.line((x0, y1, x1, y1), rgba("#9cb8cf"))
            if rng.randrange(3) == 1:
                b = rng.randint(4, max(5, (y1-y0)//2))
                for dy in range(3, b, 3):
                    d.line((x0+1, y0+dy, x1-1, y0+dy), (*tone(col, 39)[:3], lit//3))
    if not highrise:
        for i in range(1, 4):
            d.line((i*64, 0, i*64, 255), trim, 6)
        for y in (0, 128, 253):
            d.line((0, y, 255, y), trim, 7)
            d.line((0, y+3, 255, y+3), rgba(INK), 3)


def quay_tile(d, name, rng):
    i = SHEETS["Quay"].index(name)
    if name == "train":
        d.rectangle((0, 0, 255, 255), fill=rgba("#eff8ff"))
        for y, h, color in [(3, 29, "#495477"), (36, 8, "#26a4b9"), (47, 127, "#263456"),
                            (181, 32, "#127b9e"), (219, 7, "#e69050"), (242, 12, INK)]:
            d.rectangle((0, y, 255, y+h), fill=rgba(color))
        for x in (4, 130):
            d.rounded_rectangle((x, 54, x+121, 164), 9, fill=rgba("#4d81a8", 175))
            d.line((x+10, 62, x+100, 62), rgba("#fff8cf", 240), 7)
            d.polygon(((x+7, 133), (x+92, 63), (x+111, 63), (x+18, 158), (x+7, 158)),
                      rgba("#88c9dd", 148))
            d.line((x+40, 56, x+40, 163), rgba("#263959"), 3)
        return
    if i < 8:
        facade(d, i, rng)
        if i >= 6:
            for y in (48, 105, 163, 225):
                for x in range(4, 250, 9):
                    key = rng.choice((GOLD, "#da516d", "#488981", IVORY, "#7172cc", "#a9ced1"))
                    d.rectangle((x, y-rng.randint(9, 28), x+7, y), rgba(key, 123))
                d.rectangle((0, y, 255, y+5), fill=rgba("#e6ebe7", 145))
            for x in (0, 63, 128, 192, 254):
                d.line((x, 0, x, 255), rgba("#344352"), 5)
        return

    korean, sub, color, accent = (
        ("커피", "EMBER  COFFEE", "#3f2643", "#ffba6f"),
        ("중앙역", "MERIDIAN", "#10244c", "#36efff"),
        ("약국", "24 H   CARE", "#003341", "#75ffb5"),
        ("레코드", "NOVA   RECORDS", "#27154e", "#f673c8"),
        ("편의점", "MART  365", "#11668a", "#efff70"),
        ("노래방", "COMET  CLUB", "#391855", "#f451b1"),
        ("호텔", "ORBIT  HOTEL", "#1f3053", "#ff7153"),
        ("관문", "STAR  GATE", "#1b224d", "#b687ff"))[i-8]
    d.rectangle((0, 0, 255, 255), fill=rgba(color, 24))
    for p in (6, 12):
        d.rounded_rectangle((p, p, 255-p, 255-p), 11, outline=rgba(accent, 210), width=3)
    if name == "pharmacy":
        for v in [(124, 22, 132, 72), (99, 43, 157, 51)]:
            d.rectangle(v, fill=rgba(accent, 255))
    elif name == "cafe":
        d.pieslice((95, 23, 154, 72), 0, 180, fill=rgba(accent, 255))
        d.line((96, 73, 158, 73), rgba(accent, 255), 3)
        for x in (114, 125, 136):
            d.line((x, 26, x+3, 34, x, 43), rgba(accent, 255), 3)
    else:
        ring(d, 128, 49, 25, rgba(accent, 200), 3)
        star(d, 128, 49, 31, rgba(accent, 255))
    label(d, (128, 127), korean, 78, 195, rgba(accent, 245), "malgunbd.ttf")
    label(d, (128, 204), sub, 21, 218, rgba("#ffffff", 225), "arialbd.ttf")


def backstreet(d, index, rng):
    color = ("#fce5b5", "#f8f2d6", "#f1ab80", "#efb29d", "#dbe6de", "#f8d69b",
             "#e0e0b8", "#fff4d2")[index]
    beam = rgba(("#744436", "#71605b", "#9d6543", "#6d4e51")[index % 4])
    d.rectangle((0, 0, 255, 255), fill=rgba(color))
    for y in (0, 85, 171, 254):
        d.line((0, y, 255, y), beam, 6)
        d.line((0, y+5, 255, y+5), tone(color, -51), 5)
    for x in (2, 253) if index % 2 else (1, 64, 128, 191, 254):
        d.line((x, 0, x, 255), beam, 5)
    for x in (31, 95, 159, 223):
        for y in (44, 129, 213):
            lit = rng.choice([240, 182, 0, 0, 0, 75])
            d.rectangle((x-16, y-22, x+16, y+24), fill=beam)
            d.rectangle((x-12, y-18, x+12, y+19), fill=rgba("#375072", lit))
            d.line((x, y-18, x, y+20), beam, 2)
            d.line((x-12, y-3, x+12, y-3), beam, 2)
            d.line((x-21, y+25, x+21, y+25), rgba("#73503c"), 6)
            if index % 2:
                for s in (-21, 21):
                    d.line((x+s, y-21, x+s, y+19), rgba("#35807f"), 8)


def sheet_pixels(sheet):
    out = np.empty((1024, 1024, 4), dtype=np.uint8)
    rng = Random(31)
    for index, name in enumerate(SHEETS[sheet]):
        tile = Image.new("RGBA", (256, 256))
        d = ImageDraw.Draw(tile)
        if sheet == "Heights":
            from asterfall_decor import heights
            heights(d, name, rng)
        elif sheet in ("Rooms", "Posters"):
            from asterfall_decor import draw
            draw(d, name, rng)
        elif sheet == "Guild":
            if index < 8:
                paint_window(d, index)
            elif index < 10:
                paint_door(d, index-8)
            else:
                shop_window(d, index-10, rng)
        elif sheet == "Crown":
            crown_tile(d, name, rng)
        elif sheet == "Quay":
            quay_tile(d, name, rng)
        elif index < 8:
            backstreet(d, index, rng)
        else:
            facade(d, index-8, rng, highrise=True)
        a = np.asarray(tile)
        # Interpolate pigment and lamp mask independently (straight alpha).
        xy = np.linspace(0, 255, 246).round().astype(int)
        y, x = 256*(index//4), 256*(index%4)
        out[y:y+256, x:x+256] = np.pad(a[xy[:, None], xy], ((5, 5), (5, 5), (0, 0)), mode="edge")
    if sheet == "Heights":
        strips = out.reshape(4,256,4,256,4).transpose(0,2,1,3,4).reshape(8,2,256,256,4)
        strips = strips.reshape(8,2,64,4,256,4).mean(axis=3).astype(np.uint8)
        return np.ascontiguousarray(strips.transpose(0,2,1,3,4).reshape(512,512,4))
    return out


def noise(rng, n, kx, ky=None):
    """Periodic value noise, in units of one standard deviation."""
    ky = ky or kx
    data = rng.standard_normal((ky, kx)).astype(np.float32)
    u, v = np.arange(n) * (kx/n), np.arange(n)[:, None] * (ky/n)
    x, y = u.astype(int), v.astype(int)
    a, b = u-x, v-y
    a, b = a*a*(3-2*a), b*b*(3-2*b)
    lo = data[y, x]*(1-a) + data[y, (x+1)%kx]*a
    hi = data[(y+1)%ky, x]*(1-a) + data[(y+1)%ky, (x+1)%kx]*a
    return lo*(1-b) + hi*b


def relief(name, seed, n=512):
    """Bevels, occlusion and slight hue shifts in the masonry and timber."""
    rng = np.random.default_rng(seed)
    y, x = np.indices((n, n), dtype=np.float32) / n
    var = noise(rng, n, 8)
    fine = noise(rng, n, 48)
    stain = noise(rng, n, 3)
    detail = var*3.1 + fine*2.7 + stain*2.7 + noise(rng, n, 130)*1.8
    value = 242 + detail
    if name == ROOF:
        sy = y*12
        row = np.floor(sy)
        u = (x*12 + row*.5) % 1
        sy += .17 * (2*u-1)**2
        row = np.floor(sy)
        u, v = (x*12 + row*.5) % 1, sy%1
        tint = rng.normal(0, 9.5, (12, 12))[row.astype(int)%12, ((x*12+row*.5)%12).astype(int)]
        value = (207 + tint + 32*v - 35*np.exp(-v*10) - 25*(u<.033)
                 + 18*(v>.91) + 10*(u>.93) + detail)
    elif name == TIMBER:
        value = (224 + detail + 12*noise(rng, n, 3, 73) + 8*noise(rng, n, 13, 144)
                 - 35*((y*6 + var*.018)%1<.038))
    elif name in (STONE, ROAD):
        rows, cols = (11, 8) if name == ROAD else (8, 5)
        v = (y + .002*var + .0009*fine) * rows
        j = (np.floor(v)%rows).astype(int)
        u = (x + .004*noise(rng, n, 12) + .0013*fine) * cols + j*.5
        i = (np.floor(u)%cols).astype(int)
        swatches = rng.normal(0, 9.5 if name == ROAD else 6.7, (rows, cols))[j, i]
        u, v = u%1, v%1
        du, dv = (.5 - np.abs(u-.5)) * (rows/cols), .5 - np.abs(v-.5)
        bevel = .13 if name == ROAD else .058
        distance = bevel - np.hypot(np.maximum(0, bevel-du), np.maximum(0, bevel-dv))
        distance = np.where(np.minimum(du, dv)>bevel, np.minimum(du, dv), distance)
        value = 230 + swatches + detail
        value -= np.clip(1 - distance/.045, 0, 1) * (88 if name == ROAD else 62)
        value += np.exp(-((distance-.052)*38)**2) * np.where((du<dv)==(u<.5), 14, -15)
    out = np.empty((n, n, 4), dtype=np.uint8)
    out[:, :, 3] = 255
    for ch, warm in enumerate((2.3, .6, -2.6)):
        out[:, :, ch] = np.clip(value + warm*(stain+.6*var), 0, 255)
    return out


def spray():
    """A branch made of overlapping leaves for the crown edges."""
    rng = Random(87)
    tile = Image.new("RGBA", (256, 256), (184, 213, 182, 0))
    d = ImageDraw.Draw(tile)
    for k in range(165):
        a = rng.uniform(-math.pi, math.pi)
        r = 104*math.sqrt(rng.random())
        x, y = 128+math.cos(a)*r, 133+math.sin(a)*r*.9
        a += rng.uniform(-1.3, 1.3)
        w, h = rng.uniform(5, 11), rng.uniform(9, 21)
        col = rng.choice(("#b9d1c2", "#fcffd8", "#cad89c", "#e7f2c9", "#f7efb1"))
        p = [(x+math.cos(a)*u*h-math.sin(a)*v*w, y+math.sin(a)*u*h+math.cos(a)*v*w)
             for u, v in ((-1, 0), (-.4, .8), (.2, .95), (1, 0), (.23, -.75), (-.3, -.8))]
        d.polygon(p, fill=rgba(col, 255))
    return np.asarray(tile)


def build_materials(folder):
    folder = Path(folder)
    for sheet in SHEETS:
        write_zatex(folder / ("AF_"+sheet+".zatex"), sheet_pixels(sheet))
    for i, name in enumerate((STONE, ROAD, ROOF, LIME, TIMBER)):
        write_zatex(folder / name, relief(name, i+30))
    write_zatex(folder / LEAVES, spray(), ZA_TEX_SRGB | ZA_TEX_CUTOUT)
