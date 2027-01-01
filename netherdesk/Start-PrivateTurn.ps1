# Compatibility wrapper; no allocation secret enters shell or environment.
param(
  [Parameter(Mandatory=$true)][string]$Url,
  [Parameter(Mandatory=$true)][long]$ExpiresUnix,
  [switch]$WeakLink,[switch]$Trace
)
$ErrorActionPreference='Stop'
$mode=if ($WeakLink) {'WeakLink'} else {'Baseline'}
& (Join-Path $PSScriptRoot 'Start-NetherDesk.ps1') -Mode $mode -Route PrivateTurn -Url $Url -ExpiresUnix $ExpiresUnix -Trace:$Trace
