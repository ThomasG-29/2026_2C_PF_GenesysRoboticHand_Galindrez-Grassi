@echo off
rem Conecta la notebook a la red del guante y abre la pagina (doble clic)
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0conectar_guante.ps1"
timeout /t 5
