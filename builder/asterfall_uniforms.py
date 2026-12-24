"""Lightweight uniform pieces, fitted to the four existing character skeletons.

All actors of one body type share one rig and all its animations. Optional
submeshes use the same role bits as the staff that wear them. The original
Nagisa rigs are inputs only and are never modified.
"""
from math import cos, sin, tau
import struct
import numpy as np

from asterfall_mesh import Mesh, rectangle, WALL
import za_export as za

APRON, TOQUE, COURT, CROWN, RIBBON, CAP, FLORAL = (1 << i for i in range(8,15))
KIT = {
    "bakery": APRON|TOQUE, "tea": APRON, "library": RIBBON, "cloth": RIBBON|FLORAL,
    "lodge": APRON, "florist": APRON|FLORAL, "cafe": APRON, "metro": CAP|RIBBON,
    "pharmacy": RIBBON, "music": RIBBON, "ribbon": APRON, "night": RIBBON, "motel": CAP|RIBBON,
    "gate": CAP|RIBBON, "station": CAP|RIBBON, "needle": RIBBON,
    "palace": COURT|CROWN, "library_royal": COURT, "banquet": COURT|FLORAL,
    "armory": COURT, "archive": COURT, "chapel": COURT|FLORAL, "embassy": COURT,
}
MILK, HONEY, NAVY, GEM = "#fff2cf", "#ffc352", "#272956", "#22e7ec"
ROSE, CHERRY, MINT, INK = "#fca09d", "#aa253f", "#137579", "#241a35"


def toque(m, h):
    y = h-.057
    m.cyl(0,y,0,.129,.135,.091,MILK,seg=16,cap=False)
    m.cyl(0,y+.016,0,.132,.134,.021,CHERRY,seg=16,cap=False)
    m.jewel(0,y+.027,.135,.017,.041,HONEY)
    m.ball(0,y+.112,0,.158,.099,.156,MILK,rings=4,seg=12)
    for k in range(8):
        a = tau*k/8
        m.ball(.106*sin(a),y+.116,.106*cos(a),.068,.086,.068,MILK,rings=4,seg=6)


def cap(m, h):
    y = h-.064
    m.cyl(0,y,0,.135,.143,.06,NAVY,seg=16,cap=False)
    m.cyl(0,y+.026,0,.143,.173,.038,MINT,seg=16,cap=False)
    m.cyl(0,y+.063,0,.174,.149,.029,NAVY,seg=16)
    m.cyl(0,y+.019,0,.141,.141,.013,HONEY,seg=16,cap=False)
    m.ball(0,y+.012,.112,.129,.015,.089,INK,seg=14,rings=3)
    m.disc(0,y+.051,.167,.029,HONEY,seg=10)
    m.jewel(0,y+.052,.17,.014,.042,MILK)


def crown(m, h):
    y = h-.069
    m.cyl(0,y,0,.124,.139,.076,HONEY,seg=20,cap=False)
    m.cyl(0,y+.015,0,.128,.136,.035,CHERRY,seg=20,cap=False)
    for k in range(10):
        a = tau*k/10
        def at(r, dy):
            return r*sin(a), y+dy, r*cos(a)
        top = .209 if not k else .161 if k%2==0 else .109
        m.jewel(*at(.141,.073),.047,2*(top-.073),HONEY,seg=6)
        m.jewel(*at(.18,.078),.019,.063,GEM if k%2==0 else CHERRY)
        m.ball(*at(.142,top),.013,.018,.013,MILK,seg=5,rings=3)


def flowers(m, h):
    for i,c in enumerate((CHERRY,ROSE,MILK)):
        x,y,z = .086+.021*i,h-.078+.04*i,.091-.027*i
        for k in range(5):
            a = tau*k/5
            m.jewel(x+.029*cos(a),y+.028*sin(a),z,.018,.043,c)
        m.jewel(x,y,z+.016,.015,.032,HONEY)


def chest(rig):
    # Offset from the chest center to the outer surface of the shirt.
    return {"renji": .125, "haru": .146, "nao": .141, "hana": .14}[rig]


def ribbon(m, h, z, color=CHERRY):
    y = h*.78
    for s in (-1,1):
        m.tri((s*.062,y+.026,z),(0,y,z+.012),(s*.058,y-.034,z),
              ((0,0),(.5,.4),(1,1)),(color,)*3,normal=(0,0,1))
        m.rod((.018*s,y,z),(.047*s,y-.083,z+.017),.012,color,WALL)
    m.jewel(0,y,z+.018,.025,.05,HONEY)
    m.jewel(0,y,z+.034,.014,.032,GEM)


