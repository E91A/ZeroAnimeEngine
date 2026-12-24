import math
import os
import sys
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from za_export import (
    ZA_TEX_CLAMP,
    ZA_TEX_CUTOUT,
    ZA_TEX_SRGB,
    hex_to_rgb,
    write_zatex,
)


def _fbm_soft(h, w, freqs=(2, 4, 8), seed=7):
    rng = np.random.default_rng(seed)
    acc = np.zeros((h, w), dtype=np.float32)
    amp = 0.55
    total = 0.0
    yy = np.linspace(0.0, 1.0, h, endpoint=False, dtype=np.float32)[:, None]
    xx = np.linspace(0.0, 1.0, w, endpoint=False, dtype=np.float32)[None, :]
    for freq in freqs:
        grid = rng.random((freq, freq), dtype=np.float32)
        gy = yy * freq
        gx = xx * freq
        y0 = np.floor(gy).astype(np.int32) % freq
        x0 = np.floor(gx).astype(np.int32) % freq
        y1 = (y0 + 1) % freq
        x1 = (x0 + 1) % freq
        ty = gy - np.floor(gy)
        tx = gx - np.floor(gx)
        ty = ty * ty * (3.0 - 2.0 * ty)
        tx = tx * tx * (3.0 - 2.0 * tx)
        v00 = grid[y0, x0]
        v10 = grid[y0, x1]
        v01 = grid[y1, x0]
        v11 = grid[y1, x1]
        layer = (v00 * (1.0 - tx) + v10 * tx) * (1.0 - ty) + (v01 * (1.0 - tx) + v11 * tx) * ty
        acc += layer * amp
        total += amp
        amp *= 0.5
    return acc / max(total, 1e-6)


def _to_rgba_u8(rgb, alpha=None):
    h, w, _ = rgb.shape
    out = np.empty((h, w, 4), dtype=np.uint8)
    out[:, :, :3] = np.rint(np.clip(rgb, 0.0, 1.0) * 255.0).astype(np.uint8)
    if alpha is None:
        out[:, :, 3] = 255
    else:
        out[:, :, 3] = np.rint(np.clip(alpha, 0.0, 1.0) * 255.0).astype(np.uint8)
    return out


