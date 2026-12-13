# Conecta la notebook a la red WiFi del guante y abre la pagina.
# Windows vuelve solo a una red con internet al rato (la del guante no tiene):
# por eso la red en la que estabas pasa a "conectar manualmente" mientras usas
# el guante. volver_a_casa.ps1 la deja como estaba y se reconecta.
# (Se usa con los .bat de esta carpeta: doble clic.)

$GUANTE  = 'Genesys-RoboticHand'    # AP_NOMBRE en transmisor.cpp
$CLAVE   = 'genesys2026'       # AP_CLAVE
$PAGINA  = 'http://192.168.4.1'
$GUARDADO = Join-Path $env:TEMP 'genesys_red_anterior.txt'

function Get-RedActual {
  $l = netsh wlan show interfaces | Select-String '^\s+SSID\s+:\s+(.+)$' | Select-Object -First 1
  if ($l) { return $l.Matches[0].Groups[1].Value.Trim() }
  return $null
}

function Get-ModoPerfil($nombre) {
  $l = netsh wlan show profile name="$nombre" | Select-String 'Modo de conexi|Connection mode' | Select-Object -First 1
  if (-not $l) { return 'auto' }
  if ($l.ToString() -match 'manual') { return 'manual' }
  return 'auto'
}

$actual = Get-RedActual
if ($actual -and $actual -ne $GUANTE) {
  Set-Content -Path $GUARDADO -Value @($actual, (Get-ModoPerfil $actual)) -Encoding UTF8
  netsh wlan set profileparameter name="$actual" connectionmode=manual | Out-Null
  Write-Host "Red anterior: $actual (Windows no va a volver sola a esta red hasta usar volver_a_casa)"
}

# Perfil de la red del guante (solo la primera vez)
if (-not (netsh wlan show profiles | Select-String ([regex]::Escape($GUANTE)))) {
  $xml = @"
<?xml version="1.0"?>
<WLANProfile xmlns="http://www.microsoft.com/networking/WLAN/profile/v1">
  <name>$GUANTE</name>
  <SSIDConfig><SSID><name>$GUANTE</name></SSID></SSIDConfig>
  <connectionType>ESS</connectionType>
  <connectionMode>manual</connectionMode>
  <MSM><security>
    <authEncryption><authentication>WPA2PSK</authentication><encryption>AES</encryption><useOneX>false</useOneX></authEncryption>
    <sharedKey><keyType>passPhrase</keyType><protected>false</protected><keyMaterial>$CLAVE</keyMaterial></sharedKey>
  </security></MSM>
</WLANProfile>
"@
  $archivo = Join-Path $env:TEMP 'genesys_perfil.xml'
  Set-Content -Path $archivo -Value $xml -Encoding UTF8
  netsh wlan add profile filename="$archivo" user=current | Out-Null
  Remove-Item $archivo -ErrorAction SilentlyContinue
}

Write-Host "Conectando a $GUANTE..."
netsh wlan connect name="$GUANTE" | Out-Null
for ($i = 0; $i -lt 30; $i++) {
  if ((Get-RedActual) -eq $GUANTE) { break }
  Start-Sleep -Milliseconds 500
}

if ((Get-RedActual) -eq $GUANTE) {
  Write-Host "Conectada. Abriendo $PAGINA"
  Start-Sleep -Seconds 2   # que Windows termine de tomar la IP del guante
  Start-Process $PAGINA
} else {
  Write-Host "No se pudo conectar a $GUANTE. Revisar que el guante este prendido y cerca, y volver a probar."
  Write-Host "Para volver a tu red: volver_a_casa"
}
