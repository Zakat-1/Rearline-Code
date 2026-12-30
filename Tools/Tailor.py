"""Blender background job. Centimetres, X forward, Y right, Z up.
Build continuous shoulder/armhole topology and export rest surfaces for the gear rig.
"""
import bpy, bmesh, struct
from math import sin, cos, pi, exp, sqrt, atan2
from pathlib import Path
from mathutils import Vector

dest = Path(__file__).resolve().parents[1] / 'Content/Riders'
def smooth(x):
    x = max(0,min(1,x))
    return x*x*(3-2*x)

def tailor(style):
    hood = style == 'Heavy'
    tank = style == 'Track'
    verts, faces, weights = [], [], []
    def point(p,w=0):
        verts.append(p)
        weights.append(w)
        return len(verts)-1
    def connect(a,b,closed=True):
        assert len(a)==len(b)
        for i in range(0 if closed else 1,len(a)):
            faces.append((a[i-1],a[i],b[i],b[i-1]))
    def ring(x,y,z,offset=0):
        return [point((offset+x*cos(i*pi/16),y*sin(i*pi/16),z)) for i in range(32)]
    w = 22 if hood else 19 if tank else 20.5
    depth = 14.5 if hood else 13.5
    last = []
    for z,a,b in [(-8,-.4,-1),(-8,0,0),(-7.6,0,0),(-5,0,0),(-4.6,-.2,0),(-4.2,.25,.5),
                  (-2,.7,1),(3,.6,.5),(8,0,0),(15,-.5,-1),(20,-.4,-.6),(26,0,0),(29,0,0)]:
        row=ring(depth+a,w+b,z)
        if last: connect(last,row)
        last=row
    # From the underarm up, leave two arcs open and bridge each into a sleeve.
    panels=[]
    for side in [0,16]:
        panel=[[last[(side+i)%32] for i in range(-5,6)]]
        for j in range(1,7):
            line=[]
            for i in range(-5,6):
                t=j/6
                q=i*pi/16
                x=depth*cos(q)*(1-.33*t*t)
                y=w*sin(q)*(1-.14*t*t if tank else 1+.08*t)
                z=29+20*t-abs(i/5)**2*t*1.6
                if side==0:
                    z-= (10 if tank else 5)*t**3*exp(-(i/2.5)**2)
                line.append(point((x if not side else -x,y if not side else -y,z)))
            connect(panel[-1],line,False)
            panel.append(line)
        panels.append(panel)
    bridges=[]
    for sign in (-1,1):
        ids=[5+sign*k for k in range(2,6)]
        start=[panels[0][-1][i] for i in ids]
        end=[panels[1][-1][10-i] for i in ids]
        bridge=[start]
        for j in range(1,4):
            t=j/4
            row=[]
            for a,b in zip(start,end):
                p=Vector(verts[a]).lerp(Vector(verts[b]),t)
                p.z+=sin(t*pi)*1.3
                row.append(point(tuple(p)))
            bridge.append(row)
        bridge.append(end)
        for a,b in zip(bridge,bridge[1:]):connect(a,b,False)
        bridges.append(bridge)
        edge=10 if sign>0 else 0
        loop=[row[edge] for row in panels[0]]+[r[-1] for r in bridge[1:-1]]+[row[10-edge] for row in reversed(panels[1])]+[last[(sign*i)%32] for i in range(10,5,-1)]
        # Front lower corner, crown, rear lower corner, axilla.
        if tank:
            for scale,dy in [(1,.35),(.95,.55),(.92,.12)]:
                row=[]
                for idx in loop:
                    x,y,z=verts[idx]
                    row.append(point((x*scale,y+sign*dy,39+(z-39)*scale)))
                connect(loop,row)
                loop=row
            continue
        profile=[(3,8.9),(7,9.3),(12,9.0)]
        if hood:
            profile += [(18,8.5),(24,8),(29,8.4),(33,7.8),(37,7.5),(41,7.8),(47,7),(51,6.6),
                        (54,6.5),(55,6.2),(55.5,4.7),(56,4.6),(59.5,4.4),(60,4.3),(60,3.8)]
        else:
            profile += [(16,9.2),(18.7,9.25),(19,9.5),(19.4,9.35),(19.6,8.8)]
        for d,r in profile:
            row=[]
            for k in range(len(loop)):
                q=(k-5)*2*pi/len(loop)
                x=r*cos(q)
                y=sign*(19+sin(.39)*d+sin(q)*r*cos(.39))
                z=41.5-cos(.39)*d+sin(q)*r*sin(.39)
                row.append(point((x,y,z),smooth((d+6)/14)))
            connect(loop,row)
            loop=row
    neck=panels[0][-1][3:8]+[r[0] for r in bridges[1][1:-1]]+panels[1][-1][3:8]+[r[0] for r in bridges[0][-2:0:-1]]
    for size,dz in [(.98,.45),(.87,1.1),(.84,1.15),(.82,0)]:
        row=[point((verts[i][0]*size,verts[i][1]*size,verts[i][2]+dz)) for i in neck]
        connect(neck,row)
        neck=row
    if hood:
        last=[]
        for z,x,y,offset in [(23,.3,1,-14),(26,3,10,-15),(33,6,16,-15),(42,8,19,-13),
                             (48,9,16,-9),(52,8,14,-7),(53,6,12,-7),(49,5,11,-7),(39,2,6,-13)]:
            row=ring(x,y,z,offset)
            if last:connect(last,row)
            last=row
    mesh=bpy.data.meshes.new(style)
    mesh.from_pydata(verts,[],faces)
    obj=bpy.data.objects.new(style,mesh)
    bpy.context.collection.objects.link(obj)
    bpy.context.view_layer.objects.active=obj
    group=obj.vertex_groups.new(name="Sleeve")
    for i,wgt in enumerate(weights):group.add([i],wgt,'REPLACE')
    mod=obj.modifiers.new("Drape","SUBSURF")
    mod.levels=2
    bpy.ops.object.modifier_apply(modifier=mod.name)
    mesh=obj.data
    bm=bmesh.new()
    bm.from_mesh(mesh)
    bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
    for f in bm.faces:
        if f.calc_center_median().x>10 and abs(f.calc_center_median().y)<3 and 10<f.calc_center_median().z<15:
            if f.normal.x<0:
                bmesh.ops.reverse_faces(bm,faces=list(bm.faces))
            break
    bm.to_mesh(mesh)
    bm.free()
    mesh.update()
    changes=[]
    for v in mesh.vertices:
        x,y,z=v.co
        a=atan2(y,x)
        wgt=v.groups[0].weight if v.groups else 0
        d=(abs(y)-19)*sin(.39)+(41.5-z)*cos(.39)
        under=smooth((z+5)/5)*smooth((26-z)/14)
        crease=0
        for height,slope,phase in [(2,.19,.4),(6,-.21,2.1),(12,.35,4),(17,-.55,3)]:
            dist=z-height-slope*y-2*sin(2*a+phase)
            crease+=(.55*exp(-((dist+1.6)/1.6)**2)-.76*exp(-(dist/.85)**2))*(.6+.4*sin(a+phase))
        cloth=under*crease+.26*sin(9*a+.08*z)*smooth((35-z)/14)+.13*sin(15*a-.15*z)
        sleeve=(.48*sin(d*1.2+x*.34)+.24*sin(d*1.87-x*.5))*(exp(-((d-31)/7)**2)+exp(-((d-51)/5)**2))
        if d>55 and hood:sleeve=.07*sin(atan2(abs(y)-19-sin(.39)*d,x)*22)
        changes.append(v.normal*(cloth*(1-wgt)+sleeve*wgt))
    for v,p in zip(mesh.vertices,changes):v.co+=p
    mesh.update()
    mesh.calc_loop_triangles()
    with (dest/(style+'.cut')).open('wb') as out:
        out.write(struct.pack('<4sII',b'CUT1',len(mesh.vertices),len(mesh.loop_triangles)))
        for v in mesh.vertices:
            out.write(struct.pack('<7f',*v.co,*v.normal,v.groups[0].weight if v.groups else 0))
        for tri in mesh.loop_triangles:out.write(struct.pack('<3I',*reversed(tri.vertices)))
    print(style,len(mesh.vertices))
if __name__ == '__main__':
    import traceback
    with (dest.parents[1]/'BuildLocal/TailorReport.txt').open('w') as report:
        try:
            for name in ['Heavy','Box','Track']:
                tailor(name)
                print(name,file=report)
        except Exception:
            traceback.print_exc(file=report)
            raise