def _draw_eye_cell(cell, base_hex, deep_hex, glow_hex):
    h, w, _ = cell.shape
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    u = (xx + 0.5) / w * 2.0 - 1.0
    v = (yy + 0.5) / h * 2.0 - 1.0

    # Sclera base with upper lid soft shadow wash.
    sclera_top = np.array(hex_to_rgb("#CFD6EA"), dtype=np.float32)
    sclera_bot = np.array(hex_to_rgb("#FAF6F2"), dtype=np.float32)
    st = np.clip((v + 0.55) / 0.72, 0.0, 1.0)[:, :, None]
    rgb = sclera_top * (1.0 - st) + sclera_bot * st

    rx, ry = 0.56, 0.68
    d = np.sqrt((u / rx) ** 2 + ((v - 0.06) / ry) ** 2)
    ang = np.arctan2((v - 0.06) / ry, u / rx)
    striation = 0.5 + 0.5 * np.sin(ang * 26.0) * 0.55 + 0.25 * np.cos(ang * 13.0 + 0.6)

    base = np.array(hex_to_rgb(base_hex), dtype=np.float32)
    deep = np.array(hex_to_rgb(deep_hex), dtype=np.float32)
    glow = np.array(hex_to_rgb(glow_hex), dtype=np.float32)

    vt = np.clip((v + 0.55) / 1.25, 0.0, 1.0)
    iris = deep * (1.0 - vt[:, :, None]) + base * vt[:, :, None]
    iris *= (0.90 + 0.20 * striation[:, :, None])

    crescent = np.exp(-((v - 0.34) / 0.22) ** 2) * np.clip(1.0 - (u / 0.48) ** 2, 0.0, 1.0)
    iris = iris * (1.0 - crescent[:, :, None] * 0.62) + glow * (crescent[:, :, None] * 0.85)

    upper_lid_shade = np.clip((-v - 0.05) / 0.48, 0.0, 1.0)
    iris *= (1.0 - 0.46 * upper_lid_shade[:, :, None])

    rim_ring = np.clip((d - 0.84) / 0.16, 0.0, 1.0)
    iris = iris * (1.0 - rim_ring[:, :, None] * 0.70) + deep * (rim_ring[:, :, None] * 0.70)

    pupil_d = np.sqrt((u / 0.20) ** 2 + ((v - 0.04) / 0.26) ** 2)
    pupil_m = np.clip((1.0 - pupil_d) * 9.0, 0.0, 1.0)[:, :, None]
    iris = iris * (1.0 - pupil_m) + (deep * 0.42) * pupil_m

    iris_m = np.clip((1.0 - d) * 18.0, 0.0, 1.0)[:, :, None]
    rgb = rgb * (1.0 - iris_m) + iris * iris_m

    # Upper lash arch.
    lash_curve = -0.58 + 0.42 * (u * u)
    lash_m = np.clip((1.0 - np.abs(v - lash_curve) / 0.115) * 4.0, 0.0, 1.0)
    lash_m *= np.clip((0.88 - np.abs(u)) * 6.0, 0.0, 1.0)
    ink = np.array(hex_to_rgb("#2B2238"), dtype=np.float32)
    rgb = rgb * (1.0 - lash_m[:, :, None]) + ink * lash_m[:, :, None]

    # Dual catchlights (angled pill + small sparkle diamond).
    cu = (u + 0.22) * 0.86 + (v + 0.20) * 0.50
    cv = -(u + 0.22) * 0.50 + (v + 0.20) * 0.86
    pill = np.clip((1.0 - np.sqrt((cu / 0.19) ** 2 + (cv / 0.11) ** 2)) * 8.0, 0.0, 1.0)
    spark = np.clip((1.0 - (np.abs(u - 0.24) + np.abs(v - 0.20)) / 0.12) * 6.0, 0.0, 1.0)
    hi = np.clip(pill + spark * 0.9, 0.0, 1.0)[:, :, None]
    rgb = rgb * (1.0 - hi) + np.array([1.0, 0.99, 0.97], dtype=np.float32) * hi
    cell[:, :, :3] = rgb
    cell[:, :, 3] = 1.0


def build_eyes(out_dir):
    h, w = 256, 512
    atlas = np.ones((h, w, 4), dtype=np.float32)
    specs = [
        ("#3B6EB8", "#1F2B52", "#9CDCF5"),
        ("#B86E42", "#47251D", "#FFD796"),
        ("#5D4C82", "#261E3B", "#D6B8F2"),
        ("#9A7548", "#3B281E", "#FCE1A6"),
    ]
    cw = w // 4
    for i, (b, d, g) in enumerate(specs):
        _draw_eye_cell(atlas[:, i * cw:(i + 1) * cw, :], b, d, g)
    write_zatex(
        os.path.join(out_dir, "T_Eyes.zatex"),
        _to_rgba_u8(atlas[:, :, :3], atlas[:, :, 3]),
        ZA_TEX_SRGB | ZA_TEX_CLAMP,
    )


