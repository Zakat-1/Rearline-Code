param([switch]$FromCapture,[switch]$Cast,[switch]$Drag,[ValidateRange(-1,2)][int]$MatrixRider=-1)
$CastArg=if($Cast){"-CastReview"}elseif($Drag){"-DragReview"}else{""}
if($MatrixRider -ge 0){$CastArg="-CastReview -MatrixRider=$MatrixRider"}
$ErrorActionPreference='Stop'
$Root=Split-Path -Parent $PSScriptRoot
$Dir=Join-Path $Root 'BuildLocal'
$Log=Join-Path $Dir 'Outfits.log'
if(!$FromCapture){
    $Base=Join-Path $Root 'Releases\Windows\Rearline'
    $App=Join-Path $Base 'Binaries\Win64\Rearline.exe'
    $Start=Get-Date
    $Process=Start-Process -FilePath $App -WorkingDirectory (Split-Path $App -Parent) -WindowStyle Hidden -ArgumentList "-WorkshopReview $CastArg -sm5 -NoSound -benchmark -benchmarkseconds=20 -fps=60 -RenderOffScreen -NoLoadingScreen -NoAnalytics -unattended -NoCrashDialog -nosplash -windowed -ResX=960 -ResY=540 -ForceRes -NoVSync" -Wait -PassThru
    if($Process.ExitCode){throw 'Workshop review failed'}
    Copy-Item "$Base\Saved\Logs\Rearline.log" $Log
    $Shots=@(Get-ChildItem "$Base\Saved\Screenshots\Windows" -Filter 'ScreenShot*.png'|Where-Object LastWriteTime -ge $Start|Sort-Object LastWriteTime)
    if($Shots.Count -ne 69){throw "Unexpected frame count $($Shots.Count)"}
    for($I=0;$I -lt 69;$I++){Copy-Item -LiteralPath $Shots[$I].FullName -Destination "$Dir\Pose$I.png"}
}
if(Select-String -Path $Log -Pattern 'OUTFIT_SAVE_FAILED|GARMENT_LOAD_FAILED|Cannot read wardrobe geometry' -Quiet){throw "Wardrobe asset or storage failure"}
if(Select-String -Path $Log -Pattern 'STATURE_FAILED' -Quiet){throw "Spine length outside tolerance"}
if(@(Select-String -Path $Log -Pattern 'STATURE rider=').Count -ne 12){throw "Missing stature measurements"}
foreach($Item in 'Heavy','Box','Track','HeavyCJ','BoxCJ','TrackCJ','HeavyStreet','BoxStreet','TrackStreet','Stripe','StripeCJ','StripeStreet','Circuit','West','Alpine','CJNear','StreetNear','rim','glass','Dye'){
    $Asset="Content/Riders/$Item.cut"
    $Source=Get-FileHash (Join-Path $Root $Asset)
    $Installed=Get-FileHash (Join-Path $Root "Releases/Windows/Rearline/$Asset")
    if($Source.Hash -ne $Installed.Hash){throw "Stale wardrobe asset $Item"}
}
if(@(Select-String -Path $Log -Pattern 'WALKER_QA rider=[012] visible=1 mannequin=0 anim=ABP_RearlineWalker_C').Count -ne 3){
    throw 'Expected three visible riders driven by the hidden walker animation'
}
foreach($Id in 0..2){
    foreach($Walk in 0,1){
        if(!(Select-String -Path $Log -Pattern "WEAR_TEST id=$Id walk=$Walk sections=[1-9]" -Quiet)){throw "Rider outfit $Id / $Walk"}
    }
    if(!(Select-String -Path $Log -Pattern "CLOSET_QA rider=$Id meshes=[1-9]" -Quiet)){throw "Closet $Id"}
    if($Cast -and !(Select-String -Path $Log -Pattern "WALKER_QA rider=$Id visible=1" -Quiet)){throw "Missing on-foot rider $Id"}
    if($Cast -and !(Select-String -Path $Log -Pattern "RIDER_SELECTED id=$Id" -Quiet)){throw "Missing rider $Id"}
    foreach($Case in 17,18){
        if(!(Select-String -Path $Log -Pattern "TOUCH model=$Id case=$Case load=[1-9]" -Quiet)){throw "No palm contact for model $Id case $Case"}
    }
    if(!(Select-String -Path $Log -Pattern "TOUCH model=$Id case=19 load=0.000 weave=(0\.9[0-9]|1\.00)" -Quiet)){throw "Missing weave on model $Id"}
    if(!(Select-String -Path $Log -Pattern "VINYL_QA bike=$Id verified=1 placed=1" -Quiet)){throw "Vinyl projection $Id"}
    if(!(Select-String -Path $Log -Pattern "PRESET_TEST bike=$Id valid=1 camera=5" -Quiet)){throw "Preset/camera $Id"}
    if(!(Select-String -Path $Log -Pattern "FINISH bike=$Id .*rail=0 mask=1fdf" -Quiet)){throw "Missing paint group $Id"}
}
if(Select-String -Path $Log -Pattern 'RIDER_LOAD_FAILED|Fatal error|Ensure condition failed|WORKSHOT .*crashed=1' -Quiet){throw 'See Outfits.log'}
$Labels='1 · Сидя','2 · На подножках','3 · На сиденье','4 · Одно колено','5 · Два колена','6 · На корточках','K · Перепрыжки','P · Левый круг, правая стопа на левом упоре','7 · Боком','F · Стопа на бугеле','G · Сиденье и бугель','3 · Стойка на сиденье в вилли','P · Правый круг, левая стопа на правом упоре','L · Ходьба, бег и прыжок','Гараж · Покраска и пресеты','Вилли · На YZ контакт крыла','8 · Левое колено на седле, голень вправо','Левая перчатка','Правая перчатка','8 · Перекладка вправо'
if($Drag){foreach($I in 0..5){$Labels[$I]="Касание рукой · $($I*20)%"}}
$Models='S-01','YZ450F','MT-09 SP'
$Html=@'
<!doctype html><html lang="ru"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1"><title>Rearline • 0.4.0</title>
<style>body{background:#10141b;color:#f8fafc;font:16px system-ui;margin:4vw}header{color:#5addfb;letter-spacing:3px}h1{font-size:clamp(28px,4vw,64px);margin:10px 0}article{display:grid;grid-template-columns:repeat(3,1fr);gap:12px}figure{margin:0}img{width:100%;border-radius:8px}h2{font-size:20px;margin-top:3rem}figcaption,p{color:#afbdcc}audio{width:min(90%,540px)}@media(max-width:780px){article{grid-template-columns:1fr}}</style>
<header>REARLINE &nbsp; / &nbsp; 0.4.0</header><h1>Проверка посадки</h1>
<p>Кадры из игры в SM5. Нажми на кадр для просмотра в исходном размере. Стойка для круга показана в покое. В строке пешего режима слева направо показаны ходьба, бег и прыжок.</p>
<p>Запись игрового звука при бернауте. Сначала S-01, затем YZ450F и MT-09 SP.</p>
<audio controls src="../Previews/DriveMix.wav"></audio>
'@
foreach($K in 0..19){
    $Html+="<h2>$($Labels[$K])</h2><article>"
    foreach($Id in 0..2){
        $N=if($K -lt 16){16*$Id+$K}else{48+4*$Id+$K-16}
        if(!(Select-String -Path $Log -Pattern "WORKSHOT $N model=$Id stance=$K crashed=0" -Quiet)){throw "Missing shot $N"}
        if(!(Test-Path "$Dir\Pose$N.png")){throw "Missing PNG $N"}
        $Html+="<figure><a href='Pose$N.png'><img loading='lazy' src='Pose$N.png' alt='$($Models[$Id])'></a><figcaption>$($Models[$Id])</figcaption></figure>"
    }
    $Html+='</article>'
}
Set-Content -LiteralPath "$Dir\Review.html" -Value ($Html+'</html>') -Encoding UTF8
Write-Output '69 shots, 3 outfits on foot and mounted, 3 vinyl projections, 3 presets, 3 camera restores verified'