def smock(m, h, z, court=False):
    """Fold a panel around the torso, with bindings following the same profile."""
    base, trim, seam = (CHERRY,HONEY,NAVY) if court else (MILK,MINT,HONEY)
    z_low = z+.018
    # (height in bind pose, half width, depth at center)
    rows = ((h*.411,.153,z_low+.027),(h*.429,.15,z_low+.026),
            (h*.554,.138,z_low),(h*.583,.134,z_low),
            (h*.686,.116,z+.009),(h*.743,.099,z))
    for j, (la, lb) in enumerate(zip(rows,rows[1:])):
        def point(row, k):
            return k*row[1],row[0],row[2]-.047*k*k
        edges = (-1,-.82,-.76,-.38,.38,.76,.82,1)
        for i, (a,b) in enumerate(zip(edges,edges[1:])):
            fabric = trim if j in (0,2) or i in (0,6) else seam if i in (1,5) else base
            m.quad(point(la,a),point(la,b),point(lb,b),point(lb,a),
                   rectangle(0,0,1,1),fabric)
    y = rows[-1][0]
    for s in (-1,1):
        m.rod((.089*s,y-.012,z-.029),(.103*s,h*.799,.01),.019,trim,WALL)
        m.rod((.103*s,h*.799,.01),(.091*s,h*.671,-.108),.016,trim,WALL)
        m.jewel(.079*s,y-.016,z-.011,.012,.027,HONEY)
    if court:
        # Gold cords fall away from the gorget to a central enamel brooch.
        for s in (-1,1):
            m.ball(.158*s,h*.765,.019,.082,.046,.138,HONEY,seg=8,rings=4)
            m.ball(.158*s,h*.777,.017,.077,.037,.13,NAVY,seg=8,rings=4)
            m.rod((.111*s,h*.781,.104),(.078*s,h*.731,z+.018),.012,HONEY)
            m.rod((.078*s,h*.731,z+.018),(0,h*.687,z+.037),.01,HONEY)
        m.jewel(0,h*.686,z+.042,.041,.119,HONEY,seg=6)
        m.jewel(0,h*.686,z+.069,.024,.081,GEM,seg=6)
        for i in range(3):
            m.jewel(0,h*(.615-.063*i),z_low+.024,.017,.046,HONEY)
    else:
        m.face(0,h*.476,z_low+.027,.124,.092,trim)
        m.face(0,h*.476+.081,z_low+.03,.128,.016,seam)
        m.face(.029,h*.69,z+.014,.067,.033,HONEY)
        m.face(.03,h*.69+.007,z+.017,.052,.016,trim)


HATS = {TOQUE: toque, CAP: cap, CROWN: crown, FLORAL: flowers}


def pieces(rig, height, features):
    for bit, shape in HATS.items():
        if features & bit:
            m = Mesh()
            shape(m,height)
            yield bit, m
    for bit in (APRON,COURT,RIBBON):
        if features & bit:
            m = Mesh()
            if bit == RIBBON:
                ribbon(m,height,chest(rig))
            else:
                smock(m,height,chest(rig),bit==COURT)
            yield bit, m


def skin(verts, bit, mesh, joints):
    # The character faces -Z in bind pose. Architecture faces +Z.
    rotate = (-1,1,-1)
    xyz = np.asarray(mesh.pos,np.float32)*rotate
    normals = np.asarray(mesh.nrm,np.float32)*rotate
    smooth = za.pack_snorm16_normals(normals)
    bones = np.zeros((len(xyz),4),dtype=np.uint8)
    weights = np.zeros_like(bones)
    if bit in HATS:
        bones[:,0] = joints["Head"][0]
        weights[:,0] = 255
    else:
        sequence = [joints[key] for key in ("Hips","Spine","Chest","UpperChest")]
        ids, heights = np.array(sequence).T
        left = np.clip(np.searchsorted(heights,xyz[:,1])-1,0,len(ids)-2)
        t = np.clip((xyz[:,1]-heights[left])/(heights[left+1]-heights[left]),0,1)
        bones[:,0], bones[:,1] = ids[left],ids[left+1]
        weights[:,1] = np.rint(255*t).astype(np.uint8)
        weights[:,0] = 255-weights[:,1]
    for i, pos in enumerate(xyz):
        verts.extend(struct.pack(za._FMT_RIG_VERT,*pos,*normals[i],*smooth[i][:3],0,0,0,
                                 *mesh.col[i],*bones[i],*weights[i],za.ZA_PART_ACCESSORY,56,232,0))
    return xyz.min(0),xyz.max(0)


