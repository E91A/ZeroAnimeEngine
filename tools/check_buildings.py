"""Check that each recorded door has a connected, full-width walk from the bridge.

Uses NumPy plus scipy.ndimage for the offline flood fill. In-engine tests cover
actual input, camera response and both animated crossing directions as well.
"""
import argparse
from collections import Counter
from pathlib import Path
import struct
import sys

import numpy as np
from scipy import ndimage

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "builder"))
import za_export as za
from asterfall_catalog import read_scene, write_catalog


def intersects_room(tris, lo, hi):
    """Triangle vs box separating axes. Caller has tested the XYZ extents."""
    if not len(tris):
        return False
    tri = tris - (lo+hi)*.5
    radii = (hi-lo)*.5
    edges = np.roll(tri, -1, axis=1)-tri
    n = np.cross(edges[:,0], edges[:,1])[:,None,:]
    sides = np.cross(edges[:,:,None,:], np.eye(3)).reshape(len(tri),9,3)
    dirs = np.concatenate((n,sides),axis=1)
    proj = tri @ dirs.transpose(0,2,1)
    r = np.sum(abs(dirs)*radii, axis=2)
    return bool(((proj.min(axis=1)<=r) & (proj.max(axis=1)>=-r)).all(axis=1).any())


def check_shells(path, rooms, instances):
    """Reject exterior trim, foliage and whole slabs that cross occupied rooms."""
    with open(path,"rb") as f:
        h = struct.unpack(za._FMT_SCENE_HDR, f.read(struct.calcsize(za._FMT_SCENE_HDR)))
        refs = [struct.unpack(za._FMT_REF, f.read(struct.calcsize(za._FMT_REF)))[0].split(b"\0")[0].decode()
                for _ in range(h[2])]
    bounds = []
    for room in rooms:
        a, b = np.array(room["bounds"][:3]), np.array(room["bounds"][3:])
        # Exclude the reveal and skirting, not the usable indoor space.
        if room["template"] == "needle":
            bounds.append((room, a+[.38,.16,.38], np.array([b[0]-.38,a[1]+5.68,b[2]-.38])))
            a[1] = b[1]-3.68
        bounds.append((room, a+[.38,.16,.38], b-[.38,.16,.38]))
    failures = []
    for i,inst in enumerate(instances):
        flags = inst[-1]
        if flags & (za.ZA_INST_INTERIOR | za.ZA_INST_DOORS):
            continue
        name = refs[inst[16]]
        with open(path.parents[2]/name,"rb") as f:
            header = struct.unpack(za._FMT_MESH_HDR,f.read(struct.calcsize(za._FMT_MESH_HDR)))
            pts = np.fromfile(f, za._MESH_VERTEX, header[2])["position"]
            ix = np.fromfile(f, "<u4", header[3]).reshape(-1,3)
            transform = np.array(inst[:16]).reshape(4,4)
            tri = (pts @ transform[:3,:3] + transform[3,:3])[ix]
        lower,upper = tri.min(axis=1),tri.max(axis=1)
        a,b = lower.min(axis=0),upper.max(axis=0)
        for room,lo,hi in bounds:
            if (hi<a).any() or (lo>b).any():
                continue
            ids = np.ones(len(tri),bool)
            for k in (0,2,1):
                ids &= (lower[:,k]<hi[k]) & (upper[:,k]>lo[k])
            if intersects_room(tri[ids], lo, hi):
                failures.append(f"{name} ({i}) crosses #{room['id']+1} {room['name']}")
    if failures:
        raise ValueError("\n".join(failures[:32]))
    print(f"PASS: exterior triangle clearance for {len(bounds)} occupied volumes")


def floor_paths(x, z, walls, floor, radius, start, tx, tz):
    """Fraction of walkable space and maximum distance from a landing point."""
    blocked = np.zeros((len(z),len(x)),bool)
    for a,_,b,c,_,d in walls[(walls[:,1]<floor+1.65) & (walls[:,4]>floor+.15)]:
        ix,jx = np.searchsorted(x, (a-radius,c+radius))
        iz,jz = np.searchsorted(z, (b-radius,d+radius))
        dx = np.maximum(0, np.maximum(a-x[ix:jx],x[ix:jx]-c))
        dz = np.maximum(0, np.maximum(b-z[iz:jz],z[iz:jz]-d))
        blocked[iz:jz,ix:jx] |= dx*dx + dz[:,None]**2 < radius*radius
    labels, _ = ndimage.label(~blocked)
    connected = labels[start]
    region = labels == connected
    share = region.sum()/blocked.size if connected else 0
    dx = x[None,:]-tx
    dz = z[:,None]-tz
    reach = np.max(np.where(region, dx*dx + dz*dz, 0))**.5
    return share, reach


