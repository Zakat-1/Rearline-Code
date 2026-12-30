"""Sample original footwear and jeans luminance at the actual RUV2 seam vertices."""
from pathlib import Path
import numpy as np
from PIL import Image
root=Path(__file__).resolve().parents[1]
folder=root/'Content/Riders'
data=(folder/'CJ.rig').read_bytes()
count,_,sections=np.frombuffer(data,'<u4',3,4)
ranges=np.frombuffer(data,'<u4',sections*3,16).reshape(-1,3)
uv=np.frombuffer(data,'<f4',count*21,16+12*sections).reshape(-1,21)[:,15:17]
offset=0
detail=[]
for key,n,_ in ranges:
    if key in (0,4):
        tex=np.array(Image.open(root/f'BuildLocal/RiderMaps/R1_{key}_D.tga').convert('L'))
        x,y=((uv[offset:offset+n]%1)*tex.shape[::-1]).astype(int).T
        detail.append(tex[y%tex.shape[0],x%tex.shape[1]])
    offset+=n
np.concatenate(detail).tofile(folder/'Dye.cut')
