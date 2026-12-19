# Run in a local Windows console. No command-line password or plaintext file.
param([string]$Port = 'COM4', [string]$NetworkName)
$ErrorActionPreference = 'Stop'
function Get-TandoHex([byte[]]$Bytes) {
    return [BitConverter]::ToString($Bytes).Replace('-', '').ToLowerInvariant()
}
function Read-TandoReply([string]$Pattern, [int]$Seconds) {
    $clock = [Diagnostics.Stopwatch]::StartNew()
    $data = ''
    while ($clock.Elapsed.TotalSeconds -lt $Seconds) {
        Start-Sleep -Milliseconds 150
        $data += $serial.ReadExisting()
        if ($data -match $Pattern) { return $Matches[0] }
    }
    throw 'Tando did not reply. Check the USB port, firmware and Wi-Fi password.'
}

$serial = [System.IO.Ports.SerialPort]::new($Port,115200)
$serial.WriteTimeout = 2000
try {
    $serial.Open()
    Start-Sleep -Milliseconds 800
    $serial.DiscardInBuffer()
    $serial.Write('n')
    $null = Read-TandoReply 'TANDO NET (UNPAIRED|ONLINE|CONNECTING)' 8
    if (!$NetworkName) {
        $current = netsh wlan show interfaces | Select-String '^\s*SSID\s*:\s*(.+)$' | Select-Object -First 1
        if ($current) { $NetworkName = $current.Matches[0].Groups[1].Value.Trim() }
        $choice = Read-Host "Wi-Fi name [$NetworkName] - press Enter to keep, or type another name"
        if ($choice) { $NetworkName = $choice }
    }
    $ssid = [Text.Encoding]::UTF8.GetBytes($NetworkName)
    if ($ssid.Length -lt 1 -or $ssid.Length -gt 32) { throw 'Wi-Fi name must be 1-32 bytes.' }
    $secret = Read-Host 'Wi-Fi password (hidden)' -AsSecureString
    $pass = [Text.Encoding]::UTF8.GetBytes([Net.NetworkCredential]::new('', $secret).Password)
    $secret.Dispose()
    if ($pass.Length -lt 8 -or $pass.Length -gt 63) { throw 'Use an 8-63 byte Wi-Fi passphrase.' }

    # Per-user DPAPI. Keep the same random OTA password across pairing retries.
    $folder = Join-Path $env:LOCALAPPDATA 'Tando'
    $null = New-Item -ItemType Directory -Force -Path $folder
    $file = Join-Path $folder 'ota.dpapi'
    if (!(Test-Path -LiteralPath $file)) {
        $bytes = New-Object byte[] 24
        $rng = [Security.Cryptography.RandomNumberGenerator]::Create()
        $rng.GetBytes($bytes)
        $rng.Dispose()
        $key = ConvertTo-SecureString (Get-TandoHex $bytes) -AsPlainText -Force
        ConvertFrom-SecureString $key | Set-Content -LiteralPath $file -Encoding ASCII
    }
    $stored = Get-Content -LiteralPath $file | ConvertTo-SecureString
    $raw = [Net.NetworkCredential]::new('', $stored).Password
    if ($raw -cnotmatch '^[0-9a-f]{48}$') { throw 'Invalid local OTA key.' }
    $sha = [Security.Cryptography.SHA256]::Create()
    $digest = Get-TandoHex ($sha.ComputeHash([Text.Encoding]::ASCII.GetBytes($raw)))
    $sha.Dispose()
    $serial.DiscardInBuffer()
    $serial.Write('@')
    $null = Read-TandoReply 'TANDO NET INPUT 1' 4
    $serial.WriteLine(('{0}:{1}:{2}' -f (Get-TandoHex $ssid), (Get-TandoHex $pass), $digest))
    [Array]::Clear($pass, 0, $pass.Length)
    $ack = Read-TandoReply 'TANDO NET (SAVED|INVALID|TIMEOUT)' 5
    if ($ack -ne 'TANDO NET SAVED') { throw 'Pairing failed. Check the input and try again.' }
    Write-Host 'Settings saved on Tando. Waiting for Wi-Fi ...'
    $online = Read-TandoReply 'TANDO NET ONLINE [0-9.]+ tando\.local 3232 v[\w.-]+ slot=\w+' 38
    Write-Host $online -ForegroundColor Green
} finally {
    $serial.Dispose()
}
