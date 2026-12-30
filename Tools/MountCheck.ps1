$ErrorActionPreference='Stop'
$Root=Split-Path -Parent $PSScriptRoot
$Saved=Join-Path $Root 'Releases\Windows\Rearline\Saved'
$Dir=Join-Path $Root 'BuildLocal'
New-Item -Path $Dir -ItemType Directory -Force | Out-Null
$Start=Get-Date
$Bin=Join-Path $Root 'Releases\Windows\Rearline\Binaries\Win64'
$Process=Start-Process -FilePath "$Bin\Rearline.exe" -WorkingDirectory $Bin -WindowStyle Hidden -ArgumentList '/Game/Rearline/RL_Daylight -dx12 -sm6 -windowed -ResX=1920 -ResY=1080 -nosplash -NoAnalytics -RenderOffScreen -NoLoadingScreen -NoSound -benchmark -benchmarkseconds=42 -fps=60 -unattended -NoCrashDialog -NoVSync -MountReview' -Wait -PassThru
if($Process.ExitCode){throw 'Daylight launch failed'}
$Log=Join-Path $Dir 'MountReview.log'
if((Get-Item "$Saved\Logs\Rearline.log").LastWriteTime -lt $Start){throw 'Stale log'}
Copy-Item "$Saved\Logs\Rearline.log" $Log
if(Select-String -Path $Log -Pattern 'Fatal error|Ensure condition failed|RIDER_LOAD_FAILED|MOUNT_INCOMPLETE|Accessed None' -Quiet){throw 'See MountReview.log'}
foreach($Rider in 0..2){
    foreach($Bike in 0..2){
        foreach($Out in 0,1){
            if(@(Select-String -Path $Log -Pattern "MOUNT_QA bike=$Bike rider=$Rider out=$Out ").Count -ne 3){
                throw "Missing samples for bike $Bike rider $Rider out $Out"
            }
        }
    }
}
$Shots=@(Get-ChildItem "$Saved\Screenshots\Windows" -Filter 'ScreenShot*.png'|Where-Object LastWriteTime -ge $Start|Sort-Object LastWriteTime,Name)
if($Shots.Count -ne 54){throw "Unexpected frame count $($Shots.Count)"}
for($I=0;$I -lt 54;$I++){Copy-Item -LiteralPath $Shots[$I].FullName -Destination "$Dir\Mount$I.png"}
Write-Output 'Daylight mount and dismount captured for all nine rider/bike combinations'
