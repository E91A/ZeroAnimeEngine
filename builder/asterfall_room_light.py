"""Room-space shadow and daylight atlas. Two RG layers share one RGBA texture.

A room only needs one tile per walkable level, regardless of how often the
building appears. The UVs live in the unused outline normal of the room mesh.
No runtime light traversal or per-building textures are needed.
"""
from math import ceil

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

from za_export import write_zatex, ZA_TEX_CLAMP, ZA_TEX_NO_MIPS

NAME = "AF_Indoor.zatex"
WIDTH, HEIGHT, DENSITY, BORDER = 1024, 1216, 14, 3


def _blur(image, radius):
    return np.asarray(image.filter(ImageFilter.GaussianBlur(radius)), np.float32) / 255.


def _project(xyz, indices, shape, slope, low, high):
    """Rasterize a height slice. Top surfaces and feet use different penumbrae."""
    h, w = shape
    image = Image.new("L", (w, h))
    draw = ImageDraw.Draw(image)
    y = xyz[indices, 1]
    sel = (y.min(axis=1) < high) & (y.max(axis=1) > low)
    xy = xyz[:, (0, 2)] - xyz[:, 1:2].clip(low, high) * np.array(slope, np.float32)
    triangles = np.rint(xy[indices[sel]] * DENSITY).astype(np.int32)
    # Vertical wall trims often project to the same pixel. Discard points,
    # retaining thin edges (chair legs and the spindles along loft stairs).
    extent = np.ptp(triangles, axis=1)
    triangles = triangles[extent.max(axis=1) >= 1]
    for tri in triangles.reshape(-1, 6).tolist():
        draw.polygon(tri, fill=255)
    return image


def _daylight(room, x, z, y):
    """Project the transoms and arched upper panes back onto the floor."""
    light = np.zeros((z.size, x.size), np.float32)
    for (px, base, pz), (nx, _, nz), w, h, arched in room.windows:
        distance = (x-px)*nx + (z-pz)*nz
        u = ((x-px)*nz - (z-pz)*nx - distance*.31)/w
        v = (distance*.81 + y-base)/h
        visible = (abs(u)<.5) & (v>0) & (v<1) & (distance>0)
        if arched:
            visible &= (u*u + np.maximum(v-1+w/(2*h), 0)**2 * (h/w)**2 < .25)
        bars = (abs(u)<.022) | (abs(v-.597)<.018)
        if w > 2.65:
            bars |= abs(abs(u)-.262)<.014
        projected = np.where(bars, .14, 1.) * np.clip(1.02 - distance*.027, .51, 1)
        np.maximum(light, np.where(visible, projected, 0), out=light)
    if not y and room.p.span:
        # A soft pool of light comes from the fanlight above the entrance.
        r = (x-room.p.x + (z-room.b)*.26)/(room.p.span*.61)
        depth = (z-room.b)/(room.p.lintel*1.41)
        light += .64*np.maximum(0, 1-r*r-depth*depth)**2
    return _blur(Image.fromarray(np.uint8(255*np.minimum(1, light))), .058*DENSITY)


def _texture(room, pts, indices, shape, left, back, y):
    h, w = shape
    x = left + np.arange(w, dtype=np.float32)[None, :]/DENSITY
    z = back + np.arange(h, dtype=np.float32)[:, None]/DENSITY
    local = pts - np.array([left, y, back], np.float32)
    low = .082 if y == 0 else .03
    heels = _project(local, indices, shape, (0,0), low, .32)
    cover = _project(local, indices, shape, (0,0), low, 1.64)
    shade = _project(local, indices, shape, (.38,.268), low, min(3.2, room.h-y-.64))
    edge = np.minimum(room.a-abs(x), room.b-abs(z))
    if room.kind == "lookout":
        edge = 6.42-np.sqrt(x*x+z*z)
    # Occlusion accumulates at the skirting and directly below fixed feet.
    # A wider, softer pool extends beyond the table, counter or cabinet.
    skirting = np.clip(1-(edge-.23)*1.69, 0, 1)**2
    if y == 0:
        skirting *= np.where((z>0) & (abs(x-room.p.x)<room.p.span/2), 0, 1)
    contact = .38*_blur(heels, .071*DENSITY) + .28*_blur(cover, .278*DENSITY)
    direct = _blur(shade, .079*DENSITY)
    shadow = np.clip(contact + .32*direct + .38*skirting, 0, 1)
    sun = _daylight(room, x, z, y) * (1-.95*direct)
    return np.rint(255*np.stack((shadow, sun), axis=2)).astype(np.uint8)


class FloorAtlas:
    def __init__(self):
        self.pixels = np.zeros((HEIGHT, WIDTH, 4), dtype=np.uint8)
        self.skyline = np.zeros((2, WIDTH), dtype=np.int32)

    def allocate(self, w, h):
        # Lowest free run, preserving a gutter around each bilinear footprint.
        tops = np.lib.stride_tricks.sliding_window_view(self.skyline, w, axis=1).max(axis=-1)
        layer, u = np.unravel_index(tops.argmin(), tops.shape)
        v = tops[layer, u]
        if v+h > HEIGHT:
            raise ValueError("Floor atlas exceeded its two layers")
        self.skyline[layer, u:u+w] = v+h
        return u, v, layer

    def bake(self, room):
        pts = np.asarray(room.pos, np.float32)
        indices = np.concatenate([np.asarray(ix, np.int32) for ix in room.buckets.values()]).reshape(-1,3)
        upward = np.asarray(room.nrm, np.float32)[:, 1] > .999
        payload = np.zeros((len(pts), 4), dtype=np.int16)
        # The circular observatory deck overhangs its rectangular lobby.
        a,b = (6.6,6.6) if room.kind=="lookout" else (room.a,room.b)
        levels = [(-a,a,-b,b,0.,0.)]
        levels.extend(g for g in room.grades if g[4] == g[5])
        for x0,x1,z0,z1,y,_ in levels:
            h, w = (ceil(s*DENSITY)+2*BORDER for s in (z1-z0,x1-x0))
            u, v, layer = self.allocate(w,h)
            left, back = x0-BORDER/DENSITY, z0-BORDER/DENSITY
            self.pixels[v:v+h,u:u+w,2*layer:2*layer+2] = _texture(room, pts, indices, (h,w), left, back, y)
            # Apply the same smooth lighting across planks, rugs and inlays.
            mask = upward & (abs(pts[:,1]-y) < (.08 if y==0 else .024))
            mask &= (pts[:,0] > x0-.09) & (pts[:,0] < x1+.09) & (pts[:,2] > z0-.09) & (pts[:,2] < z1+.09)
            uv = (pts[mask][:,(0,2)] - (left,back))*DENSITY + (u+.5,v+.5)
            payload[mask,:2] = np.rint(uv * (32767./WIDTH, 32767./HEIGHT)).astype(np.int16)
            payload[mask,2] = 32767 if layer==0 else -32767
        # A partial receiver would interpolate an unrelated region of the
        # atlas into the unlit corner of a beam, tread or circular rim.
        for _ in range(2):
            selector = payload[indices,2]
            partial = np.ptp(selector.astype(np.int32),axis=1) != 0
            payload[indices[partial]] = 0
        if np.any(np.ptp(payload[indices,2].astype(np.int32),axis=1)):
            raise ValueError(f"{room.kind} has a discontinuous shadow receiver")
        room.packed_tangents = payload

    def save(self, root):
        write_zatex(root/"assets/textures"/NAME, self.pixels, flags=ZA_TEX_CLAMP | ZA_TEX_NO_MIPS)
