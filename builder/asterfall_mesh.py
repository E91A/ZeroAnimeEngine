"""Meters, Y up. Facades face +Z in local space, with the origin at ground level."""
from contextlib import contextmanager
from math import cos, sin, pi, tau

from anime_city_builder import MeshBuf
import asterfall_materials as paint
# Re-export the material identifiers used throughout the district builders.
from za_export import (
    ZA_MAT_WALL as WALL, ZA_MAT_ROAD as ROAD, ZA_MAT_ROOF as ROOF,
    ZA_MAT_METAL as METAL, ZA_MAT_FACADE as FACADE, ZA_MAT_FOLIAGE as LEAF,
    ZA_MAT_WATER as WATER, ZA_MAT_EMISSIVE as LAMP, ZA_MAT_ARC as ARC,
    ZA_MAT_NEON as NEON, ZA_MAT_CURTAIN as CURTAIN, ZA_MAT_GLASS as GLASS, ZA_MAT_TERRAIN as LAND,
    ZA_INST_CAST_SHADOW, ZA_INST_NO_OUTLINE, ZA_INST_SCENERY,
)

SOLID = ZA_INST_NO_OUTLINE | ZA_INST_CAST_SHADOW
DECOR = ZA_INST_NO_OUTLINE | ZA_INST_SCENERY
WHITE = "T_White.zatex"
GOLD, BRONZE, INK = "#ecad47", "#a36336", "#222c44"
BONE, STONE, SLATE, WOOD = "#fff1d2", "#dbd1c5", "#6f6471", "#784637"
NAVY, SEA, CLAY = "#244575", "#31818a", "#c74c35"
FRONT, UP = (0, 0, 1), (0, 1, 0)


def tint(color, scalar):
    return tuple(min(255, round(v*scalar)) for v in bytes.fromhex(color[1:])) + (255,)


def rectangle(u, v, s, t):
    return ((u, t), (s, t), (s, v), (u, v))


def around(n, start=0, end=tau):
    for i in range(n):
        yield start + (end-start)*i/n, start + (end-start)*(i+1)/n


@contextmanager
def local(*meshes, x=0, y=0, z=0, yaw=0):
    """Temporarily nest one or more geometry batches under a local frame."""
    prev = [m.frame for m in meshes]
    c, s = cos(yaw), sin(yaw)
    for m in meshes:
        a, b = m.frame[3:]
        m.frame = (*m.point((x, y, z)), a*c-b*s, a*s+b*c)
    try:
        yield
    finally:
        for m, f in zip(meshes, prev):
            m.frame = f


