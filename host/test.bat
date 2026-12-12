@echo off
setlocal
cd /d "%~dp0"
cl /nologo /W4 /WX /std:c11 system.c || exit /b 1
system.exe > trace.csv 2> status.txt
set rc=%errorlevel%
type trace.csv
type status.txt
exit /b %rc%
