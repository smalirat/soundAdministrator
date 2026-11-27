@echo off
rem Builds the app and then the installer. Usage: build_installer.bat
rem Output: dist\soundAdministrator-setup-<version>.exe
rem Requires Inno Setup 6 (winget install JRSoftware.InnoSetup). Set ISCC to override its path.
cd /d "%~dp0"

call "%~dp0build.bat" || exit /b 1

if not defined ISCC set "ISCC=%LOCALAPPDATA%\Programs\Inno Setup 6\ISCC.exe"
if not exist "%ISCC%" set "ISCC=%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe"
if not exist "%ISCC%" (
    echo Inno Setup not found. Install it with: winget install JRSoftware.InnoSetup
    exit /b 1
)

"%ISCC%" /Q installer\soundAdministrator.iss || exit /b 1
echo.
echo Installer ready in dist\
