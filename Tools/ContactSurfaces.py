"""LOD0 mesh sections from RideInventory, positions in chassis metres."""
import numpy as np, struct
from pathlib import Path
def sections(path):
    with path.open('rb') as f:
        while header:=f.read(12):
            i,n,m=struct.unpack('<III',header)
            xyz=np.fromfile(f,'<f4',n*3).reshape(-1,3)
            tri=np.fromfile(f,'<u4',m).reshape(-1,3)
            if n and m: yield i,xyz,tri
def height(t,x,y):
    # Vertical line against indexed LOD0 triangles, barycentric coordinates.
    a=t[:,0]
    b,c=t[:,1]-a,t[:,2]-a
    d=b[:,0]*c[:,1]-c[:,0]*b[:,1]
    dx,dy=x-a[:,0],y-a[:,1]
    with np.errstate(divide='ignore',invalid='ignore'):
        u=(dx*c[:,1]-dy*c[:,0])/d
        v=(dy*b[:,0]-dx*b[:,1])/d
        z=a[:,2]+u*b[:,2]+v*c[:,2]
        h=z[(u>=0)&(v>=0)&(u+v<=1)]
    return float(h.max()) if len(h) else None

def build():
    import re
    source=Path('Source/Rearline/Private/Ride.cpp').read_text()
    result=['// Generated from UE LOD0 by Tools/ContactSurfaces.py; metres in chassis coordinates.']
    for name,key in zip(('S01','YZ','MT'),('S-01','YZ450F','MT-09 SP')):
        spec=source.split('{"'+key+'"')[1]
        vectors=[tuple(map(float,s.split(','))) for s in re.findall(r'\{([.0-9,-]+)\}',spec)[:20]]
        seat,deck,grip,bar,mass,top,ankle,peg,shoulder,pad=vectors[6:16]
        t=np.concatenate([v[f] for _,v,f in sections(Path('BuildLocal/SM_'+name+'_Chassis.tri'))])
        def sample(x,y):
            z=height(t,x,y)
            if z is None: raise ValueError((name,x,y))
            return '{%.6f,%.6f,%.6f}'%(x,y,z)
        front=deck[0] if name!='S01' else max(np.linspace(seat[0],deck[0],32),key=lambda x:height(t,x,0) or 0)
        contacts=[sample(x,0) for x in (pad[0],seat[0],front)]
        contacts+=[sample(pad[0],pad[1]),sample(top[0],.094)]
        # Uppermost solid surface between seat and handlebar.
        if name!='S01':
            strip=t[(t[:,:,0].max(1)>seat[0])&(t[:,:,0].min(1)<grip[0])]
            xs=np.linspace(deck[0],grip[0],32)
            peaks=[x for x in xs if (height(strip,x,0) or 0)<grip[2] and height(strip,x,pad[1])]
            x=max(peaks,key=lambda x:height(strip,x,pad[1]))
            contacts.append(sample(x,0))
        else:contacts.append('{}')
        # Conservative lateral envelope. X and Z cells, 50 mm. Only features
        # connected to the upper bodywork count, not separate foot controls.
        bins=np.zeros((24,20),dtype=int)
        for points in (t[:,0],t[:,1],t[:,2],t.mean(axis=1)):
            ix=np.floor(points[:,0]*20).astype(int)
            iz=np.floor((points[:,2]-.30)*20).astype(int)
            valid=(ix>=0)&(ix<24)&(iz>=0)&(iz<20)
            np.maximum.at(bins,(ix[valid],iz[valid]),np.ceil(abs(points[valid,1])*1000).astype(int))
        result.append('{'+','.join(contacts)+', {')
        result.extend('    {'+','.join(map(str,row))+'},' for row in bins)
        result.append('}},')
        print(name,contacts)
    Path('Source/Rearline/Private/SurfaceSamples.inl').write_text('\n'.join(result)+'\n')
if __name__=='__main__':build()
