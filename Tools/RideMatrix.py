"""Join the three native test reports and optional UE capture sets."""
from pathlib import Path
import csv
from html import escape

root=Path(__file__).resolve().parents[1]/'BuildLocal'
out=root/'RideAudit'
out.mkdir(exist_ok=True)
def read(name):
    with (root/(name+'.csv')).open(encoding='utf-8') as f:
        return list(csv.DictReader(f))

poses,changes,cases=map(read,['ContactAudit','PairCoverage','TrickCoverage'])
riders=['REARLINE','CJ','Street']
bikes=['S-01','YZ450F','MT-09 SP']
labels='1 2 3 4 5 6 K P← P→ 7 F G 8'.split()
shots=[0,1,2,3,4,5,6,7,12,8,9,10,16]
states='dragLeft dragRight left right both drive endo burnout wheelie rail momentum air landing'.split()
html="""<!doctype html><html lang="ru"><meta charset="utf-8"><title>Rearline / Контакты</title>
<style>body{background:#12171f;color:#e5edf8;font:16px system-ui;margin:4vw}table{border-collapse:collapse;font-variant-numeric:tabular-nums}th,td{padding:9px;border-bottom:1px solid #354354;white-space:nowrap}td{text-align:center;color:#8ee4bf}a{color:#8acbff}p{line-height:1.55;max-width:85ch}</style>
<h1>Rearline / Проверка контактов</h1>
<p>✓ — тест C++ прошёл. Подчёркнутые отметки открывают кадр UE. Кадр показывает один момент. Проверка чисел не исключает пересечений видимых мешей. Смена поз измерена при 60 Гц.</p>"""
for title,columns in [('Опоры и переходы',labels+['Переходы','Локоть, мм/кадр','Колено, мм/кадр']),('Сценарии',states)]:
    html+=f'<h2>{title}</h2><table><tr><th>Райдер / техника</th>'+''.join(f'<th>{x}</th>' for x in columns)+'</tr>'
    for i,name in enumerate(riders):
        for j,bike in enumerate(bikes):
            p=[x for x in poses if x['rider']==name and x['bike']==bike]
            t=[x for x in changes if x['rider']==str(i) and x['bike']==bike]
            d={x['case']:x['observed'] for x in cases if x['rider']==str(i) and x['bike']==bike}
            assert len(p)==13 and len({(x['from'],x['to']) for x in t})==132 and set(d)==set(states)
            html+=f'<tr><th>{name} / {bike}</th>'
            if columns==states:
                html+=''.join('<td>'+('✓' if d[key]=='1' else '×')+'</td>' for key in states)
            else:
                for x,k in zip(p,shots):
                    n=16*j+k if k<16 else 48+4*j+k-16
                    path=f'Rider{i}/Pose{n}.png'
                    ok=not int(x['automatic_release']) and all(float(x[m])<2 for m in ['maxGripError_mm','maxArmExtension_mm','maxLegExtension_mm','maxKneeError_mm','spineError_mm','maxFootDrift_mm'])
                    mark='✓' if ok else '×'
                    if (out/path).exists(): mark=f'<a href="{path}">{mark}</a>'
                    html+=f'<td title="{escape(x["stance"])}">{mark}</td>'
                html+=f'<td>{len(t)}</td>'
                for m in ['maxElbowStep_mm','maxKneeStep_mm']:
                    html+=f'<td>{max(float(x[m]) for x in t):.1f}</td>'
            html+='</tr>'
    html+='</table>'
html+='<p>Прыжок техники проверялся сбросом с высоты. Касание ладонью — достижение контакта за время попытки. В таблице отсутствуют отдельные режимы Superman, high chair и no-footer, которых нет в игре.</p>'
for file in sorted([*out.glob('*.csv'),*root.glob('*Coverage.csv'),root/'ContactAudit.csv',*out.glob('Rider*/Review.html')]):
    if file.exists():
        link=file.relative_to(root).as_posix()
        html+=f'<p><a href="../{link}">{link}</a></p>'
if (root/'Recovery.csv').exists():
    html+='<h2>Выход из касания и перекладка</h2><p>Пиковый крен после отпускания комбинации, крен при перекладке и угол между направлением скорости центра масс и продольной осью в плоскости дороги. Приведены максимумы по обоим направлениям в Sport.</p>'
    html+='<table><tr><th>Райдер / техника</th><th>После касания</th><th>Перекладка</th><th>Угол увода</th></tr>'
    rows=read('Recovery')
    for i,name in enumerate(riders):
        for j,bike in enumerate(bikes):
            pair=[r for r in rows if int(r['bike'])==j and int(r['rider'])==i]
            assert len(pair)==4
            html+=f'<tr><th>{name} / {bike}</th>'
            for mode,key in [('0','bank_deg'),('1','bank_deg'),('1','slip_deg')]:
                peak=max(float(r[key]) for r in pair if r['mode']==mode)
                html+=f'<td>{peak:.2f}°</td>'
            html+='</tr>'
    html+='</table><p><a href="../Recovery.csv">Подробные замеры CSV</a></p>'
if (out/'BeforeRider0').is_dir():
    html+='<h2>Сравнение кадров</h2><p>Слева предыдущая версия, справа текущая. Нажмите на кадр для просмотра в полном разрешении.</p>'
    for i,name in enumerate(riders):
        for j,bike in enumerate(bikes):
            html+=f'<details><summary style="cursor:pointer;padding:12px">{name} / {bike}</summary>'
            for n in [16*j,16*j+2,16*j+7,16*j+11,49+4*j,50+4*j,51+4*j]:
                html+='<div>'
                for prefix in ['Before','']:
                    link=f'{prefix}Rider{i}/Pose{n}.png'
                    if (out/link).exists():
                        html+=f'<a href="{link}"><img style="width:49%" loading="lazy" src="{link}" alt="{name} / {bike}"></a>'
                html+='</div>'
            html+='</details>'
(out/'index.html').write_text(html+'</html>',encoding='utf-8')
