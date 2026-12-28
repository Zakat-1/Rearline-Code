"""UE Editor Python. Read-only asset registry and mesh inventory."""
import unreal as u
from pathlib import Path
import csv
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
registry=u.AssetRegistryHelpers.get_asset_registry()
registry.search_all_assets(True)
assets=registry.get_assets_by_path('/Game',recursive=True)
rows=[]
for a in assets:
    path=str(a.package_name)
    kind=str(a.asset_class_path.asset_name)
    skeleton=''
    sockets=''
    if kind in ('SkeletalMesh','AnimBlueprint','StaticMesh'):
        obj=a.get_asset()
        if obj:
          try:
            if kind!='StaticMesh':
                sk=obj.get_editor_property('skeleton' if kind=='SkeletalMesh' else 'target_skeleton')
                if sk:skeleton=sk.get_path_name()
            if kind=='StaticMesh':
                c=u.StaticMeshComponent()
                c.set_static_mesh(obj)
                sockets='|'.join(map(str,c.get_all_socket_names()))
                if path.endswith(('_Chassis','_Steering')) and ('/Finish/' in path or '/Yamaha/' in path):
                    import struct
                    with (root/'BuildLocal'/(str(a.asset_name)+'.tri')).open('wb') as f:
                        for i in range(obj.get_num_sections(0)):
                            v,t,*_=u.ProceduralMeshLibrary.get_section_from_static_mesh(obj,0,i)
                            f.write(struct.pack('<III',i,len(v),len(t)))
                            f.write(b''.join(struct.pack('<fff',p.x*.01,p.y*.01,p.z*.01) for p in v))
                            f.write(struct.pack('<%dI'%len(t),*t))
          except Exception as e:
            u.log_warning('INVENTORY_SKIPPED '+path+' '+str(e))
    rows.append((kind,path,skeleton,sockets))
out=root/'BuildLocal/Registry.csv'
with out.open('w',encoding='utf-8',newline='') as f:
    csv.writer(f).writerows(sorted(rows))
u.log_warning('REGISTRY_EXPORT '+str(len(rows)))
