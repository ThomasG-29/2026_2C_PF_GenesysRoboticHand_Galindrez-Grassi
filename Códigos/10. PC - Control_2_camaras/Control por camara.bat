@echo off
rem Abre el control de la mano por camara con doble clic (sin VS Code).
rem Antes hay que correr una vez "Instalar (una sola vez).bat".
title Control de la mano por camara
cd /d "%~dp0"
set "PY=%USERPROFILE%\venvs\mano_camara\Scripts\python.exe"

if not exist "%PY%" (
    echo Falta instalar el programa en esta PC.
    echo Hacer doble clic en "Instalar (una sola vez).bat" y despues volver a abrir este.
    echo.
    pause
    exit /b 1
)

rem Se puede pasar la opcion como argumento (1 a 5) para no ver el menu
set "OPCION=%~1"
if not "%OPCION%"=="" goto elegida

echo ============================================================
echo   CONTROL DE LA MANO ROBOT POR CAMARA
echo ============================================================
echo.
echo   1 = Mover la mano con las dos camaras (ZV-1 + GoPro)
echo   2 = Solo ver las dos camaras, sin mover la mano
echo   3 = Mover la mano con la ZV-1 + la camara de la notebook
echo   4 = Mover la mano con una sola camara (la de la notebook)
echo   5 = Mover la mano eligiendo las camaras de una lista (cualquier camara conectada)
echo.
echo   Antes de la opcion 1, 3, 4 o 5: mano enchufada por USB y monitor serie cerrado.
echo   Para la GoPro: app GoPro Webcam abierta.
echo.
choice /c 12345 /n /m "Elegir 1, 2, 3, 4 o 5: "
set "OPCION=%errorlevel%"

:elegida
set "ARGS="
if "%OPCION%"=="2" set "ARGS=--sin-serial"
rem 3: la camara B (GoPro) se cambia por la de la notebook ("ACER HD User Facing" en Windows)
if "%OPCION%"=="3" set ARGS=--cam-b "User Facing" --nombre-b "B Notebook"
rem 4: una sola camara, la de la notebook (para usar otra, cambiar "User Facing" por parte de su
rem    nombre en Windows: el programa lista las camaras que encuentra al arrancar)
if "%OPCION%"=="4" set ARGS=--una-camara --cam-a "User Facing" --nombre-a "Notebook"
rem 5: al arrancar muestra las camaras conectadas y pregunta cual usar (una o dos)
if "%OPCION%"=="5" set "ARGS=--elegir"

echo.
echo Abriendo... (tarda unos segundos; en la ventana: ESPACIO activa, Q sale)
echo.
"%PY%" control_2_camaras.py %ARGS%

echo.
echo El programa se cerro. Si hubo un error, se ve arriba.
pause
