"""Bake seamless detail tiles locally, then run in Unreal Editor to layer on RUV2."""
from pathlib import Path
src=Path(__file__).resolve().parents[1]/'BuildLocal/Textiles'
styles=['Circuit','West','Alpine']
def bake():
    import numpy as np
    from PIL import Image
    src.mkdir(exist_ok=True,parents=True)
    y,x=np.mgrid[:1024,:1024].astype('f')*(2*np.pi/1024)
    rng=np.random.default_rng(815)
    for i,name in enumerate(styles):
        for shoe in [False,True]:
            if shoe:
                h=[np.sin(68*x)*np.sin(68*y)+.45*np.cos(136*x+136*y),
                   np.sin(77*x+np.sin(51*y))*np.cos(92*y+.8*np.sin(26*x)),
                   np.cos(52*x+48*y)+np.sin(52*x-48*y)+.3*np.sin(104*y)][i]
            else:
                h=np.sin((90+13*i)*x+(45+7*i)*y+.6*np.cos(84*y))+.65*np.cos(138*y-16*x)
            h+=rng.normal(0,.18,h.shape)
            dx,dy=[np.roll(h,1,j)-np.roll(h,-1,j) for j in [1,0]]
            n=np.stack([.23*dx,.23*dy,np.ones_like(h)],2)
            n/=np.linalg.norm(n,axis=2,keepdims=True)
            Image.fromarray((127.5+127.5*n).astype('uint8')).save(src/(name+('Boot' if shoe else 'Twill')+'.png'))

    # Periodic pits and fine directional creases. Pack cavity and oil variation separately.
    from PIL import ImageFilter
    seed=rng.random(x.shape)
    pits=Image.fromarray(np.uint8((seed>.963)*255))
    pores=np.array(pits.filter(ImageFilter.GaussianBlur(1.05)),dtype='f')/40.
    fine=np.cos(61*x+9*np.sin(9*y)+np.sin(32*x+17*y))**12
    h=-pores-.22*fine+rng.normal(0,.044,x.shape)
    slopes=[np.roll(h,1,j)-np.roll(h,-1,j) for j in [1,0]]
    n=np.stack([.34*slopes[0],.34*slopes[1],np.ones_like(h)],2)
    n/=np.linalg.norm(n,axis=2,keepdims=True)
    Image.fromarray((127.5+127.5*n).astype('uint8')).save(src/'Dermis_N.png')
    oil=.05*np.sin(11*x+6*np.cos(5*y))+.04*np.cos(9*y-6*x)
    mr=np.stack([1-.065*pores,.55+oil+.08*pores,.35+.25*fine],2)
    Image.fromarray(np.uint8(255*np.clip(mr,0,1))).save(src/'Dermis_M.png')

