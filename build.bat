@echo off
rem Builds with MSVC. Usage: build.bat  (writes the .exe files to bin\)
rem Works from any folder: it first changes to the folder where this .bat lives.
cd /d "%~dp0"

rem vcvars64.bat looks for vswhere.exe in PATH; without this it prints a bogus warning
set "PATH=%PATH%;C:\Program Files (x86)\Microsoft Visual Studio\Installer"
call "C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1

if not exist bin mkdir bin
rem /utf-8: the .cpp files are UTF-8 (without it, accented text is compiled wrong)
set FLAGS=/nologo /W4 /O2 /EHsc /std:c++17 /utf-8 /Fo"bin\\"

rem Console tools (diagnostics)
cl %FLAGS% /Fe"bin\list_devices.exe" src\list_devices.cpp || exit /b 1
cl %FLAGS% /Fe"bin\audio_state.exe"  src\audio_state.cpp src\audio.cpp src\sessions.cpp || exit /b 1

rem Tray app: resources (icon + manifest) and /SUBSYSTEM:WINDOWS (no console, uses wWinMain).
rem /MANIFEST:NO because the manifest is already embedded through the resources.
rc /nologo /fo bin\app.res res\app.rc || exit /b 1
cl %FLAGS% /Fe"bin\sound_admin.exe" src\tray.cpp src\audio.cpp src\sessions.cpp src\settings.cpp src\strings.cpp bin\app.res ^
   /link /SUBSYSTEM:WINDOWS /MANIFEST:NO || exit /b 1

echo.
echo Done: bin\list_devices.exe, bin\audio_state.exe and bin\sound_admin.exe
