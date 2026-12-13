# Vuelve a la red en la que estaba la notebook antes de conectar_guante.ps1 y
# le devuelve su modo de conexion (automatico o manual, como estaba).

$GUARDADO = Join-Path $env:TEMP 'genesys_red_anterior.txt'

if (-not (Test-Path $GUARDADO)) {
  Write-Host "No hay red guardada: elegila desde el icono de WiFi de Windows."
  exit
}

$datos = @(Get-Content $GUARDADO -Encoding UTF8)
$red = $datos[0]
$modo = if ($datos.Count -gt 1) { $datos[1] } else { 'auto' }

if ($modo -eq 'auto') { netsh wlan set profileparameter name="$red" connectionmode=auto | Out-Null }
Write-Host "Conectando a $red..."
netsh wlan connect name="$red" | Out-Null

for ($i = 0; $i -lt 30; $i++) {
  $l = netsh wlan show interfaces | Select-String '^\s+SSID\s+:\s+(.+)$' | Select-Object -First 1
  if ($l -and $l.Matches[0].Groups[1].Value.Trim() -eq $red) {
    Write-Host "Conectada a $red."
    Remove-Item $GUARDADO -ErrorAction SilentlyContinue
    exit
  }
  Start-Sleep -Milliseconds 500
}
Write-Host "No se pudo conectar a ${red}: elegila desde el icono de WiFi de Windows."
