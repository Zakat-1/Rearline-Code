"""Blender background job. Centimetres, X forward, Y right, Z up.
Build continuous shoulder/armhole topology and export rest surfaces for the gear rig.
"""
import bpy, bmesh, struct
from math import sin, cos, pi, exp, sqrt, atan2
from pathlib import Path
from mathutils import Vector
from mathutils.bvhtree import BVHTree

dest = Path(__file__).resolve().parents[1] / 'Content/Riders'
def rubber_patch(mesh, rider):
    """Conform Sculta mouldings to the sewn back panel in rest space."""
    surface=BVHTree.FromPolygons([v.co for v in mesh.vertices],[p.vertices[:] for p in mesh.polygons])
    pieces=[{'circuit'},{'west','westmark'},{'alpine'}][rider]
    points=[]
    bm=bmesh.new()
    active=False
    for line in (dest.parents[1]/'BuildLocal/Patches.obj').read_text().splitlines():
        words=line.split()
        if not words:continue
        if words[0]=='o':active=words[1] in pieces
        elif words[0]=='v':points.append(bm.verts.new(tuple(map(float,words[1:]))) if active else None)
        elif words[0]=='f' and active:bm.faces.new([points[int(v.split('/')[0])-1] for v in words[1:]])
    bm.normal_update()
    bmesh.ops.bevel(bm,geom=[e for e in bm.edges if e.calc_face_angle(0)>1],offset=.04,segments=2,affect='EDGES',clamp_overlap=True)
    for i in range(-9,10):
        bmesh.ops.bisect_plane(bm,geom=list(bm.verts)+list(bm.edges)+list(bm.faces),dist=.0001,plane_co=(i*.42,0,0),plane_no=(1,0,0))
    for v in bm.verts:
        u,h,d=v.co
        y=-u*1.95
        z=30+h*1.95
        p,normal,_,_=surface.ray_cast((38,y,z),(-1,0,0))
        assert p is not None
        v.co=(p.x+.12+d,y,z)
    # Mapping (-Y,Z,X) reverses winding.
    bmesh.ops.reverse_faces(bm,faces=list(bm.faces))
    bmesh.ops.triangulate(bm,faces=list(bm.faces))
    bm.normal_update()
    bm.verts.index_update()
    return bm
def smooth(x):
    x = max(0,min(1,x))
    return x*x*(3-2*x)

def pouch(mesh,rider,stripe):
    # Project onto the finished front panel. The facing turns under at both
    # hand openings, with a folded welt above the stitch channel.
    surface=BVHTree.FromPolygons([v.co for v in mesh.vertices],
        [tuple(t.vertices) for t in mesh.loop_triangles],all_triangles=True)
    bm=bmesh.new()
    last=[]
    wide=[14.8,14.4,14.1][rider]
    height=[15,13,14][rider]-(1.2 if stripe else 0)
    samples=[0,.008,.02,.034]+[i/32 for i in range(2,31)]+[.966,.98,.992,1]
    across=[-1,-.993,-.975,-.96,-.945,-.92]+[i/20 for i in range(-18,19)]+[.92,.945,.96,.975,.993,1]
    for v in samples:
        row=[]
        width=wide-(6.4 if stripe else 5.3)*smooth((v-.18)/.77)
        z=(-1.2 if rider!=1 else 2.4)+height*v
        for u in across:
            y=u*width
            hit,_,_,_=surface.ray_cast((26,y,z),(-1,0,0))
            assert hit is not None
            edge=1-abs(u)
            seam=.21*exp(-((edge-.032)/.019)**2)-.08*exp(-((edge-.065)/.016)**2)
            roll=.14*(exp(-((v-.02)/.02)**2)+exp(-((v-.98)/.02)**2))
            tuck=smooth(edge/.02)*smooth(min(v,1-v)/.018)
            air=(.62+.13*sin(y*.48+v*3))*sin(pi*v)*(1-u*u)
            height_at_point=-.08+tuck*(.42+air+roll+seam)
            row.append(bm.verts.new((hit.x+height_at_point,y,z)))
        for j in range(len(last)-1):
            bm.faces.new([last[j],last[j+1],row[j+1],row[j]])
        last=row
    bmesh.ops.triangulate(bm,faces=list(bm.faces))
    bm.normal_update()
    bm.verts.index_update()
    return bm

