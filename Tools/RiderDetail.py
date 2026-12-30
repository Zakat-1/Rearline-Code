"""Curvature-based near LOD for head and arm surfaces from original RUV2."""
from pathlib import Path
import numpy as np
from struct import pack
root=Path(__file__).resolve().parents[1]/'Content/Riders'

def detail(v,f,fore):
    # Split only rigid edges that share a bind space. Preserve skin weights,
    # UV borders and crease edges. All faces sharing an edge use the same midpoint.
    e,t,count=np.unique(np.sort(f[:,[[0,1],[1,2],[2,0]]].reshape(-1,2)),axis=0,
                        return_inverse=True,return_counts=True)
    l,r=v[e[:,0]],v[e[:,1]]
    b=l[:,13].copy().view('I')
    use=(l[:,13].copy().view('I')==r[:,13].copy().view('I'))&(l[:,12]==0)&(r[:,12]==0)
    use&=(b==1)|(b==3)|(b==8)
    use&=(count==2)&(np.sum(l[:,3:6]*r[:,3:6],axis=1)>.25)
    ix=np.full(len(e),-1)
    ix[use]=np.arange(use.sum())+len(v)
    l,r=l[use],r[use]
    scale=np.ones((len(l),3))
    scale[:,2]=np.where(b[use]==1,1.,fore)
    mid=(l+r)*.5
    mid[:,13:15]=l[:,13:15]
    mid[:,20]=l[:,20]
    def norm(a):return a/np.maximum(np.linalg.norm(a,axis=1,keepdims=True),1.e-8)
    mid[:,3:6]=norm(mid[:,3:6])
    mid[:,17:20]=norm(mid[:,17:20])
    delta=(l[:,:3]-r[:,:3])*scale
    # Cubic Hermite midpoint, clamped to 1.4 mm at silhouette creases.
    d=np.sum(delta*(l[:,3:6]-r[:,3:6]),axis=1)/8
    mid[:,:3]+=mid[:,3:6]*np.clip(d,-.0014,.0014)[:,None]/scale
    faces=[]
    for tri,ids in zip(f,ix[t].reshape(-1,3)):
        bits=sum(1<<i for i,n in enumerate(ids) if n>=0)
        if not bits:
            faces.append(tri)
            continue
        j={1:0,2:1,4:2,3:0,6:1,5:2,7:0}[bits]
        a,b,c=np.roll(tri,-j)
        m,n,p=np.roll(ids,-j)
        if bits==7:faces.extend([(a,m,p),(m,b,n),(p,n,c),(m,n,p)])
        elif n>=0:faces.extend([(a,m,c),(m,n,c),(m,b,n)])
        else:faces.extend([(a,m,c),(m,b,c)])
    return np.vstack([v,mid]),np.asarray(faces,dtype='<u4')

def build(name,slots,fore):
    with (root/(name+'.rig')).open('rb') as source:
        _,nv,ni,ns=np.fromfile(source,'<u4',4)
        ranges=np.fromfile(source,'<u4',ns*3).reshape(-1,3)
        data=np.fromfile(source,'<f4',nv*21).reshape(-1,21)
        idx=np.fromfile(source,'<u4',ni)
    points=[]
    faces=[]
    sizes=[]
    for slot,count,size in ranges:
        v,f=data[:count],idx[:size].reshape(-1,3)
        if slot in slots:v,f=detail(v,f,fore)
        assert f.max()<len(v) and np.isfinite(v).all()
        sizes.append((slot,len(v),f.size))
        points.append(v)
        faces.append(f)
        data,idx=data[count:],idx[size:]
    v=np.vstack(points)
    f=np.vstack(faces)
    assert len(v)<100000 and f.size<800000 and len(f)>ni//3
    with (root/(name+'Near.cut')).open('wb') as out:
        out.write(pack('<4sIII',b'RUV2',len(v),f.size,ns))
        np.array(sizes,'<u4').tofile(out)
        v.astype('<f4').tofile(out)
        f.tofile(out)
    print(name,ni//3,len(f),len(v))
if __name__=='__main__':
    build('CJ',{2,3,7},np.linalg.norm([.014,.141,-.217]))
    build('Street',{0},np.linalg.norm([.06,.22,-.11]))
