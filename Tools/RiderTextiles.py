"""Run in project Python to bake cloth, then in Unreal's Python to build materials."""
from pathlib import Path
root=Path(__file__).resolve().parents[1]
src=root/'BuildLocal/Textiles'
styles=['Circuit','West','Alpine']
def bake():
    import numpy as np
    from PIL import Image,ImageDraw,ImageFont
    import os
    src.mkdir(exist_ok=True)
    n=2048
    for i,name in enumerate(styles):
        rng=np.random.default_rng(921+i)
        y,x=np.mgrid[:n,:n].astype('f')* (2*np.pi/n)
        # Interlocked abrasion panels, diagonal terry, vertical rib knit.
        if i==0:
            fibers=np.cos(302*x)*np.sin(328*y)+.55*np.cos(151*x+164*y)
        elif i==1:
            fibers=np.cos(414*x+116*y+.7*np.sin(180*y))+.45*np.cos(362*y)
        else:
            fibers=np.sin(279*x+.55*np.cos(228*y))+.38*np.cos(456*y)
        grain=rng.normal(0,.15,(n,n)).astype('f')
        height=fibers+grain
        albedo=np.clip(216+height*10+3*np.cos(78*x+4*y)+2*np.sin(156*y),0,255).astype('uint8')
        img=Image.fromarray(albedo)
        draw=ImageDraw.Draw(img)
        def line(points,w=5):
            draw.line(points,fill=78,width=w+6)
            draw.line(points,fill=244,width=w)
        for side in (-1,1):
            def pt(cm,z):return (int(1024+side*cm*32),int((53-z)*32))
            if i==0:
                line([pt(6,47),pt(16,35),pt(21,27)],6)
                for k in range(3):
                    draw.polygon([pt(13,20-k*3),pt(25,28-k*3),pt(25,25-k*3),pt(13,19-k*3)],fill=92)
                line([pt(10,12),pt(16,3)],9)
            elif i==1:
                line([pt(18,34),pt(20,18),pt(21,-7)],4)
                for z in [36,35,34.6,17,16.5]:
                    line([pt(0,z),pt(26,z)],4 if z!=36 else 20)
            else:
                draw.polygon([pt(8,49),pt(24,49),pt(24,33),pt(18,28)],fill=92)
                line([pt(8,49),pt(18,28),pt(23,30)],6)
                for k in range(22):
                    line([pt(15,21-k*.9),pt(19,24-k*.9)],3)
        for z in (-6.6,-6.2):
            for j in range(0,n,12):draw.line([(j,int((53-z)*32)),(j+7,int((53-z)*32))],fill=93,width=3)
        badge=Image.new('L',(290,82),24)
        font=ImageFont.truetype(str(Path(os.environ['WINDIR'])/'Fonts/arialbd.ttf'),41)
        ImageDraw.Draw(badge).text((145,40),['RL // 01','WEST  03','ALPINE'][i],font=font,anchor='mm',fill=245)
        img.paste(badge,(545,1670))
        pattern=np.asarray(img).astype('f')
        height+=np.clip(pattern-216,-130,40)*.032
        dx=(np.roll(height,1,1)-np.roll(height,-1,1))*.075
        dy=(np.roll(height,1,0)-np.roll(height,-1,0))*.075
        normal=np.stack([dx,dy,np.ones_like(dx)],2)
        normal/=np.linalg.norm(normal,axis=2,keepdims=True)
        Image.fromarray((127.5+127.5*normal).astype('uint8')).save(src/(name+'_N.png'))
        img.convert('RGB').save(src/(name+'_D.png'))
        rough=np.clip([204,226,217][i]+grain*36+fibers*8-(pattern<120)*34,0,255)
        Image.fromarray(rough.astype('uint8')).convert('RGB').save(src/(name+'_R.png'))
def build(u):
    folder='/Game/Rearline/Textiles'
    lib=u.EditorAssetLibrary
    lib.make_directory(folder)
    tools=u.AssetToolsHelpers.get_asset_tools()
    edit=u.MaterialEditingLibrary
    def props(obj,**attrs):
        for k,v in attrs.items():obj.set_editor_property(k,v)
        return obj
    def node(kind,x,y,**attrs):
        return props(edit.create_material_expression(mat,getattr(u,'MaterialExpression'+kind),x,y),**attrs)
    def sample(path,mode,y):
        tex=lib.load_asset(path)
        assert tex,path
        return node('TextureSample',-940,y,texture=tex,sampler_type=getattr(u.MaterialSamplerType,'SAMPLERTYPE_'+mode))
    def connect(a,out,b,pin):
        assert edit.connect_material_expressions(a,out,b,pin),pin
    def link(a,out,pin):
        assert edit.connect_material_property(a,out,getattr(u.MaterialProperty,'MP_'+pin)),pin
    for i,name in enumerate(styles+['Shoes','Denim']):
        key='M_'+name
        mat=lib.load_asset(folder+'/'+key) if lib.does_asset_exist(folder+'/'+key) else tools.create_asset(key,folder,u.Material,u.MaterialFactoryNew())
        edit.delete_all_material_expressions(mat)
        props(mat,two_sided=True)
        if i<3:
            for suf,mode in [('D','DEFAULT'),('N','NORMALMAP'),('R','MASKS')]:
                asset=name+'_'+suf
                task=props(u.AssetImportTask(),automated=True,replace_existing=True,save=True,filename=str(src/(asset+'.png')),destination_path=folder)
                tools.import_asset_tasks([task])
                tex=lib.load_asset(folder+'/'+asset)
                props(tex,srgb=suf=='D',compression_settings=getattr(u.TextureCompressionSettings,'TC_'+mode))
                assert lib.save_loaded_asset(tex,False)
            base=folder+'/'+name+'_'
            link(sample(base+'R','MASKS',250),'R','ROUGHNESS')
            color=sample(base+'D','COLOR',-500)
        else:
            base='/Game/Rearline/RiderMaps/R1_'+('0_' if i==3 else '4_')
            link(sample(base+'M','MASKS',250),'G','ROUGHNESS')
            lum=node('DotProduct',-680,-500)
            connect(sample(base+'D','COLOR',-500),'RGB',lum,'A')
            connect(node('Constant3Vector',-930,-740,constant=u.LinearColor(.2126,.7152,.0722,1)),'',lum,'B')
            color=node('Multiply',-490,-500,const_b=5.0 if i==3 else 19.0)
            connect(lum,'',color,'A')
        link(sample(base+'N','NORMAL',0),'RGB','NORMAL')
        tint=node('Multiply',-235,-300)
        connect(color,'RGB' if i<3 else '',tint,'A')
        connect(node('VertexColor',-480,-190),'',tint,'B')
        link(tint,'','BASE_COLOR')
        edit.recompile_material(mat)
        assert lib.save_loaded_asset(mat,False)
    u.log_warning('TEXTILES_COMPLETE')
try:
    import unreal
except ImportError:
    bake()
else:
    build(unreal)
