@echo off
rem Instala todo lo que necesita el control por camara en una PC nueva (una sola vez).
rem Necesita internet. Tarda unos minutos (descarga unos 400 MB).
title Instalar el control de la mano por camara
cd /d "%~dp0"
set "PATH=%LOCALAPPDATA%\Programs\Python\Launcher;%PATH%"

echo ============================================================
echo   INSTALACION DEL CONTROL POR CAMARA (una sola vez)
echo ============================================================
echo.

py -3.13 --version >nul 2>&1
if errorlevel 1 (
    echo [1/2] Instalando Python 3.13...
    winget install --id Python.Python.3.13 --scope user --silent --accept-package-agreements --accept-source-agreements
    py -3.13 --version >nul 2>&1
    if errorlevel 1 (
        echo.
        echo No se pudo instalar Python. Bajarlo de python.org ^(version 3.13^)
        echo y volver a abrir este instalador.
        pause
        exit /b 1
    )
) else (
    echo [1/2] Python 3.13 ya esta instalado.
)

echo [2/2] Instalando las librerias del programa (MediaPipe, OpenCV...)
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0instalar.ps1"
if errorlevel 1 (
    echo.
    echo Hubo un error en la instalacion ^(ver arriba^).
    pause
    exit /b 1
)

echo.
echo ============================================================
echo   Listo. Ahora abrir "Abrir control por camara.bat".
echo   Para usar la GoPro hace falta ademas la app GoPro Webcam
echo   (se baja de la pagina de GoPro).
echo ============================================================
pause
