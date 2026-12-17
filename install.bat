@echo off
chcp 65001 >nul
setlocal
title Установка MONTE

echo ============================
echo       УСТАНОВКА MONTE
echo ============================
echo.

set "INSTALL_DIR=%LOCALAPPDATA%\MONTE"
if not exist "%INSTALL_DIR%" mkdir "%INSTALL_DIR%"

if not exist "%~dp0monte.exe" (
    echo Ошибка: рядом с install.bat не найден monte.exe.
    echo Сначала скачайте собранный архив MONTE-Windows из GitHub Actions.
    pause
    exit /b 1
)

copy /Y "%~dp0monte.exe" "%INSTALL_DIR%\monte.exe" >nul
if errorlevel 1 (
    echo Не удалось скопировать monte.exe.
    pause
    exit /b 1
)

rem Добавляем каталог MONTE в пользовательский PATH, не затирая остальные пути.
set "MONTE_DIR=%INSTALL_DIR%"
powershell -NoProfile -ExecutionPolicy Bypass -Command "$p=[Environment]::GetEnvironmentVariable('Path','User'); $d=$env:MONTE_DIR; if (($p -split ';') -notcontains $d) { $new=if ([string]::IsNullOrWhiteSpace($p)) {$d} else {$p.TrimEnd(';')+';'+$d}; [Environment]::SetEnvironmentVariable('Path',$new,'User') }"

rem Регистрируем .мтх для текущего пользователя.
reg add "HKCU\Software\Classes\.мтх" /ve /d "MONTE.File" /f >nul
reg add "HKCU\Software\Classes\MONTE.File\shell\open\command" /ve /d "\"%INSTALL_DIR%\monte.exe\" \"%%1\"" /f >nul

echo.
echo MONTE установлен в:
echo %INSTALL_DIR%
echo.
echo Закройте и заново откройте CMD.
echo Запуск: monte запуск hello.мтх
echo.
pause
endlocal
