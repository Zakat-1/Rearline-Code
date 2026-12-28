@echo off
setlocal
cd /d "%~dp0"
for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%i"
if not defined VS if exist "%ProgramFiles%\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" set "VS=%ProgramFiles%\Microsoft Visual Studio\18\Community"
if not defined VS (echo Missing Visual Studio Desktop C++ tools. & exit /b 1)
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
if not exist BuildLocal mkdir BuildLocal
set "FLAGS=/nologo /std:c++20 /utf-8 /EHsc /permissive- /W4 /O2 /MT /MP /DNOMINMAX /I Source\Rearline\Public /FoBuildLocal\\"
set "CORE=Source\Rearline\Private\Ride.cpp"
if /I "%1"=="desktop" goto desktop
cl %FLAGS% %CORE% Tests\RideTests.cpp /Fe:BuildLocal\RideTests.exe || exit /b 1
BuildLocal\RideTests.exe || exit /b 1
cl %FLAGS% %CORE% Source\Rearline\Private\Scene.cpp Tests\WorkshopTests.cpp /Fe:BuildLocal\WorkshopTests.exe || exit /b 1
BuildLocal\WorkshopTests.exe || exit /b 1
if /I "%1"=="test" (
  for %%T in (ContactAudit PairCoverage TrickCoverage Recovery) do (
    cl %FLAGS% Tests\%%T.cpp BuildLocal\Ride.obj BuildLocal\Scene.obj /Fe:BuildLocal\%%T.exe || exit /b 1
    BuildLocal\%%T.exe > BuildLocal\%%T.csv || exit /b 1
  )
  exit /b 0
)
:desktop
cl %FLAGS% /DUNICODE /D_UNICODE %CORE% Source\Rearline\Private\Scene.cpp Desktop\Main.cpp Desktop\Renderer.cpp /Fe:Rearline.exe /link /subsystem:windows user32.lib gdi32.lib ole32.lib d3d11.lib d3dcompiler.lib d2d1.lib dwrite.lib windowscodecs.lib xinput9_1_0.lib || exit /b 1
