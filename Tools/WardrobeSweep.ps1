$ErrorActionPreference='Stop'
$Root=Split-Path -Parent $PSScriptRoot
$Game=Join-Path $Root 'Releases\Windows\Rearline'
$Bin=Join-Path $Game 'Binaries\Win64'
$Run=Start-Process -FilePath "$Bin\Rearline.exe" -WorkingDirectory $Bin -WindowStyle Hidden -ArgumentList '-WardrobeSweep -sm5 -NoSound -benchmark -benchmarkseconds=40 -fps=60 -RenderOffScreen -NoLoadingScreen -NoAnalytics -unattended -NoCrashDialog -nosplash -windowed -ResX=960 -ResY=540 -ForceRes -NoVSync' -Wait -PassThru
$Log=Join-Path $Root 'BuildLocal\WardrobeSweep.log'
Copy-Item "$Game\Saved\Logs\Rearline.log" $Log
if($Run.ExitCode -or !(Select-String -Path $Log -Pattern 'WARDROBE_DONE 1755' -Quiet) -or
    (Select-String -Path $Log -Pattern 'WARDROBE_BAD|GARMENT_LOAD_FAILED|Fatal error|Ensure condition failed|Failed to load .*Textiles' -Quiet)){
    throw 'Wardrobe sweep failed. Inspect BuildLocal/WardrobeSweep.log'
}
Write-Output 'All 1755 rider x top x pants x shoe section checks passed'
