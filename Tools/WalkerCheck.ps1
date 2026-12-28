$ErrorActionPreference='Stop'
$Root=Split-Path -Parent $PSScriptRoot
$Game=Join-Path $Root 'Releases\Windows\Rearline'
$Dir=Join-Path $Root 'BuildLocal'
New-Item -ItemType Directory -Force -Path $Dir|Out-Null
$Start=Get-Date
$Process=Start-Process -FilePath "$Game\Binaries\Win64\Rearline.exe" -WorkingDirectory "$Game\Binaries\Win64" -WindowStyle Hidden -ArgumentList '/Game/Rearline/RL_Daylight -WalkReview -sm5 -NoSound -benchmark -benchmarkseconds=25 -fps=60 -RenderOffScreen -NoLoadingScreen -NoAnalytics -unattended -NoCrashDialog -nosplash -windowed -ResX=960 -ResY=540 -ForceRes -NoVSync' -Wait -PassThru
if($Process.ExitCode){throw 'Walker review failed'}
$Log=Join-Path $Dir 'WalkerReview.log'
Copy-Item "$Game\Saved\Logs\Rearline.log" $Log
$Shots=@(Get-ChildItem "$Game\Saved\Screenshots\Windows" -Filter 'ScreenShot*.png'|Where-Object LastWriteTime -ge $Start|Sort-Object LastWriteTime,Name)
if($Shots.Count -ne 27){throw "Unexpected frame count $($Shots.Count)"}
for($I=0;$I -lt 27;$I++){Copy-Item $Shots[$I].FullName "$Dir\Walk$I.png"}
if(Select-String $Log -Pattern 'RIDER_LOAD_FAILED|Fatal error|Ensure condition failed|Accessed None' -Quiet){throw 'See WalkerReview.log'}
foreach($Rider in 0..2){
    $Frames=@(Select-String $Log -Pattern "BODY_QA rider=$Rider .*weight=1.00 ")
    if($Frames.Count -ne 419){throw "Incomplete pose transfer on rider $Rider"}
    foreach($State in 'air=1','crouch=1.00'){
        if(!($Frames -match $State)){throw "Missing $State"}
    }
    foreach($Joint in 'hip','head','elbow','foot'){
        $Values=@($Frames[60..190]|ForEach-Object {if($_.Line -match "$Joint=([-0-9.]+)"){$Matches[1]}}|Sort-Object -Unique)
        if($Values.Count -lt 15){throw "Frozen $Joint on rider $Rider"}
    }
}
Write-Output 'Verified full-body pose updates on all three riders'
