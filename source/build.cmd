@echo off
setlocal
cd /d "%~dp0"
if not defined VSCMD_VER call "%ProgramFiles(x86)%\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
set phone=real\real.cpp real\host.cpp screen.cpp minhook\src\buffer.c minhook\src\hook.c minhook\src\trampoline.c minhook\src\hde\hde64.c
set common=/nologo /D_CRT_SECURE_NO_WARNINGS /utf-8 /O2 /std:c++20 /EHsc /MT /DNOMINMAX /DWIN32_LEAN_AND_MEAN /I. /D_SILENCE_CXX17_CODECVT_HEADER_DEPRECATION_WARNING /DUNICODE /D_UNICODE user32.lib gdi32.lib gdiplus.lib ole32.lib
if "%1"=="hud" (
 if not exist ..\build mkdir ..\build
 cl %common% ..\tests\hud.cpp %phone% near_hook.cpp hook_memory.cpp thread_suspend.cpp /Fe:..\build\HudCheck.exe
) else if "%1"=="test" (
 cl %common% test.cpp /Fe:GarageLensCheck.exe
) else (
 cl %common% /LD plugin.cpp %phone% near_hook.cpp hook_memory.cpp thread_suspend.cpp /link /OUT:..\plugins\GarageLens.asi /IMPLIB:GarageLens.lib /INCREMENTAL:NO
)
exit /b %errorlevel%
