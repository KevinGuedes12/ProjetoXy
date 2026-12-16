@echo off
setlocal
cd /d "%~dp0"
if not exist ".tools\godot\Godot_v4.8-stable_win64.exe" goto missing
if not exist "game\.godot\extension_list.cfg" goto missing
start "Projeto XY" ".tools\godot\Godot_v4.8-stable_win64.exe" --path "%CD%\game"
exit /b 0
:missing
echo Execute Preparar-Dev.cmd primeiro.
pause
exit /b 1
