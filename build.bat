@echo off
chcp 65001 >nul
echo Для локальной сборки нужен MinGW-w64 g++ в PATH.
g++ src\monte.cpp -std=c++17 -O2 -static -o monte.exe
if errorlevel 1 (
    echo Ошибка сборки.
    pause
    exit /b 1
)
echo Готово: monte.exe
pause