def check_landings(rooms, blocks, instances, step, radius):
    """Flood each lift floor from the car. Detect blocked exits and rooms
    that are technically accessible but cut off at their first aisle."""
    checked = 0
    worst = (1, "")
    bad = []
    for room in rooms:
        if not room["flags"] & za.ZA_ROOM_LIFT:
            continue
        i = room["first"]
        cab = i+room["count"]-1
        x0,y0,z0,x1,y1,z1 = room["bounds"]
        x = np.arange(x0+radius, x1-radius, step, dtype=np.float32)
        z = np.arange(z0+radius, z1-radius, step, dtype=np.float32)
        tx,tz = instances[cab][12], instances[cab][14]
        start = (np.argmin(abs(z-tz)), np.argmin(abs(x-tx)))
        walls = blocks[(blocks[:,0]<x1) & (blocks[:,3]>x0) & (blocks[:,2]<z1) &
                       (blocks[:,5]>z0) & (blocks[:,1]<y1) & (blocks[:,4]>y0)]
        for level,inst in enumerate(instances[i:cab]):
            checked += 1
            floor = inst[13]
            share, reach = floor_paths(x,z,walls,floor,radius,start,tx,tz)
            tag = f"#{room['id']+1:03} {room['name']} level {level+1}"
            worst = min(worst, (share,tag))
            if share < .15 or reach < 3.1:
                bad.append(f"{tag}: {share:.1%} floor area, {reach:.2f} m maximum reach")
    if bad:
        raise ValueError(f"{len(bad)} blocked landings\n"+"\n".join(bad[:15]))
    print(f"PASS: {checked} lift landings, smallest connected area {worst[0]:.1%} at {worst[1]}")


def check_stairs(rooms, blocks, grades, accessible, cell, step, radius):
    """Connect street paths to every stair foot, then walk all raised floors."""
    interior = [g for g in grades if g[8] & 1]
    landings = [g for g in interior if max(g[4:8])-min(g[4:8]) < .02]
    slopes = [g for g in interior if g not in landings]
    if len(landings) != len(slopes) or not landings:
        raise ValueError(f"{len(slopes)} staircases for {len(landings)} landings")
    bad = []
    worst = (1, "")
    for g in slopes:
        x0,z0,x1,z1,a,b,c,d = g[:8]
        dx,dz = np.sign(b-a), np.sign(c-a)
        x,z = (x0+x1)*.5, (z0+z1)*.5
        foot_x,foot_z = x-dx*((x1-x0)*.5+.18), z-dz*((z1-z0)*.5+.18)
        top_x,top_z = x+dx*((x1-x0)*.5+.28), z+dz*((z1-z0)*.5+.28)
        level = max(a,b,c,d)
        room, = [r for r in rooms if r["bounds"][0] < x < r["bounds"][3]
                and r["bounds"][2] < z < r["bounds"][5]]
        tag = f"#{room['id']+1:03} {room['name']}"
        if not accessible[cell(foot_x,foot_z)]:
            bad.append(f"{tag}: no approach to ({foot_x:.2f},{foot_z:.2f})")
        flat, = [k for k in landings if k[0]<top_x<k[2] and k[1]<top_z<k[3] and abs(k[4]-level)<.02]
        x0,z0,x1,z1 = flat[:4]
        xs = np.arange(x0+.04,x1,step,dtype=np.float32)
        zs = np.arange(z0+.04,z1,step,dtype=np.float32)
        walls = blocks[(blocks[:,0]<x1+radius) & (blocks[:,3]>x0-radius) &
                       (blocks[:,2]<z1+radius) & (blocks[:,5]>z0-radius)]
        start = (np.argmin(abs(zs-top_z)),np.argmin(abs(xs-top_x)))
        share, reach = floor_paths(xs,zs,walls,level,radius,start,top_x,top_z)
        worst = min(worst, (share,tag))
        if share < .10 or reach < 2:
            bad.append(f"{tag}: {share:.1%} floor area, {reach:.2f} m maximum reach")
    if bad:
        raise ValueError(f"{len(bad)} inaccessible stairs\n"+"\n".join(bad[:15]))
    print(f"PASS: {len(slopes)} staircases and landings, smallest connected area {worst[0]:.1%} at {worst[1]}")


