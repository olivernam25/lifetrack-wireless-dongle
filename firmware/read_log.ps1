$ErrorActionPreference = "SilentlyContinue"
$host_addr = "localhost"
$port = 9090

Write-Host "Connecting to RTT Logger at $host_addr`:$port..." -ForegroundColor Cyan

try {
    $client = New-Object System.Net.Sockets.TcpClient
    $client.Connect($host_addr, $port)
    $stream = $client.GetStream()
    $buffer = New-Object byte[] 1024
    $encoding = [System.Text.Encoding]::UTF8

    Write-Host "Connected! Streaming logs in real-time (Press Ctrl+C to exit):`n" -ForegroundColor Green

    while ($client.Connected) {
        if ($stream.DataAvailable) {
            $bytesRead = $stream.Read($buffer, 0, $buffer.Length)
            if ($bytesRead -gt 0) {
                $text = $encoding.GetString($buffer, 0, $bytesRead)
                [Console]::Write($text)
            }
        } else {
            Start-Sleep -Milliseconds 10
        }
    }
} catch {
    Write-Host "`nDisconnected or cannot connect to OpenOCD RTT server ($host_addr`:$port)." -ForegroundColor Red
    Write-Host "Please ensure 'openocd -f openocd.cfg -c `"rtt_log`"' is running." -ForegroundColor Yellow
} finally {
    if ($stream) { $stream.Close() }
    if ($client) { $client.Close() }
}