def _stamp_leaf_cluster(canvas, alpha, cx, cy, count, spread, size_range, c_dark, c_mid, c_light, seed, round_petal=False):
    rng = np.random.default_rng(seed)
    h, w, _ = canvas.shape
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    c0 = np.array(hex_to_rgb(c_dark), dtype=np.float32)
    c1 = np.array(hex_to_rgb(c_mid), dtype=np.float32)
    c2 = np.array(hex_to_rgb(c_light), dtype=np.float32)

    items = []
    for _ in range(count):
        ang = rng.uniform(0.0, math.tau)
        rad = spread * math.sqrt(rng.uniform(0.0, 1.0))
        px = cx + math.cos(ang) * rad
        py = cy + math.sin(ang) * rad * 0.90
        sz = rng.uniform(size_range[0], size_range[1])
        rot = rng.uniform(0.0, math.tau)
        depth = 1.0 - (py - (cy - spread)) / max(spread * 2.0, 1.0)
        items.append((depth, px, py, sz, rot))
    items.sort(key=lambda t: t[0])

    for depth, px, py, sz, rot in items:
        x0 = max(0, int(px - sz * 1.4))
        x1 = min(w, int(px + sz * 1.4) + 1)
        y0 = max(0, int(py - sz * 1.4))
        y1 = min(h, int(py + sz * 1.4) + 1)
        if x1 <= x0 or y1 <= y0:
            continue
        dx = xx[y0:y1, x0:x1] - px
        dy = yy[y0:y1, x0:x1] - py
        ca, sa = math.cos(rot), math.sin(rot)
        lx = dx * ca + dy * sa
        ly = -dx * sa + dy * ca
        if round_petal:
            d = np.sqrt((lx / (sz * 0.85)) ** 2 + (ly / (sz * 0.85)) ** 2)
            # Soft scalloped lobe silhouette for blossoms and hydrangeas.
            pa = np.arctan2(ly, lx)
            lobe = 0.88 + 0.14 * np.cos(pa * 5.0)
            m = np.clip((lobe - d) * 6.0, 0.0, 1.0)
        else:
            d = np.sqrt((lx / (sz * 1.15)) ** 2 + (ly / (sz * 0.56)) ** 2)
            m = np.clip((1.0 - d) * 7.0, 0.0, 1.0)
        t = float(np.clip(depth * 0.85 + rng.uniform(-0.15, 0.18), 0.0, 1.0))
        col = c0 * (1.0 - t * 2.0) + c1 * (t * 2.0) if t < 0.5 else c1 * (2.0 - t * 2.0) + c2 * (t * 2.0 - 1.0)
        dst_a = alpha[y0:y1, x0:x1]
        canvas[y0:y1, x0:x1] = canvas[y0:y1, x0:x1] * (1.0 - m[:, :, None]) + col * m[:, :, None]
        alpha[y0:y1, x0:x1] = np.maximum(dst_a, m)


def build_foliage(out_dir):
    h, w = 512, 512
    rgb = np.zeros((h, w, 3), dtype=np.float32)
    alpha = np.zeros((h, w), dtype=np.float32)
    # 0,0 Zelkova jade-sage spray
    _stamp_leaf_cluster(rgb[:256, :256], alpha[:256, :256], 128, 128, 115, 92, (16, 26), "#2A5459", "#5A8E5E", "#A7C96F", 11, False)
    # 1,0 Sakura blush-ivory spray
    _stamp_leaf_cluster(rgb[:256, 256:], alpha[:256, 256:], 128, 128, 95, 92, (15, 25), "#C99AB3", "#FADBE3", "#FFF5F7", 23, True)
    # 0,1 Hydrangea lilac-rose cluster
    _stamp_leaf_cluster(rgb[256:, :256], alpha[256:, :256], 128, 128, 90, 90, (14, 24), "#7B78B8", "#A8A6DB", "#DF9DB5", 37, True)
    # 1,1 Calm shrub foliage
    _stamp_leaf_cluster(rgb[256:, 256:], alpha[256:, 256:], 128, 128, 110, 94, (14, 24), "#2E5A52", "#4F8564", "#8DB87A", 53, False)

    # Dilate RGB slightly into transparent border to avoid dark mip fringes.
    bg_fill = np.array(hex_to_rgb("#5A8E5E"), dtype=np.float32)
    bg_sakura = np.array(hex_to_rgb("#FADBE3"), dtype=np.float32)
    bg_hydra = np.array(hex_to_rgb("#A8A6DB"), dtype=np.float32)
    for (y0, y1, x0, x1, fc) in (
        (0, 256, 0, 256, bg_fill),
        (0, 256, 256, 512, bg_sakura),
        (256, 512, 0, 256, bg_hydra),
        (256, 512, 256, 512, bg_fill),
    ):
        mask = (alpha[y0:y1, x0:x1] < 0.05)[:, :, None]
        rgb[y0:y1, x0:x1] = np.where(mask, fc, rgb[y0:y1, x0:x1])

    write_zatex(
        os.path.join(out_dir, "T_Foliage.zatex"),
        _to_rgba_u8(rgb, alpha),
        ZA_TEX_SRGB | ZA_TEX_CUTOUT | ZA_TEX_CLAMP,
    )


