@echo off
rem Map editor with buildings, roads and goals. SETUP.bat has to be run once before.
cd /d "%~dp0"
if not exist "bin\edytor_plus.exe" (echo Run SETUP.bat first.& pause & exit /b 1)
start "" "bin\edytor_plus.exe"
