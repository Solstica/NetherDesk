# Compatibility wrapper. Numeric tracing is now explicit (-Trace).
param(
  [ValidateSet('Baseline','Office','Queue','WeakLink')][string]$Mode='Office',
  [ValidateRange(1000,20000)][int]$CapKbps=8000,
  [switch]$TightQueue,[switch]$Trace,[switch]$TraceEndpoint
)
$ErrorActionPreference='Stop'
if ($TraceEndpoint) {throw 'This integrated package permits only aggregate numeric diagnostics; omit TraceEndpoint.'}
if ($Mode -eq 'Queue') {$Mode='TightQueue'}
$launchParams=@{Mode=$Mode;Trace=[bool]$Trace;WithTightQueue=[bool]$TightQueue}
if ($Mode -eq 'Office') {$launchParams.CapKbps=$CapKbps}
& (Join-Path $PSScriptRoot 'Start-NetherDesk.ps1') @launchParams
