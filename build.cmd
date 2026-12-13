@echo off
setlocal
set "PATH=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer;%PATH%"
cd /d "%~dp0"
set "VSROOT="
for /f "delims=" %%i in ('vswhere.exe -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath') do set "VSROOT=%%i"
if not defined VSROOT (echo Install the Visual Studio C++ desktop tools. & exit /b 1)
call "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
if not exist obj mkdir obj
set flags=/nologo /EHsc /std:c++17 /O2 /W3 /utf-8 /DUNICODE /D_UNICODE /DNOMINMAX /Foobj\
cl %flags% Porthex.cpp /link /SUBSYSTEM:WINDOWS user32.lib gdi32.lib ole32.lib shell32.lib windowscodecs.lib d2d1.lib d3d11.lib dcomp.lib dwrite.lib iphlpapi.lib uuid.lib advapi32.lib || exit /b 1
