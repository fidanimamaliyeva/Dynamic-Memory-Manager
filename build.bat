@echo off
setlocal enabledelayedexpansion
set FILES=
for %%f in (src\*.c) do set FILES=!FILES! %%f
gcc -std=c11 -Wall -Wextra -O2 %FILES% -o memory_manager.exe
if errorlevel 1 (echo Derleme basarisiz & exit /b 1)
echo Derleme tamam: memory_manager.exe