@echo off
setlocal
set "edge=%ProgramFiles(x86)%\Microsoft\Edge\Application\msedge.exe"
if exist "%edge%" (
  start "" "%edge%" "%~dp0web\index.html"
) else (
  start "" "%~dp0web\index.html"
)
