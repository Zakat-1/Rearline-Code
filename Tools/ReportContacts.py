"""Generate a local index. No personal files or paths in the output."""
from pathlib import Path
import csv, hashlib, re
out=Path('BuildLocal/RideAudit')
out.mkdir(exist_ok=True)
registry={r[1]:r for r in csv.reader(open('BuildLocal/Registry.csv',encoding='utf8'))}
def write(name,rows):
    with (out/name).open('w',encoding='utf-8-sig',newline='') as f:csv.writer(f).writerows(rows)
inventory=[['file','type','skeleton','sockets','bytes','sha256']]
symbols=[['file','line','match']]
for root in ('Content','Source'):
    for path in sorted(Path(root).rglob('*')):
        if not path.is_file():continue
        data=path.read_bytes()
        key='/Game/'+path.relative_to(root).with_suffix('').as_posix()
        kind,_,sk,sockets=registry.get(key,[path.suffix,'','',''])
        inventory.append([path.as_posix(),kind,sk,sockets,len(data),hashlib.sha256(data).hexdigest()])
        if root=='Source':
            for i,line in enumerate(data.decode('utf-8-sig').splitlines(),1):
                if re.search(r'Stance::|[Hh]ip|[Pp]osture|[Ss]houlder|[Rr]ider|[Ff]oot|[Aa]nkle|[Kk]nee|[Ee]lbow|[Ww]rist|[Gg]rip|[Ww]alker|[Cc]ontact|[Ll]oad|[Ss]lip|[Pp]alm|[Ss]uspension|[Ww]heel|[Bb]arEnd|[Ss]toppie|[Bb]urnout|[Aa]irborne|[Pp]itch|[Ll]ean|[Cc]ircle|[Ww]eave|[Ss]keletal|[Aa]nimInstance|[Pp]reset',line):
                    symbols.append([path.as_posix(),i,line.strip()])
write('inventory.csv',inventory)
write('code.csv',symbols)
write('registry.csv',[['type','package','skeleton','sockets'],*registry.values()])
print(len(inventory)-1,'files',len(registry),'packages',len(symbols)-1,'reference lines')
print([r[:2] for r in inventory if r[1] in ('.uasset','.umap')][:6])
