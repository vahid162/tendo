# Windows, Python 3 and Espressif Arduino core 4.0.0. Use only a trusted LAN.
param(
    [Parameter(Mandatory=$true)][string]$Image,
    [string]$Address = 'tando.local'
)
$ErrorActionPreference = 'Stop'
$tool = Join-Path $env:LOCALAPPDATA 'Arduino15\packages\esp32\hardware\esp32\4.0.0\tools\espota.py'
$file = Join-Path $env:LOCALAPPDATA 'Tando\ota.dpapi'
$bin = Get-Item -LiteralPath $Image
if (!$bin.Name.EndsWith('.ino.bin') -or $bin.Length -gt 0x140000 -or $bin.Length -lt 1) {
    throw 'Select only the Tando application .ino.bin for the existing OTA slots.'
}
if (!(Test-Path -LiteralPath $tool)) { throw 'Arduino ESP32 core 4.0.0 not found.' }
$stored = Get-Content -LiteralPath $file | ConvertTo-SecureString
$raw = [Net.NetworkCredential]::new('', $stored).Password
if ($raw -cnotmatch '^[0-9a-f]{48}$') { throw 'Invalid local OTA key.' }
# Feed the standard uploader via stdin so the password is absent from process arguments.
$runner = @'
import runpy, sys
tool, addr, image = sys.argv[1:]
main = runpy.run_path(tool)['main']
sys.exit(main(['-i', addr, '-p', '3232', '-f', image, '--auth', sys.stdin.readline().strip()]))
'@
$raw | & python -I -B -c $runner $tool $Address $bin.FullName
if ($LASTEXITCODE) { throw 'OTA upload failed. Verify the LAN, address, key and firewall.' }
Write-Host 'OTA upload finished. Wait for reboot and check the advertised version.'
