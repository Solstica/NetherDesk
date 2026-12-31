# Only launch the extracted NetherDesk Windows portable binary. Do not install
# services, change firewall rules, change config, or set global environment.
param(
  [ValidateSet("Baseline", "Office", "Queue", "WeakLink")][string]$Mode = "Office",
  [ValidateRange(1000,20000)][int]$CapKbps = 8000,
  [switch]$TightQueue,
  [switch]$TraceEndpoint
)
$ErrorActionPreference = 'Stop'
if (Get-Process crossdesk -ErrorAction SilentlyContinue) {
  throw 'Exit every CrossDesk/NetherDesk desktop instance first. No process was stopped.'
}
$exe = Join-Path $PSScriptRoot 'crossdesk.exe'
if (!(Test-Path -LiteralPath $exe -PathType Leaf)) { throw 'Extract the complete portable ZIP first.' }
$start = New-Object System.Diagnostics.ProcessStartInfo
$start.FileName = $exe
$start.WorkingDirectory = $PSScriptRoot
$start.UseShellExecute = $false
foreach ($key in @('NETHERDESK_OFFICE_RELAY_KBPS','NETHERDESK_OFFICE_RELAY_QUEUE',
                   'NETHERDESK_OFFICE_TRACE','NETHERDESK_OFFICE_ENDPOINT','NETHERDESK_WAN_QUEUE','NETHERDESK_LOW_BW_OFFICE',
                   'NETHERDESK_PRIVATE_TURN_URL','NETHERDESK_PRIVATE_TURN_EXPIRY_UTC')) {
  $start.EnvironmentVariables.Remove($key)
}
$start.EnvironmentVariables['NETHERDESK_OFFICE_TRACE'] = '1'
if ($Mode -eq 'WeakLink') { $start.EnvironmentVariables['NETHERDESK_LOW_BW_OFFICE'] = '1' }
if ($Mode -eq 'Office') { $start.EnvironmentVariables['NETHERDESK_OFFICE_RELAY_KBPS'] = [string]$CapKbps }
if ($Mode -eq 'Queue' -or ($Mode -eq 'Office' -and $TightQueue)) {
  $start.EnvironmentVariables['NETHERDESK_OFFICE_RELAY_QUEUE'] = '1'
}
if ($TraceEndpoint) { $start.EnvironmentVariables['NETHERDESK_OFFICE_ENDPOINT'] = '1' }
$process = [System.Diagnostics.Process]::Start($start)
Write-Host ("Started {0}, PID {1}. Only this process inherits the selected experiment; no global settings changed." -f $Mode,$process.Id)