def build(u):
    lib=u.EditorAssetLibrary
    tools=u.AssetToolsHelpers.get_asset_tools()
    edit=u.MaterialEditingLibrary
    folder='/Game/Rearline/Textiles'
    def props(obj,**attrs):
        for k,v in attrs.items():obj.set_editor_property(k,v)
        return obj
    def node(kind,x,y,**attrs):
        return props(edit.create_material_expression(mat,getattr(u,'MaterialExpression'+kind),x,y),**attrs)
    def connect(a,out,b,pin):
        assert edit.connect_material_expressions(a,out,b,pin),pin
    def link(a,out,pin):
        assert edit.connect_material_property(a,out,getattr(u.MaterialProperty,'MP_'+pin)),pin
    def tex(path,mode,y):
        t=lib.load_asset(path)
        assert t,path
        return node('TextureSample',-1200,y,texture=t,sampler_type=getattr(u.MaterialSamplerType,'SAMPLERTYPE_'+mode))
    for i,style in enumerate(styles):
        for shoe in [False,True]:
            name=style+('Boot' if shoe else 'Twill')
            task=props(u.AssetImportTask(),automated=True,replace_existing=True,save=True,filename=str(src/(name+'.png')),destination_path=folder)
            tools.import_asset_tasks([task])
            detail=folder+'/'+name
            tile=lib.load_asset(detail)
            props(tile,srgb=False,compression_settings=u.TextureCompressionSettings.TC_NORMALMAP)
            assert lib.save_loaded_asset(tile,False)
            key='M_'+name
            path=folder+'/'+key
            mat=lib.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(key,folder,u.Material,u.MaterialFactoryNew())
            edit.delete_all_material_expressions(mat)
            props(mat,two_sided=True)
            base='/Game/Rearline/RiderMaps/R1_'+('0_' if shoe else '4_')
            diff=tex(base+'D','COLOR',-580)
            gray=node('DotProduct',-860,-580)
            connect(diff,'RGB',gray,'A')
            connect(node('Constant3Vector',-1190,-810,constant=u.LinearColor(.2126,.7152,.0722,1)),'',gray,'B')
            gain=node('Multiply',-660,-580,const_b=5.0 if shoe else 19.0)
            connect(gray,'',gain,'A')
            dye=node('Multiply',-370,-560)
            connect(gain,'',dye,'A')
            connect(node('VertexColor',-650,-385),'',dye,'B')
            link(dye,'','BASE_COLOR')
            low=tex(base+'N','NORMAL',-210)
            high=tex(detail,'NORMAL',75)
            repeats=[2.5,3.,2.][i] if shoe else [7.,6.,8.][i]
            connect(node('TextureCoordinate',-1450,85,u_tiling=repeats,v_tiling=repeats),'',high,'UVs')
            scale=node('Multiply',-850,75)
            connect(high,'RGB',scale,'A')
            strength=[.40,.23,.54][i] if shoe else [.42,.37,.31][i]
            connect(node('Constant3Vector',-1150,415,constant=u.LinearColor(strength,strength,0,1)),'',scale,'B')
            blend=node('Add',-610,-100)
            connect(low,'RGB',blend,'A')
            connect(scale,'',blend,'B')
            normal=node('Normalize',-365,-100)
            connect(blend,'',normal,'')
            link(normal,'','NORMAL')
            mix=node('LinearInterpolate',-465,370,const_b=([.56,.46,.74] if shoe else [.85,.92,.82])[i],const_alpha=.48)
            connect(tex(base+'M','MASKS',655),'G',mix,'A')
            link(mix,'','ROUGHNESS')
            edit.recompile_material(mat)
            assert lib.save_loaded_asset(mat,False)
    for suffix,mode in [('N','NORMALMAP'),('M','MASKS')]:
        name='Dermis_'+suffix
        task=props(u.AssetImportTask(),automated=True,replace_existing=True,save=True,filename=str(src/(name+'.png')),destination_path=folder)
        tools.import_asset_tasks([task])
        tile=lib.load_asset(folder+'/'+name)
        props(tile,srgb=False,compression_settings=getattr(u.TextureCompressionSettings,'TC_'+mode))
        assert lib.save_loaded_asset(tile,False)
    for slot in ['R1_2','R1_3','R1_7','R2_0','R1_1','R2_1','R2_2']:
        key='M_Detail_'+slot
        path=folder+'/'+key
        mat=lib.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(key,folder,u.Material,u.MaterialFactoryNew())
        edit.delete_all_material_expressions(mat)
        props(mat,two_sided=True)
        base='/Game/Rearline/RiderMaps/'+slot+'_'
        diffuse=tex(base+'D','COLOR',-850)
        if slot in ('R1_1','R2_1','R2_2'):
            props(mat,blend_mode=u.BlendMode.BLEND_MASKED,opacity_mask_clip_value=.24)
            link(diffuse,'A','OPACITY_MASK')
            link(diffuse,'RGB','BASE_COLOR')
            if slot=='R1_1':link(tex(base+'N','NORMAL',0),'RGB','NORMAL')
            sheen=node('LinearInterpolate',-500,-250,const_a=.78,const_b=.53)
            connect(diffuse,'A',sheen,'Alpha')
            link(sheen,'','ROUGHNESS')
            link(node('Constant',-500,50,r=.25),'','SPECULAR')
        else:
            repeats={'R1_2':3.,'R1_3':4.,'R1_7':6.,'R2_0':8.}[slot]
            uv=node('TextureCoordinate',-1550,180,u_tiling=repeats,v_tiling=repeats)
            masks=tex(folder+'/Dermis_M','MASKS',430)
            detail=tex(folder+'/Dermis_N','NORMAL',26)
            for t in (masks,detail):connect(uv,'',t,'UVs')
            link(masks,'R','AMBIENT_OCCLUSION')
            link(node('Constant',-360,500,r=.32),'','SPECULAR')
            gain=node('Multiply',-590,-780,const_b=.91 if slot=='R2_0' else .98)
            connect(diffuse,'RGB',gain,'A')
            link(gain,'','BASE_COLOR')
            rough=node('LinearInterpolate',-500,285,const_a=.49 if slot=='R1_3' else .62,const_alpha=.56)
            if slot=='R2_0':connect(tex(base+'M','MASKS',805),'G',rough,'A')
            connect(masks,'G',rough,'B')
            link(rough,'','ROUGHNESS')
            scale=node('Multiply',-855,-30)
            connect(detail,'RGB',scale,'A')
            connect(node('Constant3Vector',-860,130,constant=u.LinearColor(.46,.46,0,1)),'',scale,'B')
            blend=node('Add',-610,-235)
            connect(tex(base+'N','NORMAL',-390),'RGB',blend,'A')
            connect(scale,'',blend,'B')
            normal=node('Normalize',-365,-235)
            connect(blend,'',normal,'')
            link(normal,'','NORMAL')
        edit.recompile_material(mat)
        assert lib.save_loaded_asset(mat,False)
    u.log('LOWER_FINISH_COMPLETE')
try:
    import unreal
except ImportError:
    bake()
else:
    build(unreal)
