@echo off
rem Vuelve a la red WiFi de antes (doble clic)
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0volver_a_casa.ps1"
timeout /t 5
