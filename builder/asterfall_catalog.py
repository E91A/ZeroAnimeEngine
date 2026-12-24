"""Read the deployed scene and derive the numbered in-game building directory."""
import csv
from pathlib import Path
import struct
import za_export as za


def read_scene(path):
    with open(path, "rb") as f:
        def read(fmt):
            return struct.unpack(fmt, f.read(struct.calcsize(fmt)))
        h = read(za._FMT_SCENE_HDR)
        if h[0] != za.ZA_MAGIC_SCENE or not h[11] & za.ZA_SCENE_ROOMS:
            raise ValueError("Expected Asterfall with rooms")
        refs = [read(za._FMT_REF)[0].split(b"\0")[0].decode() for _ in range(sum(h[2:6]))]
        instances = [read(za._FMT_INST) for _ in range(h[6])]
        people = [read(za._FMT_CHAR) for _ in range(h[7])]
        hosts = [ch for ch in people if ch[11] & za.ZA_CHAR_HOST]
        solids = [read(za._FMT_COLLIDER) for _ in range(h[8])]
        grades = [read(za._FMT_RAMP) for _ in range(h[9])]
        cameras = [read(za._FMT_CAM) for _ in range(h[10])]
        rooms = []
        for i in range(h[-4]):
            r = read(za._FMT_ROOM)
            m = refs[instances[r[14]][16]]
            rooms.append(dict(id=i, name=r[0].split(b"\0")[0].decode(), bounds=r[1:7],
                              door=r[7:10], width=r[10]*2, height=r[11], normal=r[12:14],
                              template=Path(m).stem[8:], first=r[14], count=r[15], flags=r[16], district=r[17]))
        if f.read(1):
            raise ValueError("Unexpected scene data")
    root = Path(path).resolve().parents[2]
    labels = {}
    for room in rooms:
        i = room["first"]
        levels = []
        if room["flags"] & za.ZA_ROOM_LIFT:
            for inst in instances[i+1:i+room["count"]-1]:
                ref = refs[inst[16]]
                if ref not in labels:
                    with open(root/ref,"rb") as f:
                        header = struct.unpack(za._FMT_MESH_HDR,f.read(struct.calcsize(za._FMT_MESH_HDR)))
                    labels[ref] = header[-1].split(b"\0")[0].decode()
                if not labels[ref]:
                    raise ValueError(f"No destination label in {ref}")
                levels.append(labels[ref])
        elif room["flags"] & za.ZA_ROOM_MEZZANINE:
            levels.append("Guest suite" if room["template"]=="lodge" else "Sleeping loft")
        room["levels"] = levels
        x0,y0,z0,x1,y1,z1 = room["bounds"]
        for ch in hosts:
            x,y,z = ch[7:10]
            if x0 < x < x1 and z0 < z < z1 and abs(y0-y)<.12:
                if "host" in room:
                    raise ValueError(f"Two hosts at {room['name']}")
                room.update(host=ch[0].split(b"\0")[0].decode(), person=(x,z))
    if sum("host" in room for room in rooms) != len(hosts):
        raise ValueError("A shopkeeper is outside a building")
    return rooms, solids, grades, cameras, instances


def write_catalog(dest, rooms, cameras):
    """Produce the same one-based addresses as the in-game city guide."""
    from asterfall_rooms import DISTRICTS
    approaches = {}
    for c in cameras:
        key = c[0].split(b"\0")[0].decode()
        if not key.startswith("arrival_"):
            continue
        r = min(rooms, key=lambda a: (a["door"][0]-c[4])**2 + (a["door"][2]-c[6])**2)
        if abs(r["door"][0]-c[4])+abs(r["door"][2]-c[6]) < .02:
            approaches[r["id"]] = key[8:]
    dest.parent.mkdir(parents=True,exist_ok=True)
    with dest.open("w",encoding="utf-8-sig",newline="") as stream:
        writer = csv.writer(stream)
        writer.writerow(("Number","District","Building","Host","Entrance x","Ground y","Entrance z",
                         "Door faces","Access","Levels","Upper destinations","Named approach","Start option"))
        for r in rooms:
            nx,nz = r["normal"]
            side = ("East" if nx>0 else "West") if abs(nx)>.5 else ("South" if nz>0 else "North")
            number = r["id"]+1
            stairs = bool(r["flags"] & za.ZA_ROOM_MEZZANINE)
            access = "Lift" if r["flags"] & za.ZA_ROOM_LIFT else "Stairs" if stairs else "Street"
            writer.writerow((number,DISTRICTS[r["district"]],r["name"],r.get("host",""),
                             *(round(v,3) for v in r["door"]),side,access,
                             1+len(r["levels"]), " / ".join(r["levels"]),approaches.get(r["id"],""),
                             f"--arrival {number:03}"))
    print(f"Directory with {len(rooms)} addresses in {dest}")


def export_catalog(scene, dest):
    rooms, _, _, cameras, _ = read_scene(scene)
    write_catalog(dest, rooms, cameras)
    return len(rooms)
