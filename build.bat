@echo off
rem Builds the console demo and the tests with MinGW-w64 gcc (MSYS2).
where gcc >nul 2>nul
if errorlevel 1 (
    echo gcc was not found. Install MSYS2 MinGW-w64 and add its bin folder to PATH.
    exit /b 1
)
set CORE=src\workspace.c src\demo_data.c deps\role_tree.c deps\role_index.c deps\common.c deps\alloc.c
set FLAGS=-std=c11 -O2 -Wall -Wextra -pedantic -Wshadow -Iinclude -Ideps
gcc %FLAGS% %CORE% src\main.c -o rbac_users.exe || exit /b 1
gcc %FLAGS% %CORE% tests\test_user_management.c -o test_users.exe || exit /b 1
echo Build OK.
echo   rbac_users.exe          interactive menu
echo   rbac_users.exe --demo   scripted demo
echo   test_users.exe          unit tests