def _draw_signs_pil(out_dir):
    from PIL import Image, ImageDraw, ImageFont

    img = Image.new("RGBA", (1024, 512), (250, 246, 239, 255))
    dr = ImageDraw.Draw(img)

    jp_bold = r"C:\Windows\Fonts\YuGothB.ttc"
    jp_med = r"C:\Windows\Fonts\YuGothM.ttc"
    en_bold = r"C:\Windows\Fonts\segoeuib.ttf"
    if not os.path.exists(jp_bold):
        jp_bold = r"C:\Windows\Fonts\msgothic.ttc"
    if not os.path.exists(jp_med):
        jp_med = jp_bold
    if not os.path.exists(en_bold):
        en_bold = jp_bold

    f_jp_lg = ImageFont.truetype(jp_bold, 50)
    f_jp_md = ImageFont.truetype(jp_med, 38)
    f_jp_sm = ImageFont.truetype(jp_bold, 28)
    f_en_lg = ImageFont.truetype(en_bold, 34)
    f_en_sm = ImageFont.truetype(en_bold, 22)

    # Top-left: Nagisa Academy brass-cream plaque.
    dr.rectangle([0, 0, 511, 255], fill=(246, 240, 226, 255))
    dr.rectangle([14, 14, 497, 241], outline=(168, 128, 72, 255), width=8)
    dr.rectangle([28, 28, 483, 227], outline=(42, 53, 82, 255), width=3)
    dr.text((256, 94), "私立渚高等学校", fill=(42, 53, 82, 255), font=f_jp_lg, anchor="mm")
    dr.text((256, 166), "NAGISA ACADEMY", fill=(158, 91, 76, 255), font=f_en_lg, anchor="mm")

    # Top-right: Umikaze Ramen warm crimson noren sign.
    dr.rectangle([512, 0, 1023, 255], fill=(158, 62, 76, 255))
    for k in (640, 768, 896):
        dr.line([(k, 16), (k, 239)], fill=(94, 34, 44, 255), width=4)
    dr.rectangle([528, 16, 1007, 239], outline=(247, 234, 214, 255), width=4)
    dr.text((768, 106), "海風らーめん", fill=(252, 244, 228, 255), font=f_jp_md, anchor="mm")
    dr.text((768, 178), "UMIKAZE RAMEN", fill=(255, 214, 160, 255), font=f_en_sm, anchor="mm")

    # Bottom-left: Cafe Yunagi cream & walnut signboard.
    dr.rectangle([0, 256, 511, 511], fill=(242, 233, 219, 255))
    dr.rectangle([14, 270, 497, 497], fill=(97, 63, 47, 255))
    dr.rectangle([28, 284, 483, 483], fill=(247, 241, 229, 255), outline=(218, 178, 118, 255), width=4)
    dr.text((256, 356), "喫茶 夕凪", fill=(61, 46, 53, 255), font=f_jp_lg, anchor="mm")
    dr.text((256, 424), "CAFE YUNAGI  8:00-20:00", fill=(119, 102, 130, 255), font=f_en_sm, anchor="mm")

    # Bottom-right left half: Nagisa Cider vending front.
    dr.rectangle([512, 256, 767, 511], fill=(221, 239, 248, 255))
    dr.rectangle([522, 266, 757, 326], fill=(74, 142, 224, 255))
    dr.text((640, 296), "渚サイダー", fill=(255, 250, 244, 255), font=f_jp_sm, anchor="mm")
    can_cols = [(230, 138, 123), (125, 185, 242), (242, 200, 115), (120, 172, 152)]
    for row in range(2):
        ry = 342 + row * 56
        dr.rectangle([530, ry + 36, 748, ry + 42], fill=(180, 198, 218, 255))
        for col in range(5):
            cx = 538 + col * 42
            cc = can_cols[(row * 3 + col) % len(can_cols)]
            dr.rounded_rectangle([cx, ry, cx + 28, ry + 36], radius=4, fill=cc + (255,), outline=(62, 74, 102, 255), width=2)
    dr.rectangle([536, 462, 744, 496], fill=(64, 76, 106, 255))

    # Bottom-right right half: Clean cel-red Japan postbox enamel front.
    dr.rectangle([768, 256, 1023, 511], fill=(198, 68, 72, 255))
    dr.rectangle([786, 274, 1005, 493], outline=(246, 228, 220, 255), width=5)
    dr.rectangle([820, 314, 971, 338], fill=(62, 32, 38, 255))
    dr.text((896, 392), "〒", fill=(252, 245, 238, 255), font=f_jp_lg, anchor="mm")
    dr.text((896, 452), "POST", fill=(252, 240, 230, 255), font=f_en_lg, anchor="mm")

    arr = np.asarray(img, dtype=np.uint8)
    write_zatex(os.path.join(out_dir, "T_Signs.zatex"), arr, ZA_TEX_SRGB | ZA_TEX_CLAMP)


