# Windows helper. Keys never appear in command-line arguments.
param(
    [string]$Address = 'tando.local',
    [ValidateSet('watch','history','cards','p','1','2','s','u','l','w','e','g','h','r','b','i','t','n','?','reboot','reset-progress','wifi','confirm-wifi')]
    [string]$Command = 'watch',
    [ValidateRange(0,86400)][int]$Seconds = 0
)
$ErrorActionPreference = 'Stop'
$file = Join-Path $env:LOCALAPPDATA 'Tando\ota.dpapi'
$stored = Get-Content -LiteralPath $file | ConvertTo-SecureString
$raw = [Net.NetworkCredential]::new('', $stored).Password
if ($raw -cnotmatch '^[0-9a-f]{48}$') { throw 'Invalid protected OTA key.' }
$Command = $Command.ToLowerInvariant()
$payload = ''
if ($Command -eq 'reset-progress') {
    if ((Read-Host 'Erase all demo progress? Type RESET to confirm') -cne 'RESET') { return }
}
if ($Command -eq 'wifi') {
    $ssid = [Text.Encoding]::UTF8.GetBytes((Read-Host 'New 2.4 GHz Wi-Fi name'))
    $secret = Read-Host 'New Wi-Fi password (hidden)' -AsSecureString
    $pass = [Text.Encoding]::UTF8.GetBytes([Net.NetworkCredential]::new('', $secret).Password)
    $secret.Dispose()
    if (!$ssid.Length -or $ssid.Length -gt 32 -or $pass.Length -lt 8 -or $pass.Length -gt 63) {
        throw 'Invalid SSID or password length.'
    }
    $payload = ('{0}:{1}' -f [BitConverter]::ToString($ssid), [BitConverter]::ToString($pass)).Replace('-', '').ToLowerInvariant()
    [Array]::Clear($pass, 0, $pass.Length)
}
$reader = Join-Path $PSScriptRoot 'tando_console.py'
@($raw, $payload) | & python -I -B -u $reader $Address $Command $Seconds
if ($LASTEXITCODE) { throw 'Tando console disconnected or command not confirmed.' }
