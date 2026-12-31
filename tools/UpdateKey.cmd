@echo off
setlocal
set "PSModulePath="
title ctSpaces release key
echo.
echo   ctSpaces release key
echo.
echo   1  Save a recovery file before changing PCs
echo   2  Verify a recovery file
echo   3  Restore on a new PC
echo   4  Check this PC can approve updates
echo   5  Exit
echo.
echo   This tool needs PowerShell 7.2 or newer.
echo   The recovery file is ctSpaces-release-key.p8 in the project folder.
echo   Keep the file and its passphrase separate. Never send either to users.
echo.
"%SystemRoot%\System32\choice.exe" /C 12345 /N /M "Choose a number from 1 through 5 "
if errorlevel 5 exit /b 0
if errorlevel 4 goto check
if errorlevel 3 goto restore
if errorlevel 2 goto verify
if errorlevel 1 goto save
exit /b 1
:save
"%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe" -NoLogo -NoProfile -File "%~dp0Start-UpdateKey.ps1" -Mode ExportForMove
goto done
:verify
"%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe" -NoLogo -NoProfile -File "%~dp0Start-UpdateKey.ps1" -Mode VerifyMove
goto done
:restore
"%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe" -NoLogo -NoProfile -File "%~dp0Start-UpdateKey.ps1" -Mode ImportForMove
goto done
:check
"%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe" -NoLogo -NoProfile -File "%~dp0Start-UpdateKey.ps1" -Mode CheckKey
:done
set "result=%errorlevel%"
echo.
if not "%result%"=="0" echo The operation did not complete. Keep the current PC and key.
pause
exit /b %result%
