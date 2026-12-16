@echo off
setlocal
cd /d "%~dp0"
powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%~dp0packaging\Prepare-Dev.ps1"
if errorlevel 1 (
  echo Nao foi possivel concluir. Veja a mensagem acima.
  pause
  exit /b 1
)
echo Pronto. Para jogar, execute Abrir-Dev.cmd.
pause
