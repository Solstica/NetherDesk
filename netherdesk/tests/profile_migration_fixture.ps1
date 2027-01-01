$ErrorActionPreference='Stop'
. (Join-Path $PSScriptRoot 'Migrate-NetherDeskData.ps1')
$id=[System.Security.Principal.WindowsIdentity]::GetCurrent()
ND-Need (!( [System.Security.Principal.WindowsPrincipal]::new($id).IsInRole([System.Security.Principal.WindowsBuiltInRole]::Administrator))) 'Fixture must actually be a normal account.'
ND-InitializeNative
$root=Join-Path $PSScriptRoot 'fixture-data'
ND-NewPrivateDirectory $root
function New-Profile($name,$tag) {
  $p=Join-Path $root $name
  ND-NewPrivateDirectory $p
  ND-NewPrivateDirectory (Join-Path $p 'trusted-devices')
  ND-NewPrivateDirectory (Join-Path $p 'nested test')
  foreach($rel in @($NDRequired)+@('trusted-devices\identity.json.lock','nested test\preserved.bin')) {
    $text=if($rel -eq 'config.ini') {"[Settings]$([Environment]::NewLine)trusted_devices_only=true$([Environment]::NewLine)"} else {'synthetic-only-'+$tag+'-'+$rel}
    $bytes=[Text.Encoding]::UTF8.GetBytes($text)
    $f=[IO.FileStream]::new((Join-Path $p $rel),[IO.FileMode]::CreateNew,[System.Security.AccessControl.FileSystemRights]::FullControl,[IO.FileShare]::None,4096,[IO.FileOptions]::WriteThrough,(ND-NewSecurity $false))
    try{$f.Write($bytes,0,$bytes.Length);$f.Flush($true)}finally{$f.Dispose()}
  }
  return $p
}
function Probe($path,$type,$expected) {
  & (Join-Path $PSScriptRoot 'acl-probe.exe') $path $type $expected
  ND-Need ($LASTEXITCODE -eq 0) 'Native Windows ACL probe disagreed.'
}
function New-Portable($name,$tag) {
  $p=Join-Path $root $name
  ND-NewPrivateDirectory $p
  $d=New-Profile ('source '+[Guid]::NewGuid().ToString('N')) $tag
  [IO.Directory]::Move($d,(Join-Path $p 'data'))
  return $p
}
$new=New-Portable 'integrated portable' 'sole-copy'
$bad=Join-Path $new 'data'
$badFile=Join-Path $bad 'trusted-devices\devices.json'
$badServer=Join-Path $bad 'server_identities.json'
# Benign synthetic-only negative. No real application or real user data.
foreach($file in @($badFile,$badServer)){
  $acl=[IO.File]::GetAccessControl($file,[System.Security.AccessControl.AccessControlSections]::Access)
  $everyone=[System.Security.Principal.SecurityIdentifier]::new('S-1-1-0')
  $acl.AddAccessRule([System.Security.AccessControl.FileSystemAccessRule]::new($everyone,[System.Security.AccessControl.FileSystemRights]::Read,[System.Security.AccessControl.AccessControlType]::Allow))
  [IO.File]::SetAccessControl($file,$acl)
  Probe $file file refuse
}
$oldHash=@{};$oldAcl=@{}
foreach($x in @(ND-Inventory $bad)){
  $oldAcl[$x.Rel]=(Get-Acl -LiteralPath $x.Full).Sddl
  if(!$x.Directory){$oldHash[$x.Rel]=ND-ReadHash $x.Full}
}
$answer=ND-Transaction $new {}
ND-Need ($answer.Files -eq 7) 'File count changed.'
ND-Need (Test-Path -LiteralPath $answer.Backup) 'Original damaged data missing.'
Probe (Join-Path $answer.Backup 'trusted-devices\devices.json') file refuse
Probe (Join-Path $answer.Backup 'server_identities.json') file refuse
foreach($x in @(ND-Inventory (Join-Path $new 'data'))) {
  if($x.Directory){Probe $x.Full directory accept}
  else{Probe $x.Full file accept;ND-Need ((ND-ReadHash $x.Full) -ceq $oldHash[$x.Rel]) 'Copy bytes changed.'}
}
foreach($x in @(ND-Inventory $answer.Backup)) {
  ND-Need ((Get-Acl -LiteralPath $x.Full).Sddl -ceq $oldAcl[$x.Rel]) 'Original copy ACL was modified.'
  if(!$x.Directory){ND-Need ((ND-ReadHash $x.Full) -ceq $oldHash[$x.Rel]) 'Original copy bytes were modified.'}
}
function ExpectRefusal($root,[scriptblock]$action,[bool]$preflight) {
  $active=Join-Path $root 'data'
  $hash=ND-ReadHash (Join-Path $active 'secure_cache_v3.enc')
  $count=@(Get-ChildItem -LiteralPath $root -Directory | Where-Object Name -like 'data.before-migration-*').Count
  $stageCount=@(Get-ChildItem -LiteralPath $root -Directory | Where-Object Name -like 'data.protected-stage-*').Count
  $caught=$false
  try {$null=& $action}catch{$caught=$true}
  ND-Need $caught 'Expected refusal was missing.'
  ND-Need ((ND-ReadHash (Join-Path $active 'secure_cache_v3.enc')) -ceq $hash) 'Existing active data changed on refusal.'
  ND-Need (@(Get-ChildItem -LiteralPath $root -Directory | Where-Object Name -like 'data.before-migration-*').Count -eq $count) 'Refused transaction renamed original data.'
  if($preflight){ND-Need (@(Get-ChildItem -LiteralPath $root -Directory | Where-Object Name -like 'data.protected-stage-*').Count -eq $stageCount) 'Read-only preflight created stage.'}
}
$missing=New-Portable 'missing required file' 'missing'
Remove-Item -LiteralPath (Join-Path $missing 'data\server_identities.json')
ExpectRefusal $missing {ND-Transaction $missing {}} $true
# A failed last guard may retain a verified private stage, not overwrite data.
ExpectRefusal $new {ND-Transaction $new {throw 'synthetic process appeared'}} $false
$linked=New-Portable 'linked profile' 'link'
$null=New-Item -Path (Join-Path $linked 'data\hardcopy.bin') -ItemType HardLink -Target (Join-Path $linked 'data\nested test\preserved.bin')
ExpectRefusal $linked {ND-Transaction $linked {}} $true
$junction=New-Portable 'junction profile' 'junction'
$null=New-Item -Path (Join-Path $junction 'data\link') -ItemType Junction -Target (Join-Path $new 'data\nested test')
ExpectRefusal $junction {ND-Transaction $junction {}} $true
$ads=New-Portable 'alternate stream profile' 'ads'
Set-Content -LiteralPath (Join-Path $ads 'data\nested test\preserved.bin') -Stream 'synthetic-stream' -Value 'benign fixture only'
ExpectRefusal $ads {ND-Transaction $ads {}} $true
$foreign=New-Portable 'foreign owner profile' 'foreign'
$foreignPath=Join-Path $foreign 'data\foreign-owner.bin'
[IO.File]::Move((Join-Path $PSScriptRoot 'foreign-owner.bin'),$foreignPath)
ND-Need (!((Get-Acl -LiteralPath $foreignPath).GetOwner([System.Security.Principal.SecurityIdentifier]).Equals((ND-UserSid)))) 'Fixture foreign owner was not distinct.'
ExpectRefusal $foreign {ND-Transaction $foreign {}} $true
Write-Host 'PASS ordinary-user actual NTFS sole-copy migration: new strict ACLs/native checks, byte-identical full copy, sole original ACL/hash retained; missing required, guard, hardlink, junction, ADS and foreign-owner refusals.'
