Write-Host "==========================================================" -ForegroundColor Cyan
Write-Host "  Starting OpenOCD RTT Live Debugger via ST-Link...       " -ForegroundColor Cyan
Write-Host "==========================================================" -ForegroundColor Cyan

# Start OpenOCD in background
$openocdProc = Start-Process -FilePath "openocd" -ArgumentList "-f", "openocd.cfg", "-c", "rtt_live" -PassThru -NoNewWindow

Start-Sleep -Seconds 2

# Start Python RTT Viewer
$pythonPath = "C:\ncs\toolchains\dcbdc366a1\opt\bin\python.exe"
if (Test-Path $pythonPath) {
    & $pythonPath scripts/rtt_viewer.py
} else {
    python scripts/rtt_viewer.py
}

# Cleanup OpenOCD on exit
if ($openocdProc -and -not $openocdProc.HasExited) {
    Stop-Process -Id $openocdProc.Id -Force -ErrorAction SilentlyContinue
}
