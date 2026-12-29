@echo off
rem Makes the pictures of the mods and the map editor from the files of your own game. Changes no file of the game.
cd /d "%~dp0"
where python >nul 2>nul || (echo Python 3.9 or newer is needed: https://www.python.org/downloads/ - tick "Add python.exe to PATH".& pause & exit /b 1)
python -c "import numpy, PIL" 2>nul || python -m pip install --user numpy pillow || (echo numpy and pillow could not be installed.& pause & exit /b 1)
python "bin\s2mods_setup\setup.py" "%CD%"
pause
