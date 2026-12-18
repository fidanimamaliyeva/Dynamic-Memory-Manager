@echo off
setlocal enabledelayedexpansion
set FILES=
for %%f in (src\*.c) do (
    if /I not "%%~nxf"=="main.c" set FILES=!FILES! %%f
)
gcc -std=c11 -Wall -Wextra -g -Isrc tests\test_main.c %FILES% -o run_tests.exe
if errorlevel 1 (echo Test derlemesi basarisiz & exit /b 1)
run_tests.exe
exit /b %errorlevel%