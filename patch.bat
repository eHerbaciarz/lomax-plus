@echo off
rem Lomax Plus - instalator. Uruchom w folderze gry (obok LOMAX.EXE) albo podaj sciezke do gry.
set "GAME=%~1"
if "%GAME%"=="" set "GAME=%CD%"
where py >nul 2>nul && (py -3 "%~dp0patch.py" "%GAME%") || (python "%~dp0patch.py" "%GAME%")
pause
