"""Cut three independent RUV2 lower outfits in metres, retaining the supplied UV islands."""
from pathlib import Path
import numpy as np
from struct import pack

root=Path(__file__).resolve().parents[1]/'Content/Riders'
def unit(v):
    return v/np.maximum(np.linalg.norm(v,axis=-1,keepdims=True),1e-10)

def ramp(v):
    t=np.clip(v,0,1)
    return t*t*(3-2*t)

# Reconstruct bind frames from PackRiders. Weld positions across UVs only for fitting.
origin=np.zeros((12,3))
axis=np.tile(np.eye(3),(12,1,1))
length=np.ones((12,3))
def frame(i,p,q):
    origin[i]=p
    d=np.subtract(q,p)
    z=unit(d)
    y=unit(np.cross(z,[1,0,0]))
    axis[i]=[np.cross(y,z),y,z]
    length[i,2]=np.linalg.norm(d)
frame(0,[-.007,0,.936],[-.045,0,1.46])
for k,s in [(4,-1),(9,1)]:
    leg=[[-.007,.096*s,.908],[-.024,.127*s,.503],[-.059,.159*s,.092]]
    frame(k,*leg[:2])
    frame(k+1,*leg[1:])
    origin[k+2]=leg[-1]

def decode(v):
    ids=v[:,13:15].copy().view('I')
    p=np.zeros((len(v),3))
    n=p.copy()
    w=np.zeros((len(v),12))
    for j in range(2):
        i=ids[:,j]
        a=v[:,12] if j else 1-v[:,12]
        w[np.arange(len(v)),i]+=a
        p+=a[:,None]*(origin[i]+np.einsum('ij,ijk->ik',v[:,6*j:6*j+3]*length[i],axis[i]))
        n+=a[:,None]*np.einsum('ij,ijk->ik',v[:,6*j+3:6*j+6],axis[i])
    return np.c_[p,unit(n),w,v[:,15:17],v[:,20]]

def refine(v,f,amount):
    e,t=np.unique(np.sort(f[:,[[0,1],[1,2],[2,0]]].reshape(-1,2)),axis=0,return_inverse=True)
    a,b,c=f.T
    i,j,k=t.reshape(-1,3).T+len(v)
    l,r=v[e[:,0]],v[e[:,1]]
    mid=(l+r)*.5
    delta=l[:,:3]-r[:,:3]
    # Hermite edge midpoints on smooth surfaces. Keep split seams closed.
    d=np.sum(delta*(l[:,3:6]-r[:,3:6]),1)*amount
    mid[:,:3]+=unit(mid[:,3:6])*np.clip(d,-.002,.002)[:,None]
    return np.vstack([v,mid]),np.column_stack([a,i,k,i,b,j,k,j,c,i,j,k]).reshape(-1,3)

def fit(v,shoe,style):
    x,y,z=v[:,:3].T
    s=np.sign(y)
    if shoe:
        h=z.copy()
        u=x+.059
        # Reinforced mid, broad court low and narrow running shoe.
        y[:]=s*(.159+(abs(y)-.159)*[.99,1.035,.94][style])
        x[:]=u*[.97,1.,.945][style]-.059
        instep=ramp((.16-u)/.12)*ramp((h-.038)/.07)
        z[:]=.092+(h-.092)*[.080,.0936,.09][style]/.0936+instep*[.039,.007,.018][style]
        z[:]+=ramp((u-.135)/.10)*[.009,.003,.014][style]
        return
    cy=np.interp(z,[.092,.503,.908],[.159,.127,.096])
    cx=np.interp(z,[.092,.503,.908],[-.059,-.024,-.007])
    a=np.arctan2(abs(y)-cy,x-cx)
    # Independent ease at hem, calf, knee and thigh. Keep the inseam joined.
    ease=np.interp(z,[0,.12,.19,.32,.49,.64,.82,.92],
        [[.83,.81,.94,.97,.99,.96,.96,1],[.82,.81,.87,.91,.94,.96,.97,1],
         [.76,.77,.82,.86,.92,.94,.97,1]][style])
    for level,width,depth in [[.48,.085,.043],[.185,.070,.062]]:
        phase=140*(z-level)+2*np.sin(a+style)+.8*np.sin(3*a)
        ease+=depth*np.exp(-((z-level)/width)**2)*np.sin(phase)
    # Retain clearance for a flexed waist without widening the cuff.
    if style==1:
        ease-=.055*ramp((z-.83)/.085)
    x[:]=cx+(x-cx)*ease
    y[:]+=s*(abs(y)-cy)*(ease-1)*ramp(abs(y)/.06)
    z[:]+=ramp((.20-z)/.1)*[.043,.026,.032][style]

