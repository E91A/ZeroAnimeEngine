"""Bake ground lighting at 8 texels/m downtown and 2 texels/m in the outer wards.

RGB = lamp irradiance in linear space. A = remaining indirect sky visibility.
The map is independent of the camera and direct-sun ray-tracing backend.
"""
from pathlib import Path
import numpy as np

from za_export import write_zatex, ZA_TEX_CLAMP, ZA_TEX_NO_MIPS

NAME = "AF_Light.zatex"


def region(dst, x, z, sx, sz, origin, scale):
    ix, iz = (x - origin[0])*scale, (z - origin[1])*scale
    x0 = max(0, int(ix-sx*scale))
    z0 = max(0, int(iz-sz*scale))
    x1 = max(0, min(dst.shape[1], int(ix+sx*scale+1)))
    z1 = max(0, min(dst.shape[0], int(iz+sz*scale+1)))
    u = (np.arange(x0, x1, dtype=np.float32)+.5-ix)/scale
    v = (np.arange(z0, z1, dtype=np.float32)+.5-iz)/scale
    return dst[z0:z1, x0:x1], u, v[:, None]


def layer(colliders, lights, origin, scale, rows):
    accum = np.zeros((rows, 768, 4), dtype=np.float32)
    for collider in colliders:
        lo, hi = collider["min"], collider["max"]
        x, z = (lo[0]+hi[0])/2, (lo[2]+hi[2])/2
        w, d = (hi[0]-lo[0])/2, (hi[2]-lo[2])/2
        reach = min(3.43, .49 + (hi[1]-lo[1])*.24)
        if min(w, d) < .33:
            reach = min(.91, reach)
        tile, dx, dz = region(accum, x, z, w+reach, d+reach, origin, scale)
        dist = np.hypot(np.maximum(abs(dx)-w, 0), np.maximum(abs(dz)-d, 0))
        occlusion = .41*np.clip(1-dist/reach, 0, 1)**3 + .28*np.exp(-dist*6.28)
        tile[:, :, 3] = np.maximum(occlusion, tile[:, :, 3])

    for x, z, r, color in lights:
        tile, dx, dz = region(accum, x, z, r, r, origin, scale)
        a = np.clip(1 - (dx*dx + dz*dz)/(r*r), 0, 1)**3
        tile[:, :, :3] += a[:, :, None] * np.asarray(color, dtype=np.float32)

    accum[:, :, 3] = 1 - accum[:, :, 3]
    return np.round(np.clip(accum, 0, 1)*255).astype(np.uint8)


def bake(root, colliders, lights):
    # Share a single SRV and sample level zero explicitly. Mips would mix
    # different streets across the seam between the two rectangles.
    core = layer(colliders, lights, (-48, -64), 8, 1280)
    wards = layer(colliders, lights, (-192, -184), 2, 768)
    write_zatex(Path(root) / "assets/textures" / NAME, np.vstack((core, wards)),
                flags=ZA_TEX_CLAMP | ZA_TEX_NO_MIPS)
