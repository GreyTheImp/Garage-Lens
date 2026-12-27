@echo off
rem Rows, files and timing of the photos of your own cars, outside the game.
cd /d "%~dp0"
if not defined VSCMD_VER call "%ProgramFiles(x86)%\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
if not exist ..\..\build\own mkdir ..\..\build\own
cl /nologo /utf-8 /O2 /std:c++20 /EHsc /MT /DNOMINMAX /DWIN32_LEAN_AND_MEAN /D_CRT_SECURE_NO_WARNINGS /DUNICODE /D_UNICODE /I..\..\source /Fo..\..\build\own\ real_test.cpp ..\..\source\real\host.cpp /Fe:..\..\build\OwnCarsCheck.exe user32.lib gdiplus.lib ole32.lib || exit /b 1
..\..\build\OwnCarsCheck.exe
