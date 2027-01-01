$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
. (Join-Path $root 'NetherDesk-Profile.ps1')
function Check($condition,[string]$message) { if (!$condition) { throw $message } }
function Reject([scriptblock]$Action) {
  $failed=$false
  try { $null=& $Action } catch {$failed=$true}
  Check $failed 'Expected invalid profile to be rejected.'
}
$when=1900000000L
$endpoint='turn:relay.example.invalid:3478?transport=udp'
$modeKeys=@{Baseline='';Office='NETHERDESK_OFFICE_RELAY_KBPS';TightQueue='NETHERDESK_OFFICE_RELAY_QUEUE';WeakLink='NETHERDESK_LOW_BW_OFFICE'}
$globalSnapshot=@{}
foreach ($key in $NetherDeskProfileKeys) { $globalSnapshot[$key]=[Environment]::GetEnvironmentVariable($key,'Process') }
$count=0
foreach ($mode in @('Baseline','Office','TightQueue','WeakLink')) {
  foreach ($route in @('Auto','PrivateTurn','Overlay')) {
    foreach ($trace in @($false,$true)) {
      $params=@{Mode=$mode;Route=$route;Trace=$trace;NowUnix=$when}
      $expected=@{}
      if ($modeKeys[$mode] -ne '') {
        $expected[$modeKeys[$mode]]=if ($mode -eq 'Office') {'8000'} else {'1'}
      }
      if ($trace) {$expected['NETHERDESK_OFFICE_TRACE']='1'}
      if ($route -eq 'PrivateTurn') {
        $params.Url=$endpoint;$params.ExpiresUnix=$when+300
        $expected['NETHERDESK_PRIVATE_TURN_URL']=$endpoint
        $expected['NETHERDESK_PRIVATE_TURN_EXPIRY_UTC']=[string]($when+300)
      }
      $profile=New-NetherDeskProfile @params
      Check ($profile.Environment.Count -eq $expected.Count) 'Unexpected mixed preset.'
      $child=New-Object System.Diagnostics.ProcessStartInfo
      $child.UseShellExecute=$false
      foreach ($key in $NetherDeskProfileKeys) {$child.EnvironmentVariables[$key]='stale-fixture'}
      $child.EnvironmentVariables['NETHERDESK_TEST_UNRELATED']='sentinel'
      Set-NetherDeskChildEnvironment -StartInfo $child -Profile $profile
      foreach ($key in $NetherDeskProfileKeys) {
        if ($expected.ContainsKey($key)) {
          Check ($child.EnvironmentVariables[$key] -ceq $expected[$key]) 'Incorrect planned env value.'
        } else {
          Check (!$child.EnvironmentVariables.ContainsKey($key)) 'Stale preset survived.'
        }
      }
      Check ($child.EnvironmentVariables['NETHERDESK_TEST_UNRELATED'] -ceq 'sentinel') 'Unrelated environment changed.'
      # Only the child ProcessStartInfo was created; no executable was launched.
      $count++
    }
  }
}
$default=New-NetherDeskProfile
Check ($default.Mode -eq 'Baseline' -and $default.Route -eq 'Auto' -and $default.Environment.Count -eq 0) 'Default not unchanged.'
$combo=New-NetherDeskProfile -Mode Office -WithTightQueue -CapKbps 5000
Check ($combo.Environment.Count -eq 2 -and $combo.Environment['NETHERDESK_OFFICE_RELAY_KBPS'] -eq '5000' -and $combo.Environment['NETHERDESK_OFFICE_RELAY_QUEUE'] -eq '1') 'Intentional combo not correct.'
Reject {New-NetherDeskProfile -Mode WeakLink -WithTightQueue}
Reject {New-NetherDeskProfile -Mode Office -CapKbps 999}
Reject {New-NetherDeskProfile -Mode Office -CapKbps 20001}
Reject {New-NetherDeskProfile -Route Auto -Url $endpoint -ExpiresUnix ($when+300) -NowUnix $when}
Reject {New-NetherDeskProfile -Route Overlay -Url $endpoint -ExpiresUnix ($when+300) -NowUnix $when}
Reject {New-NetherDeskProfile -Route PrivateTurn -Url $endpoint -ExpiresUnix ($when+5) -NowUnix $when}
Reject {New-NetherDeskProfile -Route PrivateTurn -Url $endpoint -ExpiresUnix ($when+86401) -NowUnix $when}
foreach ($invalid in @('turn:user:password@relay.example.invalid:3478','turns:relay.example.invalid:5349','turn:relay.example.invalid:0','turn:relay.example.invalid:65536','turn:relay.example.invalid?password=fixture',"turn:relay.example.invalid`n",'https://relay.example.invalid')) {
  Reject {New-NetherDeskProfile -Route PrivateTurn -Url $invalid -ExpiresUnix ($when+300) -NowUnix $when}
}
$ipv6=New-NetherDeskProfile -Route PrivateTurn -Url 'turn:[2001:db8::1]:3478?transport=tcp' -ExpiresUnix ($when+300) -NowUnix $when
Check ($ipv6.Environment.Count -eq 2) 'IPv6 endpoint rejected.'
foreach ($key in $NetherDeskProfileKeys) {
  Check ([Environment]::GetEnvironmentVariable($key,'Process') -ceq $globalSnapshot[$key]) 'Global process environment changed.'
}
foreach ($name in @('NetherDesk-Profile.ps1','Start-NetherDesk.ps1','Start-WanOffice.ps1','Start-PrivateTurn.ps1')) {
  $tokens=$null;$errors=$null
  $null=[System.Management.Automation.Language.Parser]::ParseFile((Join-Path $root $name),[ref]$tokens,[ref]$errors)
  Check ($errors.Count -eq 0) 'PowerShell syntax error.'
}
Write-Host ("PASS {0} isolated mode/route/trace combinations, validation, no global env mutation, syntax; no process/credential/network operations." -f $count)
