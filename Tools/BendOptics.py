"""Run in Blender after sculta eval --scene --out BuildLocal/Goggles.obj Tools/Goggles.sculta"""
from pathlib import Path
import bpy,bmesh,struct
from math import sin,cos
root=Path(__file__).resolve().parents[1]
parts={}
points=[]
for line in (root/'BuildLocal/Goggles.obj').read_text().splitlines():
    t=line.split()
    if not t:continue
    if t[0]=='o':
        obj=parts[t[1]]=bmesh.new()
    elif t[0]=='v':points.append(obj.verts.new(tuple(map(float,t[1:]))))
    elif t[0]=='f':obj.faces.new([points[int(i.split('/')[0])-1] for i in t[1:]])
for name,bm in parts.items():
    bm.normal_update()
    edges=[e for e in bm.edges if e.calc_face_angle(0)>1 and abs((e.verts[0].co-e.verts[1].co).z)<.001]
    bmesh.ops.bevel(bm,geom=edges,offset=.085,segments=3,affect='EDGES',clamp_overlap=True)
    for i in range(-19,20):
        bmesh.ops.bisect_plane(bm,geom=list(bm.verts)+list(bm.edges)+list(bm.faces),dist=.0001,plane_co=(i*.54,0,0),plane_no=(1,0,0))
    for v in bm.verts:
        y,z,x=v.co
        a=y/13
        v.co=(1.9+(13+x)*cos(a)-.018*z*z,(13+x)*sin(a),z-1.6)
    bmesh.ops.triangulate(bm,faces=list(bm.faces))
    bm.normal_update()
    bm.verts.index_update()
    with (root/'Content/Riders'/(name+'.cut')).open('wb') as f:
        f.write(struct.pack('<4sII',b'CUT1',len(bm.verts),len(bm.faces)))
        for v in bm.verts:f.write(struct.pack('<7f',*v.co,*v.normal,0))
        for face in bm.faces:f.write(struct.pack('<3I',*[v.index for v in reversed(list(face.verts))]))
    bm.free()
