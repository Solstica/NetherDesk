# Execute exact prior portable CI ZIPs only with a fresh standard user and
# verified application-scoped network denial. If any isolation prerequisite
# is absent, refuse the actual GUI test rather than install/open anything.
$ErrorActionPreference='Stop'
if ($env:GITHUB_ACTIONS -ne 'true' -or $env:RUNNER_OS -ne 'Windows' -or $env:RUNNER_ENVIRONMENT -ne 'github-hosted') {
  throw 'GUI_NOT_TESTED: this checked script is only for a fresh hosted Windows runner.'
}
$base=Join-Path $env:RUNNER_TEMP 'NetherDesk GUI archived'
$inputs=@(
  @{Tag='input';Outer='7cbc24c0453a8476adcb9b2552935c77570ebfa41be2865a784346da9be7bab5';Inner='eb7e072a62b5076889eac183110c656ce03de5a625be369d3e467bd8d89e7581';Name='NetherDesk-win-x64-input-recovery-dev.zip';Exe='4bbd344e35e6f168b7f6bb5574e899209727ffa301f3785fb855d3f30234620a'},
  @{Tag='integrated';Outer='2b5060aca1c697cddf005d41a87004515052459ccae2a14c96691b7c76e520c1';Inner='c9586f7abdef24d2a52bb3036520dc543e887ef3fcc878c04098deee513fa479';Name='NetherDesk-win-x64-integrated-dev.zip';Exe='f0022aba4cfb5e987ad5d708458ca496610f25e5eabcf8e22fdb9223944abfa9'}
)
function Need($condition,[string]$reason) {if(!$condition){throw "GUI_NOT_TESTED: $reason"}}
Need (!$env:GH_TOKEN -and !$env:GITHUB_TOKEN) 'Token-bearing environment refused.'
Need (!(Get-Service -Name CrossDeskService -ErrorAction SilentlyContinue)) 'CrossDesk service already present.'
Need (!(Get-Process -Name CrossDesk,crossdesk_service,crossdesk_session_helper -ErrorAction SilentlyContinue)) 'Application already running.'
$profiles=@(Get-NetFirewallProfile -PolicyStore ActiveStore)
Need ($profiles.Count -eq 3) 'Cannot inspect effective firewall profiles.'
foreach($p in $profiles) {
  Need ("$($p.Enabled)" -eq 'True') 'Firewall profile disabled; no test.'
  Need ("$($p.AllowLocalFirewallRules)" -ne 'False') 'Local deny rules would not apply.'
  $excluded=@($p.DisabledInterfaceAliases | Where-Object {$_ -and $_ -ne 'NotConfigured'})
  Need ($excluded.Count -eq 0) 'Firewall has an excluded interface.'
}
foreach($s in @('BFE','MpsSvc')){Need ((Get-Service -Name $s).Status -eq 'Running') 'Firewall filter service not active.'}
# An authenticated bypass rule could supersede a block. Refuse any such active
# exception instead of trying to change existing policy.
$override=@(Get-NetFirewallRule -PolicyStore ActiveStore -Enabled True -Action Allow | Get-NetFirewallSecurityFilter | Where-Object {"$($_.OverrideBlockRules)" -eq 'True'})
Need ($override.Count -eq 0) 'Active override-block policy detected.'
$mp=Get-Command Get-MpComputerStatus -ErrorAction SilentlyContinue
if ($mp) {
  $status=Get-MpComputerStatus
  Need ($status.RealTimeProtectionEnabled -and $status.AntivirusEnabled) 'Runner AV not active; leave protections unchanged.'
} else {throw 'GUI_NOT_TESTED: no native Defender status available.'}