class Mesh(MeshBuf):
    frame = (0, 0, 0, 1, 0)

    def __init__(self):
        super().__init__()
        self.lights = []

    def pool(self, x, z, radius, color):
        self.lights.append((self.point((x, 0, z)), radius, color))

    def point(self, p):
        x, y, z, c, s = self.frame
        return (x + c*p[0]+s*p[2], y+p[1], z - s*p[0]+c*p[2])

    def direction(self, n):
        if n is None:
            return None
        c, s = self.frame[3:]
        return (c*n[0]+s*n[2], n[1], -s*n[0]+c*n[2])

    def quad(self, a, b, c, d, uvs, col, mat=WALL, tex=WHITE, outline_w=0, normal=None,
             sub_flags=0, doublesided=False):
        super().quad(self.point(a), self.point(b), self.point(c), self.point(d), uvs,
                     col, mat, tex, outline_w, self.direction(normal), sub_flags, doublesided)

    def tri(self, a, b, c, uvs, cols, mat=WALL, tex=WHITE, outline_w=0, normal=None, sub_flags=0):
        super().tri(self.point(a), self.point(b), self.point(c), uvs, cols,
                    mat, tex, outline_w, self.direction(normal), sub_flags)

    def block(self, x, y, z, w, h, depth, col, mat=WALL, tex=WHITE, scale=.33):
        self.box(x, y, z, w, h, depth, col, mat, tex, 0, scale)

    def face(self, x, y, z, w, h, col, mat=WALL, tex=WHITE, scale=.33, both=False):
        self.quad((x-w/2, y, z), (x+w/2, y, z), (x+w/2, y+h, z), (x-w/2, y+h, z),
                  rectangle(0, 0, w*scale, h*scale), col, mat, tex, 0, FRONT, doublesided=both)

    def panel(self, name, x, y, z, w, h, col="#ffffff", mat=FACADE, both=False):
        tex, rect = paint.panel(name)
        if name.startswith('tower') or name in ('glass', 'office', 'steel', 'loft', 'tiles'):
            mat = CURTAIN
        self.quad((x-w/2, y, z), (x+w/2, y, z), (x+w/2, y+h, z), (x-w/2, y+h, z),
                  rectangle(*rect), col, mat, tex, 0, FRONT, doublesided=both)

    def marquee(self, name, x, y, z, w, h):
        # The lower band of the blade sign holds its horizontal wordmark.
        tex, (u, v, s, t) = paint.panel(name)
        rect = (u, v + (t-v)*.705, s, v + (t-v)*.89)
        self.quad((x-w/2, y, z), (x+w/2, y, z), (x+w/2, y+h, z), (x-w/2, y+h, z),
                  rectangle(*rect), "#ffffff", NEON, tex)

    def path(self, x0, x1, z0, z1, y0, col, mat=ROAD, tex=WHITE, scale=.33, y1=None):
        """A continuous paving grade. UVs align across district boundaries."""
        if y1 is None:
            y1 = y0
        self.quad((x0, y1, z1), (x1, y1, z1), (x1, y0, z0), (x0, y0, z0),
                  rectangle(x0*scale, z0*scale, x1*scale, z1*scale), col, mat, tex)

    def rod(self, a, b, r, col, mat=METAL, seg=5):
        self.tube_seg(a, b, r, seg, col, mat, 0)

    def cyl(self, x, y, z, r, top, h, col, mat=WALL, seg=10, tex=WHITE, cap=True, offset=0):
        for a, b in around(seg, offset, offset+tau):
            def p(t, radius, dy):
                return (x+sin(t)*radius, y+dy, z+cos(t)*radius)
            width = r*tau/3.3
            uv = rectangle(a/tau*width, 0, b/tau*width, h/3.3)
            if cap and y > .001:
                self.tri((x, y, z), p(b, r, 0), p(a, r, 0),
                         ((.5, .5), (sin(b)*.5+.5, cos(b)*.5+.5), (sin(a)*.5+.5, cos(a)*.5+.5)),
                         (col,)*3, mat, tex, 0, (0, -1, 0))
            if top > .0001:
                self.quad(p(a, r, 0), p(b, r, 0), p(b, top, h), p(a, top, h),
                          uv, col, mat, tex)
                if cap:
                    self.tri((x, y+h, z), p(a, top, h), p(b, top, h),
                             ((.5, .5), (sin(a)*.5+.5, cos(a)*.5+.5), (sin(b)*.5+.5, cos(b)*.5+.5)),
                             (col,)*3, mat, tex, 0, UP)
            else:
                self.tri(p(a, r, 0), p(b, r, 0), (x, y+h, z), uv[:3], (col,)*3, mat, tex)

    def disc(self, x, y, z, r, col, mat=WALL, seg=24, motif=None, flat=False):
        tex, (u, v, s, t) = paint.panel(motif) if motif else (WHITE, (0, 0, 1, 1))
        def p(a):
            if flat:
                return (x+r*cos(a), y, z-r*sin(a))
            return (x+r*cos(a), y+r*sin(a), z)
        def uv(a):
            return ((u+s+(s-u)*cos(a))/2, (v+t-(t-v)*sin(a))/2)
        for a, b in around(seg):
            self.tri((x, y, z), p(a), p(b), (((u+s)/2, (v+t)/2), uv(a), uv(b)), (col,)*3, mat, tex)

    def band(self, x, y, z, r, width, col, mat=METAL, seg=24, start=0, end=tau, depth=0, flat=False):
        """Annular bevel or inlay. The optional extrusion includes the inner return."""
        def p(a, radius, dz=0):
            if flat:
                return (x+cos(a)*radius, y+dz, z-sin(a)*radius)
            return (x+cos(a)*radius, y+sin(a)*radius, z+dz)
        for a, b in around(seg, start, end):
            uv = rectangle(a/tau, 0, b/tau, 1)
            q = (p(a, r), p(b, r), p(b, r-width), p(a, r-width))
            self.quad(*q, uv, col, mat)
            if depth:
                back = (p(a, r, -depth), p(b, r, -depth), p(b, r-width, -depth), p(a, r-width, -depth))
                self.quad(*reversed(back), uv, col, mat)
                for i in (0, 2):
                    self.quad(q[i], back[i], back[i+1], q[i+1], uv, col, mat)
        if depth and end-start < tau-.0001:
            for a, sign in ((start, -1), (end, 1)):
                self.quad(p(a, r), p(a, r-width), p(a, r-width, -depth), p(a, r, -depth), uv, col,
                          mat, normal=(-sin(a)*sign, cos(a)*sign, 0))

    def jewel(self, x, y, z, r, h, col, mat=METAL, seg=5):
        """Faceted pendant about its center."""
        for a, b in around(seg):
            p, q = (x+r*sin(a), y, z+r*cos(a)), (x+r*sin(b), y, z+r*cos(b))
            uv = ((a/tau, .5), (b/tau, .5), ((a+b)/(2*tau), 1))
            self.tri(p, q, (x, y+h/2, z), uv, (col,)*3, mat)
            self.tri(q, p, (x, y-h/2, z), uv, (col,)*3, mat)

    def ball(self, x, y, z, w, h, d, col, mat=WALL, seg=8, rings=5, variance=0):
        """An ellipsoid specified by its radii, with optional irregular edges."""
        def vertex(a, b):
            r = cos(b) * (1 + variance*sin(3*a+5*b)*cos(5*a-b))
            return (x + w*r*sin(a), y + h*sin(b), z + d*r*cos(a))
        for j in range(rings):
            b0, b1 = pi*(j/rings-.5), pi*((j+1)/rings-.5)
            for a, b in around(seg):
                uv = rectangle(a/tau, j/rings, b/tau, (j+1)/rings)
                pts = vertex(a, b0), vertex(b, b0), vertex(b, b1), vertex(a, b1)
                if not j:
                    self.tri(*pts[1:], uv[1:], (col,)*3, mat)
                elif j == rings-1:
                    self.tri(*pts[:3], uv[:3], (col,)*3, mat)
                else:
                    self.quad(*pts, uv, col, mat)
