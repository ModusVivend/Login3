$ErrorActionPreference = "Stop"
$api = Join-Path $PSScriptRoot 'Api\Login3.Api.exe'
$desktop = Join-Path $PSScriptRoot 'Desktop\Login3.Desktop.exe'
$data = Join-Path $env:LOCALAPPDATA 'Login3-v2'
$env:LOGIN3_DATA = $data
if (Get-NetTCPConnection -LocalPort 5187 -State Listen -ErrorAction SilentlyContinue) {
    throw 'Port 5187 already in use. Close the previous instance first.'
}
if (!(Test-Path (Join-Path $data 'login3.db'))) {
    do {
        $secret = Read-Host 'Set admin password (12-128 characters)' -AsSecureString
        $plain = [System.Net.NetworkCredential]::new('', $secret).Password
    } until ($plain.Length -ge 12 -and $plain.Length -le 128 -and $plain.Trim().Length -gt 0)
    $env:LOGIN3_ADMIN_PASSWORD = $plain
    $plain = $null
    $secret.Dispose()
}
try {
    $server = Start-Process $api -PassThru -NoNewWindow
} finally {
    Remove-Item Env:LOGIN3_ADMIN_PASSWORD -ErrorAction SilentlyContinue
}
try {
    for ($i = 0; $i -lt 60; $i++) {
        if ($server.HasExited) { throw 'API failed to start.' }
        if (Get-NetTCPConnection -LocalPort 5187 -State Listen -OwningProcess $server.Id -ErrorAction SilentlyContinue) {
            Start-Process $desktop -Wait
            return
        }
        Start-Sleep -Milliseconds 250
    }
    throw 'API startup timeout.'
} finally {
    if (!$server.HasExited) { $server.Kill() }
}