def _draw_signs_numpy(out_dir):
    rgb = np.ones((512, 1024, 3), dtype=np.float32)
    rgb[:256, :512] = hex_to_rgb("#F6F0E2")
    rgb[12:244, 12:500] = hex_to_rgb("#A88048")
    rgb[22:234, 22:490] = hex_to_rgb("#F6F0E2")
    rgb[96:112, 110:402] = hex_to_rgb("#2A3552")
    rgb[132:146, 150:362] = hex_to_rgb("#9E5B4C")

    rgb[:256, 512:] = hex_to_rgb("#9E3E4C")
    for k in (640, 768, 896):
        rgb[16:240, k - 3:k + 3] = hex_to_rgb("#5E222C")
    rgb[104:120, 610:926] = hex_to_rgb("#FCF4E4")

    rgb[256:, :512] = hex_to_rgb("#613F2F")
    rgb[282:486, 28:484] = hex_to_rgb("#F7F1E5")
    rgb[356:372, 128:384] = hex_to_rgb("#3D2E35")

    rgb[256:, 512:768] = hex_to_rgb("#DDEFF8")
    rgb[266:326, 522:758] = hex_to_rgb("#4A8EE0")
    cols = ["#E68A7B", "#7DB9F2", "#F2C873", "#78AC98"]
    for row in range(2):
        ry = 342 + row * 56
        for col in range(5):
            cx = 538 + col * 42
            rgb[ry:ry + 36, cx:cx + 28] = hex_to_rgb(cols[(row * 3 + col) % 4])
    rgb[462:496, 536:744] = hex_to_rgb("#404C6A")

    rgb[256:, 768:] = hex_to_rgb("#C64448")
    rgb[314:338, 820:972] = hex_to_rgb("#3E2026")
    rgb[372:384, 860:932] = hex_to_rgb("#FCF5EE")
    rgb[394:406, 860:932] = hex_to_rgb("#FCF5EE")
    rgb[394:448, 890:902] = hex_to_rgb("#FCF5EE")

    write_zatex(os.path.join(out_dir, "T_Signs.zatex"), _to_rgba_u8(rgb), ZA_TEX_SRGB | ZA_TEX_CLAMP)


def build_signs(out_dir):
    try:
        import PIL  # noqa: F401
        _draw_signs_pil(out_dir)
    except Exception:
        _draw_signs_numpy(out_dir)


