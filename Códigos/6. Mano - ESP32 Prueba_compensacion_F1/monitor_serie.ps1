# Monitor serie para la mano (ESP32 en COM4) que NO toca DTR/RTS:
# el monitor del IDE de Arduino los activa y la placa puede quedar en modo descarga.
# Uso:  powershell -ExecutionPolicy Bypass -File monitor_serie.ps1 [-Puerto COM4]
# Escribir un comando y Enter. "salir" cierra el puerto (hay que cerrarlo antes de grabar).
param([string]$Puerto = 'COM4', [int]$Baudios = 115200)

$p = New-Object System.IO.Ports.SerialPort $Puerto, $Baudios, 'None', 8, 'One'
$p.DtrEnable = $false
$p.RtsEnable = $false
$p.NewLine = "`n"
$p.Encoding = [System.Text.Encoding]::UTF8
try { $p.Open() }
catch {
    Write-Host "No se pudo abrir $Puerto. Si otro programa lo tiene abierto (monitor del IDE de Arduino o de PlatformIO), cerralo y volve a probar." -ForegroundColor Yellow
    exit 1
}
Write-Host "Monitor $Puerto a $Baudios. Escribi un comando y Enter (? = ayuda, salir = cerrar)." -ForegroundColor Cyan
try {
    while ($true) {
        $txt = $p.ReadExisting()
        if ($txt) { Write-Host -NoNewline $txt }
        if ([Console]::KeyAvailable) {
            $linea = Read-Host
            if ($linea -eq 'salir') { break }
            $p.WriteLine($linea)
        }
        Start-Sleep -Milliseconds 30
    }
}
finally {
    $p.Close()
    Write-Host "Puerto $Puerto cerrado." -ForegroundColor Cyan
}
