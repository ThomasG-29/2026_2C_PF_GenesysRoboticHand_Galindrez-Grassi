# Instala el entorno de Python del control por camara (version de dos camaras; es el mismo entorno que la version 1) (una sola vez por PC).
# Uso:  powershell -ExecutionPolicy Bypass -File instalar.ps1
#
# El entorno queda FUERA de OneDrive (en %USERPROFILE%\venvs\mano_camara) porque
# pesa unos 400 MB y no tiene sentido sincronizarlo. VS Code ya lo usa (ver
# .vscode\settings.json).
$ErrorActionPreference = 'Stop'
$aqui = Split-Path -Parent $MyInvocation.MyCommand.Path
$venv = Join-Path $env:USERPROFILE 'venvs\mano_camara'

if (-not (Test-Path "$venv\Scripts\python.exe")) {
    Write-Host "Creando el entorno en $venv ..." -ForegroundColor Cyan
    py -3.13 -m venv $venv
}
& "$venv\Scripts\python.exe" -m pip install --upgrade pip
& "$venv\Scripts\python.exe" -m pip install -r (Join-Path $aqui 'requirements.txt')

# Modelo de manos de MediaPipe (oficial de Google, ~8 MB; no se sube a GitHub)
$modelo = Join-Path $aqui 'modelos\hand_landmarker.task'
if (-not (Test-Path $modelo)) {
    New-Item -ItemType Directory -Force (Split-Path $modelo) | Out-Null
    Write-Host 'Descargando el modelo de manos de MediaPipe...' -ForegroundColor Cyan
    Invoke-WebRequest 'https://storage.googleapis.com/mediapipe-models/hand_landmarker/hand_landmarker/float16/latest/hand_landmarker.task' -OutFile $modelo
}
Write-Host "Listo. Para correrlo:  & '$venv\Scripts\python.exe' control_2_camaras.py" -ForegroundColor Green
