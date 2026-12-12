@echo off
setlocal
cd /d "%~dp0"
armcc --cpu Cortex-M3 --c99 -O1 -DARM_SELFTEST -c ../host/system.c -o system.o || exit /b 1
armasm --cpu Cortex-M3 startup.s -o startup.o || exit /b 1
armlink --cpu Cortex-M3 --ro-base 0x08000000 --rw-base 0x20000000 --first startup.o(RESET) --entry Reset_Handler startup.o system.o --output selftest.axf --info sizes > sizes.txt || exit /b 1
fromelf --i32combined --output selftest.hex selftest.axf || exit /b 1
type sizes.txt
