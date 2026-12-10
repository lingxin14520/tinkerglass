@echo off
cd /d "%~dp0"
set ELECTRON_RUN_AS_NODE=
if exist "..\g3-console\node_modules\electron\dist\electron.exe" (
  start "" "..\g3-console\node_modules\electron\dist\electron.exe" "desktop\main.cjs"
) else (
  npx electron "desktop\main.cjs"
)
