@echo off
setlocal
cd /d "%~dp0"
set "NODE=%USERPROFILE%\.cache\codex-runtimes\codex-primary-runtime\dependencies\node\bin\node.exe"
if not exist "%NODE%" set "NODE=node"
if not exist "node_modules\mqtt" (
 echo Run pnpm install --frozen-lockfile first.
 pause
 exit /b 1
)
"%NODE%" -e "fetch('http://127.0.0.1:8787/state?src=live').then(r=>process.exit(r.status===401?0:1)).catch(()=>process.exit(1))"
if errorlevel 1 (
 start "Qingqi - Keep running" "%NODE%" server.js
 timeout /t 3 /nobreak >nul
)
start "" http://127.0.0.1:8787/
endlocal
