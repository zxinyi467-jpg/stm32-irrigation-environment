@echo off
cd /d "%~dp0"
cl /nologo /W4 /std:c11 demo.c && demo.exe