def build_arch_textures(out_dir):
    # Subtle velvety gouache plaster base (delicate seams, zero heavy cinder-block grid).
    h, w = 512, 512
    wash = _fbm_soft(h, w, freqs=(3, 6, 12), seed=101)
    base = np.array(hex_to_rgb("#FAF4EA"), dtype=np.float32)
    shade = np.array(hex_to_rgb("#ECE4D8"), dtype=np.float32)
    t = np.clip((wash - 0.20) * 1.10, 0.0, 1.0)[:, :, None]
    wall = shade * (1.0 - t) + base * t
    yy, xx = np.mgrid[0:h, 0:w]
    grout = ((yy % 128) < 2) | (((xx + (yy // 128) * 64) % 256) < 2)
    wall = np.where(grout[:, :, None], wall * 0.96, wall)
    write_zatex(os.path.join(out_dir, "T_Wall.zatex"), _to_rgba_u8(wall), ZA_TEX_SRGB)

    # Neutral light kawara roof tiles so tint picks slate-blue / terracotta / sage.
    u = (xx % 64) / 64.0
    v = (yy % 64) / 64.0
    arc = np.sin(u * math.pi)
    lap = np.clip(v / 0.14, 0.0, 1.0)
    tile = 0.72 + 0.24 * arc
    tile *= (0.76 + 0.24 * lap)
    tile *= (0.95 + 0.07 * _fbm_soft(h, w, freqs=(4, 8), seed=202))
    roof = np.stack([tile * 0.96, tile * 0.98, tile * 1.02], axis=-1)
    write_zatex(os.path.join(out_dir, "T_Roof.zatex"), _to_rgba_u8(roof), ZA_TEX_SRGB)

    # Smooth serene blue-slate anime road asphalt + dedicated lane-stripe road texture.
    rwash = _fbm_soft(h, w, freqs=(2, 5, 10), seed=303)
    rc0 = np.array(hex_to_rgb("#BFC6D4"), dtype=np.float32)
    rc1 = np.array(hex_to_rgb("#D5DAE3"), dtype=np.float32)
    rt = np.clip(rwash, 0.0, 1.0)[:, :, None]
    road = rc0 * (1.0 - rt) + rc1 * rt
    pjoint = ((yy % 128) < 2) | ((xx % 128) < 2)
    road = np.where(pjoint[:, :, None], road * 0.94, road)
    write_zatex(os.path.join(out_dir, "T_Road.zatex"), _to_rgba_u8(road), ZA_TEX_SRGB)

    # Shiozaka Japanese street asphalt with crisp white side edge lines & subtle sheen.
    lh, lw = 512, 256
    lwash = _fbm_soft(lh, lw, freqs=(2, 6, 12), seed=309)
    lc0 = np.array(hex_to_rgb("#5A657B"), dtype=np.float32)
    lc1 = np.array(hex_to_rgb("#6E7991"), dtype=np.float32)
    lt = np.clip(lwash, 0.0, 1.0)[:, :, None]
    lane = lc0 * (1.0 - lt) + lc1 * lt
    lyy, lxx = np.mgrid[0:lh, 0:lw].astype(np.float32)
    lu = lxx / float(lw)
    lv = lyy / float(lh)
    # Soft tire-track polish along carriage center.
    track = np.exp(-((np.abs(lu - 0.5) - 0.16) / 0.10) ** 2) * 0.07
    lane = np.clip(lane + track[:, :, None], 0.0, 1.0)
    edge_line = ((np.abs(lu - 0.065) < 0.016) | (np.abs(lu - 0.935) < 0.016))
    dash = ((np.abs(lu - 0.50) < 0.008) & ((lv * 2.0 % 1.0) < 0.42))
    paint = np.array(hex_to_rgb("#F4F2EC"), dtype=np.float32)
    lane = np.where((edge_line | dash)[:, :, None], lane * 0.14 + paint * 0.86, lane)
    write_zatex(os.path.join(out_dir, "T_Asphalt_Lane.zatex"), _to_rgba_u8(lane), ZA_TEX_SRGB)

    # Concrete Japanese sidewalk paving slabs with delicate mortar lines.
    sw_wash = _fbm_soft(256, 256, freqs=(3, 6), seed=317)
    sc0 = np.array(hex_to_rgb("#CFCAC2"), dtype=np.float32)
    sc1 = np.array(hex_to_rgb("#E3DDD4"), dtype=np.float32)
    sidewalk = sc0 * (1.0 - sw_wash[:, :, None]) + sc1 * sw_wash[:, :, None]
    syy, sxx = np.mgrid[0:256, 0:256]
    sjoint = ((syy % 64) < 2) | ((sxx % 64) < 2)
    sidewalk = np.where(sjoint[:, :, None], sidewalk * 0.86, sidewalk)
    write_zatex(os.path.join(out_dir, "T_Sidewalk.zatex"), _to_rgba_u8(sidewalk), ZA_TEX_SRGB)

    # Soft anime cedar clapboard.
    wh, ww = 256, 256
    wy, wx = np.mgrid[0:wh, 0:ww]
    grain = _fbm_soft(wh, ww, freqs=(2, 6, 16), seed=404)
    plank = (wy % 32) / 32.0
    wood_val = 0.80 + 0.14 * grain + 0.08 * np.sin(plank * math.pi)
    seam = (wy % 32) < 2
    wood = np.stack([wood_val * 1.00, wood_val * 0.82, wood_val * 0.66], axis=-1)
    wood = np.where(seam[:, :, None], wood * 0.72, wood)
    write_zatex(os.path.join(out_dir, "T_Wood.zatex"), _to_rgba_u8(wood), ZA_TEX_SRGB)

    # Warm Horimiya gate-pier brick.
    by, bx = np.mgrid[0:wh, 0:ww]
    row = by // 32
    bx_off = (bx + (row % 2) * 32) % 64
    by_off = by % 32
    mortar = (bx_off < 3) | (by_off < 3)
    bvar = _fbm_soft(wh, ww, freqs=(4, 8), seed=505)
    bc_a = np.array(hex_to_rgb("#C47864"), dtype=np.float32)
    bc_b = np.array(hex_to_rgb("#A65E4E"), dtype=np.float32)
    bt = np.clip(bvar, 0.0, 1.0)[:, :, None]
    brick = bc_a * (1.0 - bt) + bc_b * bt
    brick = np.where(mortar[:, :, None], np.array(hex_to_rgb("#E2DAD0"), dtype=np.float32), brick)
    write_zatex(os.path.join(out_dir, "T_Brick.zatex"), _to_rgba_u8(brick), ZA_TEX_SRGB)

    # Anime classroom window with sheer parted curtains and sky reflection.
    vy, vx = np.mgrid[0:h, 0:w].astype(np.float32) / float(h)
    sky_t = np.array(hex_to_rgb("#7DB9F2"), dtype=np.float32)
    sky_b = np.array(hex_to_rgb("#EAF4FB"), dtype=np.float32)
    st = np.clip(vy * 1.15, 0.0, 1.0)[:, :, None]
    win = sky_t * (1.0 - st) + sky_b * st
    diag = np.clip((1.0 - np.abs((vx * 0.8 + vy * 0.55) - 0.56) / 0.11) * 3.0, 0.0, 1.0)
    diag2 = np.clip((1.0 - np.abs((vx * 0.8 + vy * 0.55) - 0.72) / 0.04) * 3.0, 0.0, 1.0)
    win = win + np.array([0.24, 0.24, 0.22], dtype=np.float32) * np.clip(diag + diag2 * 0.8, 0.0, 1.0)[:, :, None]

    # Soft sheer parted curtains near sides.
    edge_l = 0.24 + 0.11 * np.cos(vy * math.pi)
    edge_r = 1.0 - edge_l
    curtain_m = np.clip((edge_l - vx) * 28.0, 0.0, 1.0) + np.clip((vx - edge_r) * 28.0, 0.0, 1.0)
    curtain_m = np.clip(curtain_m, 0.0, 1.0)
    fold = 0.90 + 0.10 * np.sin(vx * 52.0)
    curtain_col = np.array(hex_to_rgb("#F7F2E8"), dtype=np.float32) * fold[:, :, None]
    win = win * (1.0 - curtain_m[:, :, None] * 0.78) + curtain_col * (curtain_m[:, :, None] * 0.78)

    frame = (vx < 0.04) | (vx > 0.96) | (vy < 0.04) | (vy > 0.96) | (np.abs(vx - 0.5) < 0.022) | (np.abs(vy - 0.56) < 0.018)
    win = np.where(frame[:, :, None], np.array(hex_to_rgb("#F0EAE0"), dtype=np.float32), win)
    write_zatex(os.path.join(out_dir, "T_Window.zatex"), _to_rgba_u8(win), ZA_TEX_SRGB | ZA_TEX_CLAMP)

    white = np.full((4, 4, 4), 255, dtype=np.uint8)
    write_zatex(os.path.join(out_dir, "T_White.zatex"), white, ZA_TEX_SRGB)


def build_all_textures(out_dir):
    os.makedirs(out_dir, exist_ok=True)
    build_eyes(out_dir)
    build_foliage(out_dir)
    build_signs(out_dir)
    build_arch_textures(out_dir)
    print(f"anime_textures wrote 12 shared textures to {out_dir}")


if __name__ == "__main__":
    default_out = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "assets", "textures")
    target = sys.argv[1] if len(sys.argv) > 1 else default_out
    build_all_textures(target)
