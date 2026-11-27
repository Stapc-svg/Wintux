@echo off
rem Build Wintux.exe with Visual Studio 2022 (Desktop C++ workload). Run from a "x64 Native Tools" prompt or plain cmd.
setlocal
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%i"
if not defined VS (echo Visual Studio 2022 with C++ not found & exit /b 1)
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul
rc /nologo /fo src\wintux.res src\wintux.rc
cl /nologo /EHsc /O2 /std:c++17 /utf-8 /DUNICODE /D_UNICODE src\wintux.cpp src\wintux.res /Fe:Wintux.exe /link /SUBSYSTEM:WINDOWS gdiplus.lib ole32.lib shell32.lib uuid.lib dwmapi.lib powrprof.lib user32.lib gdi32.lib advapi32.lib comdlg32.lib winmm.lib psapi.lib iphlpapi.lib wlanapi.lib
del wintux.obj 2>nul
