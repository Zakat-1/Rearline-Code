"""Write a local inventory and matched in-engine comparison without copying assets."""
from pathlib import Path
import csv,html,re,struct

root=Path(__file__).resolve().parents[1]
out=root/'BuildLocal'
out.mkdir(exist_ok=True)
source=(root/'Source/Rearline/Private/RearlineCockpit.cpp').read_text('utf-8-sig')
items=[re.findall(r'TEXT\("([^"]*)"\)',line) for line in source.splitlines() if line.startswith('{TEXT(')]
items=items[next(i for i,row in enumerate(items) if row==['Rearline','CJ','Street']):][:7]
assert list(map(len,items))==[3,5,12,9,13,5,6]
names=['Райдер','Верх','Палитра','Брюки','Обувь','Голова','Принты']
rows=[]
for p in sorted((root/'Content').rglob('*')):
    if not p.is_file():continue
    key=p.relative_to(root).as_posix()
    state='Вне прохода'
    tris=''
    if p.suffix in ('.cut','.rig'):
        with p.open('rb') as f:
            tag,a,b=struct.unpack('<4sII',f.read(12))
        if tag==b'CUT1':tris=b
        if tag==b'RUV2':tris=b//3
        state='Исходник'
        if p.stem.startswith(('Box','Heavy','Track','Stripe')):state='Посадка, воротник, симуляция'
        if p.stem.endswith('Near'):state='Крупный план, частично'
        if p.stem in ('West','Alpine','Circuit'):state='Комплект брюк и обуви'
    if '/Textiles/' in key:
        state='Базовая ткань'
        if p.stem.endswith(('Boot','Twill')) or p.stem.startswith(('M_Detail','Dermis')):state='Новый материал или карта'
    if '/Walkers/' in key or '/RiderMaps/' in key or p.stem in ('BP_Rider','ABP_RearlineWalker') or p.stem.startswith(('M_RL_U_','SM_S01_R_')):
        state='Исходный ассет, требует отдельного прохода'
    rows.append((key,p.stat().st_size,tris,state))
with (out/'RiderInventory.csv').open('w',encoding='utf-8-sig',newline='') as f:
    w=csv.writer(f,delimiter=';')
    w.writerow(['Путь','Байт','Треугольники CUT или RUV2','Статус'])
    w.writerows(rows)
page=['''<!doctype html><meta charset="utf-8"><title>Rearline / Контроль посадки</title>
<style>body{background:#121418;color:#e3e5e9;font:16px/1.6 system-ui;margin:4vw}main{max-width:1800px;margin:auto}article{display:grid;grid-template-columns:repeat(2,1fr);gap:12px}img{width:100%;display:block}a,small{color:#a5d7ee}h2{border-top:1px solid #444;padding-top:1em}p{max-width:85ch}b{color:#ffc480}</style>
<main><small>REARLINE  /  WIN64  /  SM5</small><h1>Проверка посадки и материалов</h1>
<p>Слева промежуточный вариант после первого изменения обуви и воротников. Справа повторный запуск с теми же параметрами камеры, сцены и комплекта. Нажмите на кадр для просмотра в полном разрешении.</p>
<a href="RiderInventory.csv">Реестр Content</a>''']
for before,after,caption in [('LongTee','Pose61','Примерочная'),('LongRide','Fit3','Скутер')]:
    if not (out/f'BeforeRiderPass/{before}.png').exists():continue
    page.append(f'<h2>CJ / Box · {caption}</h2><article>')
    for label,path in [('Прежняя длина',f'BeforeRiderPass/{before}.png'),('Новая посадка',f'{after}.png')]:
        page.append(f'<div><b>{label}</b><a href="{path}"><img src="{path}" alt="{caption}"></a></div>')
    page.append('</article>')
for i,rider in enumerate(items[0]):
    for j,bike in enumerate(['S-01','YZ450F','MT-09 SP']):
        k=i*3+j
        page.append(f'<h2>{rider} / {bike}</h2><article>')
        for label,folder in [('До','BeforeRiderPass/'),('После','')]:
            path=folder+f'Fit{k}.png'
            assert (out/path).exists()
            page.append(f'<div><b>{label}</b><a href="{path}"><img loading="lazy" src="{path}" alt="{rider} {bike}"></a></div>')
        page.append('</article>')
page.append('<h2>Позиции гардероба по игровым ID</h2>')
for name,options in zip(names,items):
    page.append('<p><b>'+name+'</b><br>'+' · '.join(f'{i} {html.escape(v)}' for i,v in enumerate(options))+'</p>')
page.append('''<h2>Границы проверки</h2>
<p>Контроль загрузки сочетаний не измеряет проникновение треугольников. Не проверены все сочетания цветов, головных уборов и принтов при разных условиях освещения. Открыты доработка глаз, ногтей, волос, аксессуаров и дальних LOD. Реестр строится по файлам на диске, без разбора вложенных объектов пакетов UE.</p></main>''')
(out/'FitCompare.html').write_text('\n'.join(page),encoding='utf8')
print(len(rows),'files,',sum(map(len,items)),'menu entries')
