@echo off
setlocal
cd /d "%~dp0"
if not defined VSCMD_VER (
 for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do call "%%i\VC\Auxiliary\Build\vcvars64.bat" >nul
)
if not exist "..\bin" mkdir "..\bin"
rc.exe /nologo /fo ..\bin\naiwa.res naiwa.rc || exit /b 1
set FLAGS=/nologo /EHsc /std:c++17 /utf-8 /O2 /MT /W3 /DNOMINMAX
cl.exe %FLAGS% %1 main.cpp ..\bin\naiwa.res /Fo:..\bin\main.obj /Fe:..\bin\Naiwa.exe /link /manifest:no /subsystem:windows user32.lib gdi32.lib d3d11.lib dxgi.lib d3dcompiler.lib winmm.lib || exit /b 1
