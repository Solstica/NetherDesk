# Native ID local-only TURN experiment. No provider secrets in shell commands,
# environment, configuration, public signaling or this file.
param(
  [Parameter(Mandatory=$true)][string]$Url,
  [Parameter(Mandatory=$true)][long]$ExpiresUnix,
  [switch]$WeakLink
)
$ErrorActionPreference = 'Stop'
$now = [DateTimeOffset]::UtcNow.ToUnixTimeSeconds()
if ($Url.Length -gt 512 -or $Url -cnotmatch '^turn:(\[[0-9A-Za-z:.%_-]+\]|[A-Za-z0-9._-]+)(:[0-9]{1,5})?(\?transport=(udp|tcp))?$') {
  throw 'Enter only the provider TURN URI, without credentials. Direct turns: is not supported by this experiment.'
}
if ($ExpiresUnix -le ($now+5) -or $ExpiresUnix -gt ($now+86400)) {
  throw 'Use the actual expiry of temporary allocation credentials (more than 5 seconds and at most 24 hours).'
}
if (Get-Process crossdesk -ErrorAction SilentlyContinue) {
  throw 'Exit the other desktop instance locally before an A/B test; this script stopped nothing.'
}
if (Get-Service -Name CrossDeskService -ErrorAction SilentlyContinue) {
  throw 'The experiment is for a local interactive test without a Windows service. No service was changed.'
}
$exe = Join-Path $PSScriptRoot 'crossdesk.exe'
if (!(Test-Path -LiteralPath $exe -PathType Leaf)) { throw 'Extract and scan the complete portable ZIP first.' }
$start = New-Object System.Diagnostics.ProcessStartInfo
$start.FileName = $exe
$start.WorkingDirectory = $PSScriptRoot
$start.UseShellExecute = $false
foreach ($key in @('NETHERDESK_OFFICE_RELAY_KBPS','NETHERDESK_OFFICE_RELAY_QUEUE',
                   'NETHERDESK_OFFICE_TRACE','NETHERDESK_OFFICE_ENDPOINT','NETHERDESK_WAN_QUEUE','NETHERDESK_LOW_BW_OFFICE',
                   'NETHERDESK_PRIVATE_TURN_URL','NETHERDESK_PRIVATE_TURN_EXPIRY_UTC')) {
  $start.EnvironmentVariables.Remove($key)
}
$start.EnvironmentVariables['NETHERDESK_OFFICE_TRACE']='1'
$start.EnvironmentVariables['NETHERDESK_PRIVATE_TURN_URL']=$Url
$start.EnvironmentVariables['NETHERDESK_PRIVATE_TURN_EXPIRY_UTC']=[string]$ExpiresUnix
if ($WeakLink) { $start.EnvironmentVariables['NETHERDESK_LOW_BW_OFFICE']='1' }
$process=[System.Diagnostics.Process]::Start($start)
Write-Host ("Started explicit local TURN trial (PID {0}). The credential stays in your Windows user credential vault." -f $process.Id)
