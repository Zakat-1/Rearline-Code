$ErrorActionPreference='Stop'
$Root=Split-Path -Parent $PSScriptRoot
$Base=Join-Path $Root 'Releases\Windows\Rearline'
$App=Join-Path $Base 'Binaries\Win64\Rearline.exe'
$Start=Get-Date
$Run=Start-Process -FilePath $App -WorkingDirectory (Split-Path $App -Parent) -WindowStyle Hidden -ArgumentList "-FitReview -sm5 -NoSound -benchmark -benchmarkseconds=5 -fps=60 -RenderOffScreen -NoLoadingScreen -NoAnalytics -unattended -NoCrashDialog -nosplash -windowed -ResX=1600 -ResY=900 -ForceRes -NoVSync" -Wait -PassThru
if($Run.ExitCode){throw 'Fit review failed'}
$Log=Join-Path $Root 'BuildLocal\FitCheck.log'
Copy-Item "$Base\Saved\Logs\Rearline.log" $Log
if(Select-String -Path $Log -Pattern 'STATURE_FAILED|GARMENT_LOAD_FAILED|Fatal error|Ensure condition failed|Failed to load .*Textiles' -Quiet){throw 'Inspect FitCheck.log'}
$Shots=@(Get-ChildItem "$Base\Saved\Screenshots\Windows" -Filter 'ScreenShot*.png'|Where-Object LastWriteTime -ge $Start|Sort-Object LastWriteTime)
if($Shots.Count -ne 9){throw "Unexpected frame count $($Shots.Count)"}
foreach($Id in 0..2){
    foreach($Bike in 0..2){
        $Index=$Id*3+$Bike
        if(!(Select-String -Path $Log -Pattern "STATURE rider=$Id bike=$Bike case=$Index " -Quiet)){throw "Missing fit $Index"}
        Copy-Item -LiteralPath $Shots[$Index].FullName -Destination "$Root\BuildLocal\Fit$Index.png"
    }
}
Write-Output 'All 9 rider/vehicle pairs captured at 1600x900'