def accessibility(path, step=.15, radius=.31, verbose=False, catalog=None):
    rooms, solids, grades, cameras, instances = read_scene(path)
    check_shells(path.resolve(), rooms, instances)
    blocks = np.array([b[:6] for b in solids if not b[6] & 4], np.float32)
    check_landings(rooms, blocks, instances, step, radius)
    xs = np.arange(-175, 175, step, dtype=np.float32)
    zs = np.arange(-185, 202, step, dtype=np.float32)
    h = np.zeros((len(zs), len(xs)), dtype=np.float32)
    blocked = np.zeros_like(h, dtype=bool)

    def cut(x0, z0, x1, z1):
        a, b = np.searchsorted(xs, [x0, x1])
        c, d = np.searchsorted(zs, [z0, z1])
        return (slice(c, d), slice(a, b)), xs[a:b], zs[c:d, None]
    for g in grades:
        if g[8] & 1:
            continue
        x0, z0, x1, z1, a, b, c, d = g[:8]
        idx, x, z = cut(x0, z0, x1, z1)
        u, v = (x-x0)/(x1-x0), (z-z0)/(z1-z0)
        h[idx] = np.maximum(h[idx], (a+(b-a)*u)*(1-v)+(c+(d-c)*u)*v)
    for col in solids:
        x0, y0, z0, x1, y1, z1, flags, _ = col
        if flags & 4:
            continue
        idx, x, z = cut(x0-radius, z0-radius, x1+radius, z1+radius)
        dx = np.maximum(np.maximum(0, x0-x), x-x1)
        dz = np.maximum(np.maximum(0, z0-z), z-z1)
        blocked[idx] |= (dx*dx+dz*dz < radius*radius) & (h[idx]+.15 < y1) & (h[idx]+1.65 > y0)
    # Never allow the path finder to shortcut a wall by leaving the streets.
    blocked |= (abs(xs) > 172.95) | (zs[:, None] > 199.71) | (zs[:, None] < -183.05)
    blocked |= (abs(xs) < 61) & (zs[:, None] < -110)
    blocked[:, 1:] |= abs(h[:, 1:]-h[:, :-1]) > .25
    blocked[1:, :] |= abs(h[1:, :]-h[:-1, :]) > .25
    regions, _ = ndimage.label(~blocked)

    def cell(x, z):
        return int(np.argmin(abs(zs-z))), int(np.argmin(abs(xs-x)))
    connected = regions[cell(0, 20.5)]
    if not connected:
        raise ValueError("Player spawn is blocked")
    accessible = regions == connected
    check_stairs(rooms, blocks, grades, accessible, cell, step, radius)
    failures = []
    grouped = Counter()
    seen = set()
    for room in rooms:
        x, y, z = room["door"]
        nx, nz = room["normal"]
        tag = f"#{room['id']+1:03} {room['name']} {x:.2f} {z:.2f}"
        grouped[room["template"]] += 1
        if (x, y, z) in seen:
            failures.append((tag, "duplicate portal"))
        seen.add((x, y, z))
        for other in rooms[:room["id"]]:
            a, b = room["bounds"], other["bounds"]
            if all(min(a[k+3], b[k+3])-max(a[k], b[k]) > .01 for k in range(3)):
                failures.append((tag, "overlaps "+other["name"]))
        if min(room["width"], room["height"]-1) < 1:
            failures.append((tag, "insufficient clearance"))
        x0, y0, z0, x1, y1, z1 = room["bounds"]
        idx, gx, gz = cut(x0+radius, z0+radius, x1-radius, z1-radius)
        if "person" in room:
            u,v = room["person"]
            if not np.any(accessible[idx] & ((gx-u)**2 + (gz-v)**2 < 2.45**2)):
                failures.append((tag, "no walking path within talking distance of "+room["host"]))
        cells = np.count_nonzero(accessible[idx])
        area = cells*step*step
        if area < (x1-x0)*(z1-z0)*.087:
            failures.append((tag, f"accessible floor area {area:.1f} m2"))
        for t in (0, .35, -.35, -.75, .77, -1.18, 1.28, 1.86):
            p = cell(x+t*nx, z+t*nz)
            if not accessible[p] or abs(h[p]-y) > .13:
                failures.append((tag, f"unreachable at {t:+.2f} m, floor {h[p]:.2f}, expected {y:.2f}"))
                break
        if verbose:
            print(f"{tag:44} {area:7.1f} m2 available")
    print(f"{len(rooms)} doors, {len(grouped)} modules, {len(solids)} colliders, {len(cameras)} cameras")
    print(f"Bridge-connected ground area {np.count_nonzero(accessible)*step*step:.1f} m2 "
          f"(grid {step:.2f} m, clearance {radius:.2f} m)")
    for bad in failures[:28]:
        print(*bad)
    if failures:
        raise ValueError(f"{len(failures)} accessibility issues")
    print(f"PASS: {len(rooms)}/{len(rooms)} buildings accessible on foot from Starwater Bridge")
    print(f"PASS: {sum('host' in r for r in rooms)} reachable indoor residents")
    if catalog:
        write_catalog(catalog,rooms,cameras)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--scene", type=Path, default=ROOT / "assets/scenes/asterfall.zascene")
    parser.add_argument("--step", type=float, default=.15)
    parser.add_argument("--verbose", action="store_true")
    parser.add_argument("--catalog", type=Path, help="Save a CSV after all checks pass")
    args = parser.parse_args()
    accessibility(args.scene, args.step, verbose=args.verbose, catalog=args.catalog)