def lace(v,f,style):
    # Project each strand onto the actual vamp triangles, interpolating their UVs.
    parts=[v]
    faces=[f]
    start=len(v)
    for side,bone in [(-1,6),(1,11)]:
        tri=v[f]
        tri=tri[(tri[:,:,1]*side>.06).all(1)]
        a,b,c=tri.transpose(1,0,2)
        u=b-a
        w=c-a
        det=u[:,0]*w[:,1]-u[:,1]*w[:,0]
        det[abs(det)<1e-10]=np.nan
        for row in range([6,5,4][style]):
            for sign in [-1,1]:
                path=[]
                for t in np.linspace(-1,1,13):
                    x=.012+row*.014+t*.006*sign
                    y=side*(.159+.028*t)
                    h=((x-a[:,0])*w[:,1]-(y-a[:,1])*w[:,0])/det
                    g=((y-a[:,1])*u[:,0]-(x-a[:,0])*u[:,1])/det
                    mask=(h>=0)&(g>=0)&(h+g<=1)
                    if not mask.any():continue
                    p=a[mask]+h[mask,None]*u[mask]+g[mask,None]*w[mask]
                    hit=p[p[:,2].argmax()].copy()
                    hit[2]+=.002+.003*(1-t*t)*(sign>0)
                    hit[6:18]=0
                    hit[6+bone]=1
                    path.append(hit)
                if len(path)<3:continue
                path=np.array(path)
                direction=unit(np.gradient(path[:,:3],axis=0))
                across=unit(np.cross(direction,[0,0,1]))
                up=np.cross(across,direction)
                for k,pt in enumerate(path):
                    for j in range(6):
                        angle=j*np.pi/3
                        q=pt.copy()
                        q[:3]+=.0026*np.cos(angle)*across[k]+.0016*np.sin(angle)*up[k]
                        q[3:6]=np.cos(angle)*across[k]+np.sin(angle)*up[k]
                        q[20]=2
                        parts.append(q[None])
                        if k:
                            i=start+6*k+j
                            nxt=start+6*k+(j+1)%6
                            faces.append(np.array([[i-6,i,nxt],[nxt,nxt-6,i-6]]))
                start+=6*len(path)
    return np.vstack(parts),np.vstack(faces)

def encode(v,f):
    p=v[:,:3]
    a,b,c=p[f].transpose(1,0,2)
    normals=np.cross(b-a,c-a)
    n=np.zeros_like(p)
    for col in f.T:np.add.at(n,col,normals)
    n=unit(n)
    n*=np.where(np.sum(n*v[:,3:6],axis=1)<0,-1,1)[:,None]
    n=unit(n+v[:,3:6]*.7)
    uv=v[:,18:20]
    da,db,dc=uv[f].transpose(1,0,2)
    du,dv=db-da,dc-da
    tg=((b-a)*dv[:,1,None]-(c-a)*du[:,1,None])*np.sign(du[:,0]*dv[:,1]-dv[:,0]*du[:,1])[:,None]
    t=np.zeros_like(p)
    for col in f.T:np.add.at(t,col,tg)
    t=unit(t-n*np.sum(t*n,1)[:,None])
    out=np.zeros((len(v),21),'<f4')
    ids=np.argsort(-v[:,6:18],axis=1)[:,:2]
    w=np.take_along_axis(v[:,6:18],ids,axis=1)
    out[:,12]=w[:,1]/w.sum(1)
    out[:,13:15]=ids.astype('<u4').view('<f4')
    out[:,15:17]=uv
    out[:,20]=np.where(v[:,20]>1.5,2,np.where(v[:,20]<0,-1,1))
    for j in range(2):
        i=ids[:,j]
        def local(d):return np.einsum('ij,ikj->ik',d,axis[i])
        out[:,j*6:j*6+3]=local(p-origin[i])/length[i]
        out[:,j*6+3:j*6+6]=local(n)
        if not j:out[:,17:20]=local(t)
    assert np.isfinite(out).all() and f.min()>=0 and f.max()<len(out)
    return out

def build():
    with (root/'CJ.rig').open('rb') as src:
        _,n,m,s=np.fromfile(src,'<u4',4)
        ranges=np.fromfile(src,'<u4',3*s).reshape(-1,3)
        data=np.fromfile(src,'<f4',21*n).reshape(-1,21)
        indices=np.fromfile(src,'<u4',m).astype(int)
    sections=[]
    for slot,count,size in ranges:
        if slot in (0,4):
            v=decode(data[:count])
            f=indices[:size].reshape(-1,3)
            v,f=refine(v,f,.075)
            # Keep one refinement pass for the CPU skinning budget.
            sections.append((slot,v,f))
        data,indices=data[count:],indices[size:]
    for style,name in enumerate(['Circuit','West','Alpine']):
        chunks=[]
        faces=[]
        sizes=[]
        for slot,base,mesh in sections:
            v,f=base.copy(),mesh
            fit(v,slot==0,style)
            if slot==0:v,f=lace(v,f,style)
            assert np.allclose(v[:,6:18].sum(1),1,atol=1.e-5)
            if slot==0:
                for bone in (6,11):
                    strands=(v[:,20]>1.5)&(v[:,6+bone]>.99)
                    assert strands.sum()>=4*2*6*10
                assert abs(v[:,2].min()-[.012,-.0016,.002][style])<.003
            chunks.append(encode(v,f))
            faces.append(f)
            sizes.append((slot,len(v),f.size))
        with (root/(name+'.cut')).open('wb') as out:
            points=np.vstack(chunks)
            tris=np.vstack(faces)
            print(name,len(points),len(tris))
            out.write(pack('<4sIII',b'RUV2',len(points),tris.size,len(sizes)))
            np.array(sizes,'<u4').tofile(out)
            points.tofile(out)
            tris.astype('<u4').tofile(out)
if __name__=='__main__':build()
