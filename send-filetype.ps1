# Sends filetype.elf to elfldr on the PS5 and keeps what happens in launch-pc.log.
# That file is the only trace if the console cannot load the ELF at all.
#   powershell -ExecutionPolicy Bypass -File send-filetype.ps1 192.168.1.50 -Test     first: the small start test
#   powershell -ExecutionPolicy Bypass -File send-filetype.ps1 192.168.1.50
#   powershell -ExecutionPolicy Bypass -File send-filetype.ps1 192.168.1.50 -Icon     once: the icon in the Media bar
#   -Replace     answers "yes" when a copy already runs; without it you are asked here
param([Parameter(Mandatory)][string]$Ps5, [switch]$Test, [switch]$Icon, [switch]$Replace, [int]$Port = 9021, [int]$PagePort = 9797, [int]$Listen = 0)
if (-not $Listen) { $Listen = if ($Icon) { 125 } else { 12 } }
$elf = Join-Path $PSScriptRoot $(if ($Icon) { 'filetype-icon.elf' } elseif ($Test) { 'filetype-test.elf' } else { 'filetype.elf' })
$log = Join-Path $PSScriptRoot 'launch-pc.log'
function Say($t) { $l = '{0:yyyy-MM-dd HH:mm:ss}  {1}' -f (Get-Date), $t; Write-Host $l; Add-Content -LiteralPath $log -Value $l -Encoding UTF8 }
function Connect($port, $ms) {
    $c = New-Object Net.Sockets.TcpClient
    $w = $c.BeginConnect($Ps5, $port, $null, $null)
    if (-not $w.AsyncWaitHandle.WaitOne($ms)) { $c.Close(); throw 'no answer (console off, asleep, wrong address, or blocked)' }
    try { $c.EndConnect($w) } catch { $c.Close(); throw 'refused (nothing listens on this port)' }
    $c
}
Say "==== sending $elf to ${Ps5}:$Port"
if (-not (Test-Path -LiteralPath $elf)) { Say "ERROR $elf was not found."; exit 1 }
$bytes = [IO.File]::ReadAllBytes($elf)
Say ("size {0} bytes, SHA-256 {1}" -f $bytes.Length, (Get-FileHash -LiteralPath $elf).Hash)
try { $c = Connect $Port 5000 } catch { Say "ERROR elfldr on port ${Port}: $($_.Exception.Message). Start elfldr again from the jailbreak."; exit 2 }
Say 'elfldr accepted the connection'
$out = New-Object Text.StringBuilder
try {
    $s = $c.GetStream(); $s.Write($bytes, 0, $bytes.Length); $s.Flush(); $c.Client.Shutdown('Send')
    Say 'all bytes sent; the program says:'
    $asked = $false; $buf = New-Object byte[] 8192; $end = (Get-Date).AddSeconds($Listen)
    while ((Get-Date) -lt $end) {
        if (-not $c.Client.Poll(500000, 'SelectRead')) { continue }   # quiet for a moment is not the end
        $n = $s.Read($buf, 0, $buf.Length)
        if ($n -le 0) { break }
        [void]$out.Append([Text.Encoding]::UTF8.GetString($buf, 0, $n))
        if (-not $asked -and $out.ToString() -match 'ASK (.+?) \| answer at \S+?:(\d+)/ \| key (\w+)') {
            $asked = $true; $q = $Matches[1]; $url = "http://${Ps5}:$($Matches[2])"; $key = $Matches[3]
            if ($Replace) { $yes = $true; Say "ALREADY RUNNING $q -> yes (-Replace)" }
            else {
                try { $yes = (Read-Host "`n$q`nType y for yes; anything else keeps the running copy") -match '^\s*y' } catch { $yes = $false }
                Say "ALREADY RUNNING $q -> $(if ($yes) { 'yes' } else { 'no' })"
            }
            try { [void](Invoke-WebRequest -UseBasicParsing -Method Post -Body '' -TimeoutSec 10 -Uri "$url/$(if ($yes) { 'yes' } else { 'no' })?k=$key") }
            catch { Say 'The question was already answered on its page, or its 2 minutes were over.' }
            $end = (Get-Date).AddSeconds(45)
        }
        if ($out.ToString().Contains('  READY ') -or $out.ToString().Contains('  END ')) { break }
    }
} catch { Say "ERROR while sending: $($_.Exception.Message)" } finally { $c.Close() }
$out.ToString() -split "`r?`n" | Where-Object { $_ } | ForEach-Object { Say "  PS5> $_" }
if (-not $Test -and $out.ToString() -match 'END (.*running copy stays.*|another start.*?) \|') { Say "OK $($Matches[1]); the new one has ended"; exit 0 }
if ($Icon) {
    if ($out.ToString() -match 'ICON RESULT: (OK, [^\r\n]*)') { Say "$($Matches[1]). Look in the Media bar for File Type"; exit 0 }
    Say 'ERROR the icon was not added. The PS5> lines above say why.'; exit 3
}
if ($Test) {
    if ($out.ToString().Contains('TEST RESULT: ALL OK') -and $out.ToString().Contains('  END ')) { Say 'OK the start test passed and ended by itself'; exit 0 }
    Say 'ERROR the start test did not finish. The last PS5> line above shows how far it came; do not send filetype.elf yet.'; exit 3
}
try { (Connect $PagePort 3000).Close(); Say "OK the page is up: http://${Ps5}:$PagePort"; exit 0 }
catch {
    if ($out.Length) { Say 'ERROR it started, but its page does not answer. The last PS5> line above shows how far it came.' }
    else { Say 'ERROR it did not start: elfldr took the file, but the program said nothing. Usual causes: a console crash, or a firmware this build does not know.' }
    exit 3
}