def eyelid_coordinates(vertices, indices, sections):
    """Give the iris and the white of each eye one shared set of lid coordinates.

    These textured surfaces never consume vertex tint. Use RG for the position
    in the eye opening, B to identify the iris and A=0 to mark the new data.
    Both pieces keep their original UVs, bone weights and texture sampling.
    """
    raw = np.frombuffer(vertices,dtype="u1").reshape(-1,56)
    pos = raw[:,:12].copy().view("<f4")
    ix = np.frombuffer(indices,dtype="<u4")
    iris = raw[:,52]==za.ZA_PART_EYE
    white = np.zeros(len(raw),dtype=bool)
    for offset,count,part,_,*properties in struct.iter_unpack(za._FMT_SUBMESH,sections):
        tex = properties[-1].split(b"\0")[0]
        if part==za.ZA_PART_FACE and tex==b"T_White.zatex":
            white[ix[offset:offset+count]] = True
    if not white.any() or not iris.any():
        return
    for side in (-1,1):
        ids = (iris|white) & (pos[:,0]*side>0)
        eye = pos[ids,:2]
        low,high = eye.min(0), eye.max(0)
        if not np.all((high-low>.01)&(high-low<.1)):
            raise ValueError(f"Unexpected eye size {high-low}")
        raw[ids,40:42] = np.rint(255*(eye-low)/(high-low)).astype(np.uint8)
        raw[ids,42] = 255*iris[ids].astype(np.uint8)
        raw[ids,43] = 0
        raw[ids,52] = za.ZA_PART_EYE


def outfit(folder, rig, features):
    with open(folder/(rig+".zarig"),"rb") as f:
        def read(fmt):
            return struct.unpack(fmt,f.read(struct.calcsize(fmt)))
        header = list(read(za._FMT_RIG_HDR))
        if header[:2] != [za.ZA_MAGIC_RIG, za.ZA_ASSET_VERSION]:
            raise ValueError(f"Unknown rig {rig}")
        vc, ic, bc, sc = header[2:6]
        verts = bytearray(f.read(vc*struct.calcsize(za._FMT_RIG_VERT)))
        indices = bytearray(f.read(ic*4))
        bones = f.read(bc*struct.calcsize(za._FMT_RIG_BONE))
        sections = bytearray(f.read(sc*struct.calcsize(za._FMT_SUBMESH)))
        if f.read(1) or len(sections)!=sc*struct.calcsize(za._FMT_SUBMESH):
            raise ValueError(f"Malformed rig {rig}")
    eyelid_coordinates(verts,indices,sections)
    joints = {}
    for i,b in enumerate(struct.iter_unpack(za._FMT_RIG_BONE,bones)):
        name = b[0].split(b"\0")[0].decode().removeprefix("J_Bip_C_")
        model = np.linalg.inv(np.asarray(b[-16:]).reshape(4,4).T)
        joints[name] = (i,model[1,3])
    for bit,m in pieces(rig,header[7],features):
        lo,hi = skin(verts,bit,m,joints)
        header[9:12] = np.minimum(header[9:12],lo)
        header[12:15] = np.maximum(header[12:15],hi)
        idx = np.concatenate(list(m.buckets.values())).astype("<u4")+header[2]
        sections.extend(za._pack_submesh(dict(index_offset=header[3],index_count=len(idx),flags=bit)))
        indices.extend(idx.tobytes())
        header[2] += len(m.pos)
        header[3] += len(idx)
        header[5] += 1
    dest = folder/("af_"+rig+".zarig")
    with open(dest,"wb") as file:
        file.write(struct.pack(za._FMT_RIG_HDR,*header))
        for data in (verts,indices,bones,sections):
            file.write(data)
    return "assets/rigs/"+dest.name


def city_rigs(root, actors, staff):
    masks = [0]*len(actors)
    for person in staff:
        masks[person["rig_idx"]] |= person["role_flags"] & 0xff00
    return [outfit(root/"assets/rigs",actor,mask) for actor,mask in zip(actors,masks)]
