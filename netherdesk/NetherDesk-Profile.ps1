# Pure profile selection and child-process environment only.
# The caller never supplies or handles a TURN username/password.
$NetherDeskProfileKeys = @(
  'NETHERDESK_OFFICE_RELAY_KBPS','NETHERDESK_OFFICE_RELAY_QUEUE',
  'NETHERDESK_OFFICE_TRACE','NETHERDESK_OFFICE_ENDPOINT','NETHERDESK_WAN_QUEUE',
  'NETHERDESK_LOW_BW_OFFICE','NETHERDESK_PRIVATE_TURN_URL',
  'NETHERDESK_PRIVATE_TURN_EXPIRY_UTC'
)
function New-NetherDeskProfile {
  param(
    [ValidateSet('Baseline','Office','TightQueue','WeakLink')][string]$Mode='Baseline',
    [ValidateSet('Auto','PrivateTurn','Overlay')][string]$Route='Auto',
    [ValidateRange(1000,20000)][int]$CapKbps=8000,
    [switch]$WithTightQueue,
    [switch]$Trace,
    [string]$Url='',
    [long]$ExpiresUnix=0,
    [long]$NowUnix=([DateTimeOffset]::UtcNow.ToUnixTimeSeconds())
  )
  if ($WithTightQueue -and $Mode -ne 'Office') {
    throw 'Combine TightQueue with Office only when intentionally testing both.'
  }
  if ($Route -ne 'PrivateTurn' -and ($Url.Length -gt 0 -or $ExpiresUnix -ne 0)) {
    throw 'TURN endpoint and expiry are valid only with explicit PrivateTurn.'
  }
  $child=@{}
  switch ($Mode) {
    'Office' { $child['NETHERDESK_OFFICE_RELAY_KBPS']=[string]$CapKbps }
    'TightQueue' { $child['NETHERDESK_OFFICE_RELAY_QUEUE']='1' }
    'WeakLink' { $child['NETHERDESK_LOW_BW_OFFICE']='1' }
  }
  if ($WithTightQueue) { $child['NETHERDESK_OFFICE_RELAY_QUEUE']='1' }
  if ($Trace) { $child['NETHERDESK_OFFICE_TRACE']='1' }
  if ($Route -eq 'PrivateTurn') {
    # Endpoint only. Do not accept user:password@host, query credentials,
    # external config paths, or direct TLS (not supported by this experiment).
    $match=[regex]::Match($Url,'^turn:(\[[0-9A-Za-z:.%_-]+\]|[A-Za-z0-9._-]+)(?::([0-9]{1,5}))?(?:\?transport=(udp|tcp))?$')
    if ($Url.Length -gt 512 -or !$match.Success -or $match.Length -ne $Url.Length) {
      throw 'Enter only a supported provider TURN URI, without credentials.'
    }
    if ($match.Groups[2].Success -and ([int]$match.Groups[2].Value -lt 1 -or [int]$match.Groups[2].Value -gt 65535)) {
      throw 'TURN endpoint port is outside 1-65535.'
    }
    if ($ExpiresUnix -le ($NowUnix+5) -or $ExpiresUnix -gt ($NowUnix+86400)) {
      throw 'Use the actual expiry of your temporary allocation credentials, within 24 hours.'
    }
    $child['NETHERDESK_PRIVATE_TURN_URL']=$Url
    $child['NETHERDESK_PRIVATE_TURN_EXPIRY_UTC']=[string]$ExpiresUnix
  }
  # Overlay is a guide to the external private IP route, not a built-in VPN.
  # No settings or network configuration changes are implied.
  return [pscustomobject]@{ Mode=$Mode; Route=$Route; Environment=$child }
}
function Set-NetherDeskChildEnvironment {
  param([Parameter(Mandatory=$true)]$StartInfo,[Parameter(Mandatory=$true)]$Profile)
  foreach ($key in $NetherDeskProfileKeys) {
    [void]$StartInfo.EnvironmentVariables.Remove($key)
  }
  foreach ($key in $Profile.Environment.Keys) {
    if ($NetherDeskProfileKeys -notcontains $key) { throw 'Unknown profile environment key.' }
    $StartInfo.EnvironmentVariables[$key]=$Profile.Environment[$key]
  }
}
