# Unified portable launcher. No privileges, credential prompts, forced relay,
# network/service changes, or stopping other clients.
param(
  [ValidateSet('Baseline','Office','TightQueue','WeakLink')][string]$Mode='Baseline',
  [ValidateSet('Auto','PrivateTurn','Overlay')][string]$Route='Auto',
  [ValidateRange(1000,20000)][int]$CapKbps=8000,
  [switch]$WithTightQueue,
  [switch]$Trace,
  [string]$Url='',
  [long]$ExpiresUnix=0,
  [switch]$Menu
)
$ErrorActionPreference='Stop'
$argumentCount=$PSBoundParameters.Count
$capExplicit=$PSBoundParameters.ContainsKey('CapKbps')
. (Join-Path $PSScriptRoot 'NetherDesk-Profile.ps1')
if ($Menu) {
  if ($argumentCount -ne 1) { throw 'Use either the menu or explicit CLI parameters, not both.' }
  Write-Host 'NetherDesk developer test - one media profile per A/B trial'
  Write-Host '1  Baseline (recommended for native P2P)'
  Write-Host '2  Office (TURN video ceiling, default 8000 kbps)'
  Write-Host '3  TightQueue (TURN pre-encode admission)'
  Write-Host '4  WeakLink (extreme low-bitrate TURN guard)'
  Write-Host 'Q  Quit'
  $choice=Read-Host 'Media profile [1]'
  switch ($choice) {
    '' {$Mode='Baseline'}
    '1' {$Mode='Baseline'}
    '2' {
      $Mode='Office'
      $inputCap=Read-Host 'Video ceiling kbps [8000]'
      if ($inputCap -ne '') {
        if (![int]::TryParse($inputCap,[ref]$CapKbps)) { throw 'Invalid ceiling.' }
      }
    }
    '3' {$Mode='TightQueue'}
    '4' {$Mode='WeakLink'}
    'Q' {return}
    default {throw 'Invalid media profile.'}
  }
  Write-Host ''
  Write-Host '1  Auto ID route (normal direct/TURN selection)'
  Write-Host '2  External overlay guide (use an existing private IP route)'
  Write-Host '3  Private TURN (requires authorized provider + temporary vault credentials)'
  Write-Host 'Q  Quit'
  $choice=Read-Host 'Connection route [1]'
  switch ($choice) {
    '' {$Route='Auto'}
    '1' {$Route='Auto'}
    '2' {$Route='Overlay'}
    '3' {
      $Route='PrivateTurn'
      Write-Host 'Store the temporary allocation username/password in Windows Credential Manager as documented in PRIVATE_TURN.md.'
      $Url=Read-Host 'Provider URI only (never credentials)'
      $inputExpiry=Read-Host 'Actual expiry in UTC Unix seconds'
      if (![long]::TryParse($inputExpiry,[ref]$ExpiresUnix)) {throw 'Invalid expiry.'}
    }
    'Q' {return}
    default {throw 'Invalid route.'}
  }
  $choice=Read-Host 'Enable local numeric diagnostic trace? [y/N]'
  if ($choice -eq 'y') {$Trace=$true}
  elseif ($choice -ne '' -and $choice -ne 'n') {throw 'Choose y or n.'}
}
elseif ($capExplicit -and $Mode -ne 'Office') {
  throw 'A custom video ceiling is valid only for Office.'
}
$profile=New-NetherDeskProfile -Mode $Mode -Route $Route -CapKbps $CapKbps -WithTightQueue:$WithTightQueue -Trace:$Trace -Url $Url -ExpiresUnix $ExpiresUnix
$exe=Join-Path $PSScriptRoot 'crossdesk.exe'
if (!(Test-Path -LiteralPath $exe -PathType Leaf)) {throw 'Extract and scan the complete portable ZIP first.'}
# Refuse overlap, including concurrent launcher invocations in this session.
# The application's existing single-instance protection remains in place.
$mutex=[System.Threading.Mutex]::new($false,'Local\NetherDeskProfileLaunch')
$locked=$false
try {
  $locked=$mutex.WaitOne(0)
  if (!$locked) {throw 'Another NetherDesk launch is in progress. Nothing was stopped.'}
  if (Get-Process crossdesk -ErrorAction SilentlyContinue) {
    throw 'Another CrossDesk/NetherDesk is running. Exit locally only if you have safe backup access; nothing was stopped.'
  }
  if (Get-Service -Name CrossDeskService -ErrorAction SilentlyContinue) {
    throw 'Portable A/B tests require no existing CrossDeskService. No service was changed.'
  }
  if ($Route -eq 'Overlay') {
    Write-Host 'External overlay selected: no VPN is installed/configured here. Use an existing authorized private peer IP and verify the overlay direct/relay status.'
  }
  if ($Route -eq 'PrivateTurn') {
    Write-Host 'Private TURN is an explicit trial, not a forced relay or provider connectivity guarantee. Temporary secret remains in the user credential vault.'
  }
  $start=New-Object System.Diagnostics.ProcessStartInfo
  $start.FileName=$exe
  $start.WorkingDirectory=$PSScriptRoot
  $start.UseShellExecute=$false
  Set-NetherDeskChildEnvironment -StartInfo $start -Profile $profile
  $process=[System.Diagnostics.Process]::Start($start)
  $selected=$Mode
  if ($WithTightQueue) {$selected='Office + TightQueue'}
  Write-Host ("Started {0}, route={1}, trace={2}, PID={3}. No global settings changed." -f $selected,$Route,[bool]$Trace,$process.Id)
}
finally {
  if ($locked) {$mutex.ReleaseMutex()}
  $mutex.Dispose()
}