def tailor(style,rider):
    hood = style in ('Heavy','Stripe')
    stripe = style == 'Stripe'
    athletic = rider==1 and style=='Box'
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
    # Different pattern blocks: cropped technical, long box fit and tapered athletic.
    w = (21.5 if stripe else 22 if hood else 19 if tank else 20.5)+[0,.35,1.1][rider]
    depth = (14.5 if hood else 13.5)+[0,.65,.95][rider]
    if rider==1:
        w=19.65 if hood else 17.9 if tank else 18.45
    last = []
    for z,a,b in [(-8,-.4,-1),(-8,0,0),(-7.6,0,0),(-5,0,0),(-4.6,-.2,0),(-4.2,.25,.5),
                  (-2,.7,1),(3,.6,.5),(8,0,0),(15,-.5,-1),(20,-.4,-.6),(26,0,0),(29,0,0)]:
        waist=exp(-((z-9)/13)**2)
        drop=([1.0,1.35,-.6][rider]+(2.4 if stripe else 0))*smooth((18-z)/20)
        row=ring(depth+a-waist*[.5,0,1.4][rider],w+b-waist*[1.1,0,2.2][rider],z+drop)
        if rider==1:
            for idx in row:
                x,y,h=verts[idx]
                # Shape side seams into the waist, then release them over the hip.
                taper=exp(-((z-10)/10)**2)*smooth((23-z)/9)
                front=smooth(x/10)
                rib=smooth((-z-2)/4) if hood else 0
                x*=1-(.135+.055*front)*taper-.034*rib
                y*=1-.121*taper-.054*rib
                # Stack the hem over the waistband, retaining length over the back.
                lift=6.9 if athletic else 5.9 if tank else 3.2 if stripe else 5.
                h+=lift*41.5/52.54*smooth((19-z)/22)*(1-.24*smooth(-x/11))
                x*=1-(.115 if athletic else .086)*smooth((20-z)/16)
                y*=1-.04*smooth((16-z)/11)
                # Clear the rear waistband when the pelvis rotates forwards.
                x*=1+.105*smooth(-x/9)*exp(-((z+4)/4)**2)
                verts[idx]=(x,y,h-1.35*smooth(-x/12)*smooth((8-z)/15)+.37*sin(idx%32*pi/16)*taper)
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
                x=depth*cos(q)*(1-[.33,.24,.31][rider]*t*t)
                y=w*sin(q)*(1-.14*t*t if tank else 1+.08*t)
                z=29+[20,19,19.1][rider]*t-abs(i/5)**2*t*[1.6,2.1,1.5][rider]
                if side==0:
                    z-= (10 if tank else 5)*t**3*exp(-(i/[2.5,2.6,2.1][rider])**2)
                if rider==1:
                    z-=1.9*t*t*smooth((abs(i)-2)/3)
                    y*=1-.045*t
                    if athletic:
                        z-=1.05*t*t*smooth((abs(i)-1)/3)
                        x*=1-.082*t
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
            if athletic:
                # Fold the cuff back inside rather than leaving a single open edge.
                profile += [(19.45,8.35),(19.,8.18),(17.2,8.1),(16.9,8.4)]
        for d,r in profile:
            r*=(1+[-.05,-.015,-.06][rider]*smooth((56-d)/10))
            if rider==1:
                r*=1.-(.165 if hood else .16)*smooth((59-d)/9)
                if hood:
                    r*=1.-.075*exp(-((d-40)/8)**2)
            if stripe:
                r*=1.-.085*smooth((d-6)/18)*smooth((59-d)/6)
            if not hood:
                d*=[1,.76,.82][rider]
                if athletic:
                    r*=.955
                r*=1-[.12,.11,.10][rider]*smooth((d-4)/13)
            row=[]
            for k in range(len(loop)):
                q=(k-5)*2*pi/len(loop)
                x=r*cos(q)
                y=sign*(19+sin(.39)*d+sin(q)*r*cos(.39))
                z=41.5-cos(.39)*d+sin(q)*r*sin(.39)
                if rider==1:
                    crown=smooth((10-d)/9)*max(0,sin(q))
                    z+=.45*crown
                    y-=sign*.75*crown
                row.append(point((x,y,z),smooth((d+3)/15)))
            connect(loop,row)
            loop=row
    neck=panels[0][-1][3:8]+[r[0] for r in bridges[1][1:-1]]+panels[1][-1][3:8]+[r[0] for r in bridges[0][-2:0:-1]]
    # One continuous oval rib band. Size the opening independently of shoulder span.
    contour=[]
    for k,i in enumerate(neck):
        a=(k-2)*pi/8
        x,y=cos(a),sin(a)
        p=((9.1,9.7,9.4)[rider]*x+.6,(8.6,8.8,8.5)[rider]*y,
           (48.5,47.6,47.8)[rider]-(8 if tank else 3.8)*max(0,x)**2)
        if rider==1 and not hood:
            p=(p[0]+1.25*max(0,-x),p[1],p[2]-.9*max(0,-x))
        verts[i]=p
        contour.append(p)
    for size,dz in [(1,.18),(.985,.4),(.89,1.05),(.86,1.12),(.84,.9),(.84,-.4)]:
        row=[point((x*size,y*size,z+dz)) for x,y,z in contour]
        connect(neck,row)
        neck=row
    if hood:
        last=[]
        for z,x,y,offset in [(23,.3,1,-14),(26,3,10,-15),(33,6,16,-15),(42,8,19,-13),
                             (48,9,16,-9),(52,8,14,-7),(53,6,12,-7),(49,5,11,-7),(39,2,6,-13)]:
            if rider==1: x,y,z,offset=x*.84,y*.84,23+(z-23)*.91,offset+.6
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
    # Settle the coarse cloth cage in SI units before subdividing. Pin the
    # yoke, waistband and sleeve anchors so the game bind points stay fixed.
    pin=obj.vertex_groups.new(name="Supports")
    for v in mesh.vertices:
        x,y,z=v.co
        free=smooth((27-z)/10)*smooth((z+6)/7)*(1-weights[v.index])
        pin.add([v.index],1-free,'REPLACE')
        v.co*=.01
    scene=bpy.context.scene
    scene.frame_set(1)
    solver=obj.modifiers.new("Gravity","CLOTH")
    props=solver.settings
    props.quality=6
    props.mass=(.27 if hood else .14)/len(mesh.vertices)
    props.vertex_group_mass=pin.name
    props.bending_stiffness=.6 if hood else .18
    props.tension_stiffness=28 if hood else 16
    props.compression_stiffness=12 if hood else 7
    solver.collision_settings.use_collision=False
    for frame in range(1,9):
        scene.frame_set(frame)
        deps=bpy.context.evaluated_depsgraph_get()
        deps.update()
    result=[v.co.copy() for v in obj.evaluated_get(deps).data.vertices]
    obj.modifiers.remove(solver)
    delta=0.
    for v,q in zip(mesh.vertices,result):
        offset=(q-v.co)*100
        assert all(abs(c)<100 for c in offset)
        # Limit the rest displacement to the garment's fit allowance.
        offset*=min(.65,.85/max(.001,offset.length))
        v.co=v.co*100+offset
        delta=max(delta,offset.length)
    print(style,rider,"settle cm",round(delta,4),file=report)
    scene.frame_set(1)
    obj.vertex_groups.clear()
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
        wgt=next((g.weight for g in v.groups if g.group==0),0.)
        d=(abs(y)-19)*sin(.39)+(41.5-z)*cos(.39)
        under=smooth((z+5)/5)*smooth((26-z)/14)
        crease=0
        for height,slope,phase in [(2,.19,.4),(6,-.21,2.1),(12,.35,4),(17,-.55,3)]:
            phase+=rider*1.75
            height+=rider*cos(phase)
            dist=z-height-slope*y-2*sin(2*a+phase)
            crease+=(.55*exp(-((dist+1.6)/1.6)**2)-.76*exp(-(dist/.85)**2))*(.6+.4*sin(a+phase))
        cloth=under*crease+.26*sin(9*a+.08*z)*smooth((35-z)/14)+.13*sin(15*a-.15*z)
        sleeve=(.48*sin(d*1.2+x*.34)+.24*sin(d*1.87-x*.5))*(exp(-((d-31)/7)**2)+exp(-((d-51)/5)**2))
        if d>55 and hood:sleeve=.07*sin(atan2(abs(y)-19-sin(.39)*d,x)*22)
        if rider==1:
            cloth*=.58
            # Paired tension lines radiate from the underarms, away from the print.
            dist=z-29+.63*(16-abs(y))
            cloth+=smooth((abs(y)-7)/8)*(.3*exp(-(dist/1.25)**2)-.24*exp(-((dist+1.6)/1.1)**2))
            if athletic:
                sleeve+=.16*sin(1.7*d+.45*x)*exp(-((d-10)/3)**2)
        changes.append(v.normal*(cloth*(1-wgt)+sleeve*wgt))
    for v,p in zip(mesh.vertices,changes):v.co+=p
    mesh.update()
    if not tank:
        assert sum(g.weight>.97 for v in mesh.vertices for g in v.groups if g.group==0)>100
    assert not any(g.weight>.01 for v in mesh.vertices if abs(v.co.y)<9 and v.co.z<22
                   for g in v.groups if g.group==0)
    mesh.calc_loop_triangles()
    badge=rubber_patch(mesh,rider)
    pocket=pouch(mesh,rider,stripe) if hood else bmesh.new()
    with (dest/(style+['','CJ','Street'][rider]+'.cut')).open('wb') as out:
        out.write(struct.pack('<4sII',b'CUT1',len(mesh.vertices)+len(badge.verts)+len(pocket.verts),len(mesh.loop_triangles)+len(badge.faces)+len(pocket.faces)))
        for v in mesh.vertices:
            out.write(struct.pack('<7f',*v.co,*v.normal,next((g.weight for g in v.groups if g.group==0),0.)))
        for v in badge.verts:out.write(struct.pack('<7f',*v.co,*v.normal,-1))
        for v in pocket.verts:out.write(struct.pack('<7f',*v.co,*v.normal,0))
        for tri in mesh.loop_triangles:out.write(struct.pack('<3I',*reversed(tri.vertices)))
        for face in badge.faces:out.write(struct.pack('<3I',*[len(mesh.vertices)+v.index for v in reversed(list(face.verts))]))
        for face in pocket.faces:out.write(struct.pack('<3I',*[len(mesh.vertices)+len(badge.verts)+v.index for v in reversed(list(face.verts))]))
    pocket.free()
    badge.free()
    print(style,len(mesh.vertices))
    bpy.data.objects.remove(obj,do_unlink=True)
if __name__ == '__main__':
    import traceback
    with (dest.parents[1]/'BuildLocal/TailorReport.txt').open('w') as report:
        try:
            for name in ['Heavy','Box','Track','Stripe']:
                for rider in range(3):tailor(name,rider)
                print(name,file=report)
        except Exception:
            traceback.print_exc(file=report)
            raise