$name='ndci'+[Guid]::NewGuid().ToString('N').Substring(0,10)
$folder=Join-Path $env:SystemDrive ('\NetherDeskGuiCI-'+[Guid]::NewGuid().ToString('N'))
$rules=[System.Collections.Generic.List[string]]::new()
$createdUser=$false
$attempt=-not $false
try {
  New-Item -ItemType Directory -Path $folder | Out-Null
  # This is a disposable local-only CI account, never a real user's credential.
  # Password only in memory and never written to a command/log/artifact.
  $password='A!7'+[Guid]::NewGuid().ToString('N')+[Guid]::NewGuid().ToString('N')
  $secure=ConvertTo-SecureString $password -AsPlainText -Force
  $u=New-LocalUser -Name $name -Password $secure -Description 'Disposable NetherDesk GUI CI fixture'
  $createdUser=$true;$sid=$u.SID
  $adminSid=[System.Security.Principal.SecurityIdentifier]::new('S-1-5-32-544')
  Need (!(@(Get-LocalGroupMember -SID $adminSid | Where-Object {$_.SID -eq $sid}).Count)) 'Synthetic account is administrator.'
  # Give only the new fixture's root to the new ordinary user, not host or existing files.
  $acl=Get-Acl -LiteralPath $folder
  $access=[System.Security.AccessControl.FileSystemAccessRule]::new($sid,[System.Security.AccessControl.FileSystemRights]::Modify,[System.Security.AccessControl.InheritanceFlags]'ContainerInherit,ObjectInherit',[System.Security.AccessControl.PropagationFlags]::None,[System.Security.AccessControl.AccessControlType]::Allow)
  $acl.AddAccessRule($access);Set-Acl -LiteralPath $folder -AclObject $acl
  Add-Type -Path (Join-Path $PSScriptRoot 'startup_gui_observer.cs')
  foreach($item in $inputs) {
    $outer=Join-Path $base ($item.Tag+'.zip')
    Need ((Get-FileHash -LiteralPath $outer -Algorithm SHA256).Hash -ieq $item.Outer) 'Outer archive digest mismatch.'
    $outerdir=Join-Path $base ($item.Tag+'-outer')
    Expand-Archive -LiteralPath $outer -DestinationPath $outerdir
    $inner=Join-Path $outerdir $item.Name
    Need ((Get-FileHash -LiteralPath $inner -Algorithm SHA256).Hash -ieq $item.Inner) 'Inner archive digest mismatch.'
    $pkg=Join-Path $folder ($item.Tag+' portable '+[char]0x6D4B+[char]0x8BD5)
    Expand-Archive -LiteralPath $inner -DestinationPath $pkg
    $exe=Join-Path $pkg 'CrossDesk.exe'
    Need ((Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash -ieq $item.Exe) 'Main executable digest mismatch.'
    Need (!(Test-Path (Join-Path $pkg 'data')) -and !(Test-Path (Join-Path $pkg 'logs'))) 'Not an untouched first-run package.'
    $executables=@(Get-ChildItem -LiteralPath $pkg -Recurse -File -Filter '*.exe')
    $expected=@('CrossDesk.exe','crossdesk_service.exe','crossdesk_session_helper.exe','crossdesk_privacy_cursor_helper.exe')
    Need ($executables.Count -eq 4 -and @($executables | Where-Object {$expected -notcontains $_.Name}).Count -eq 0) 'Unexpected executable set.'
    foreach($program in $executables) {
      foreach($direction in @('Inbound','Outbound')) {
        $rule='NetherDeskCI-'+[Guid]::NewGuid().ToString('N')
        $rules.Add($rule)
        $null=New-NetFirewallRule -PolicyStore PersistentStore -Name $rule -DisplayName $rule -Action Block -Direction $direction -Enabled True -Profile Any -Program $program.FullName -Protocol Any -LocalAddress Any -RemoteAddress Any
        $active=Get-NetFirewallRule -PolicyStore ActiveStore -Name $rule
        $app=$active|Get-NetFirewallApplicationFilter
        $address=$active|Get-NetFirewallAddressFilter
        $port=$active|Get-NetFirewallPortFilter
        Need ("$($active.Action)" -eq 'Block' -and "$($active.Direction)" -eq $direction -and "$($active.Enabled)" -eq 'True' -and "$($active.Profile)" -eq 'Any' -and "$($active.PrimaryStatus)" -eq 'OK') 'Program deny rule not active.'
        Need ($app.Program -ieq $program.FullName -and "$($address.LocalAddress)" -eq 'Any' -and "$($address.RemoteAddress)" -eq 'Any' -and "$($port.Protocol)" -eq 'Any') 'Program deny scope not verified.'
      }
    }
    # Do not treat lack of old detections as a clean verdict. Refuse a current
    # Defender detection matching this new temporary extraction.
    $det=@(Get-MpThreatDetection -ErrorAction Stop | Where-Object {($_.Resources -join ' ') -like "*$pkg*"})
    Need ($det.Count -eq 0) 'Defender detection on fixture package.'
    Write-Host ("{0}: exact archive + 8 effective deny-in/deny-out rules verified, clean standard-user profile; launching normal GUI without options." -f $item.Tag)
    $res=[StartupGuiObserver]::Observe($name,$password,$sid.Value,$exe,$pkg)
    # Only fixed marker booleans from the disposable local file; no raw log,
    # account, password, endpoint, device ID, or desktop contents in CI output.
    $log=Join-Path $pkg 'logs\crossdesk.log'
    $present=Test-Path -LiteralPath $log
    $lines=if($present){@(Get-Content -LiteralPath $log -Tail 250 -ErrorAction SilentlyContinue)}else{@()}
    $initialized=[bool](@($lines -match 'CrossDesk version:.*Slint UI').Count)
    $backend=[bool](@($lines -match 'Slint backend:').Count)
    $draw=[bool](@($lines -match 'Slint main window first draw after show:').Count)
    $identityFail=[bool](@($lines -match 'Cannot (initialize device identities|read or initialize device identities)').Count)
    $sdlFail=[bool](@($lines -match 'SDL initialization failed').Count)
    Write-Host ("{0} state={1} started={2} hwnd={3} idle={4} ordinary_token={5} same_session={6} dialog={7} exit=0x{8:X8} win32_error={9} log={10} version={11} backend={12} actual_first_draw={13} identity_error={14} sdl_error={15}" -f $item.Tag,$res.State,$res.Started,$res.VisibleMain,$res.InputIdle,$res.NormalToken,$res.SameInteractiveSession,$res.VisibleDialog,$res.ExitCode,$res.Win32Error,$present,$initialized,$backend,$draw,$identityFail,$sdlFail)
    if (!$res.Started) {throw "GUI_NOT_TESTED: $($res.State)"}
    if ($res.State -ne 'visible_window_idle' -or !$initialized -or !$backend -or !$draw) {$attempt=$false}
    Need (!(Get-Process -Name CrossDesk,crossdesk_service,crossdesk_session_helper -ErrorAction SilentlyContinue)) 'Fixture process remained; keep deny rules and refuse further test.'
    Need (!(Get-Service -Name CrossDeskService -ErrorAction SilentlyContinue)) 'Unexpected service registration; refuse further test.'
  }
  if (!$attempt) {throw 'GUI_NOT_VERIFIED: one or both archives lacked observed main-window/first-draw evidence.'}
  Write-Host 'PASS: both exact portable GUI binaries displayed their real main window with first draw, on ordinary disposable Windows user and denied network, not a stub or renderer-only test.'
} finally {
  # Do not remove deny rules if a fixture process unexpectedly remains.
  # The hosted VM itself is disposed at job end, not a real workstation.
  $left=Get-Process -Name CrossDesk,crossdesk_service,crossdesk_session_helper,crossdesk_privacy_cursor_helper -ErrorAction SilentlyContinue
  if (!$left) {foreach($rule in $rules){Remove-NetFirewallRule -PolicyStore PersistentStore -Name $rule -ErrorAction SilentlyContinue}}
  if ($createdUser -and !$left){Remove-LocalUser -Name $name -ErrorAction SilentlyContinue}
  $password=$null
}
