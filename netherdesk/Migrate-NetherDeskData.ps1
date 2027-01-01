# NetherDesk 1.7.14-1: repair a portable data COPY without editing existing
# ACLs, identities or permissions of any other object. No networking/elevation.
# Run with Windows PowerShell 5.1 (normal execution policy), as the same user.
[CmdletBinding()]
param(
  [string]$PortableRoot=(Get-Location).Path,
  [switch]$Apply
)
$ErrorActionPreference='Stop'

function ND-Need($ok,[string]$message) {if (!$ok) {throw $message}}
function ND-UserSid {return [System.Security.Principal.WindowsIdentity]::GetCurrent().User}
function ND-PlainItem([string]$path) {
  $item=Get-Item -LiteralPath $path -Force -ErrorAction Stop
  ND-Need (($item.Attributes -band [IO.FileAttributes]::ReparsePoint) -eq 0) 'REFUSED: a reparse point or link was found.'
  if ($item.PSObject.Properties['LinkType']) {
    ND-Need ([string]::IsNullOrEmpty([string]$item.LinkType)) 'REFUSED: a symbolic or hard link was found.'
  }
  return $item
}
function ND-LocalPath([string]$path) {
  $full=[IO.Path]::GetFullPath($path).TrimEnd('\')
  ND-Need ($full -match '^[A-Za-z]:\\[^\\]') 'REFUSED: use a local, absolute NTFS path.'
  $drive=[IO.DriveInfo]::new([IO.Path]::GetPathRoot($full))
  ND-Need ($drive.DriveFormat -eq 'NTFS' -and $drive.DriveType -eq [IO.DriveType]::Fixed) 'REFUSED: a local fixed NTFS drive is required.'
  $p=$full
  while ($p) {
    $item=ND-PlainItem $p
    ND-Need $item.PSIsContainer 'REFUSED: expected a directory.'
    $p=[IO.Path]::GetDirectoryName($p)
  }
  return $full
}
function ND-Owned([string]$path) {
  $item=ND-PlainItem $path
  $acl=Get-Acl -LiteralPath $path
  ND-Need ($acl.GetOwner([System.Security.Principal.SecurityIdentifier]).Equals((ND-UserSid))) 'REFUSED: a source object is not owned by the current Windows user.'
  return $item
}
function ND-Private([string]$path,[bool]$requireProtected=$false) {
  $null=ND-Owned $path
  $acl=Get-Acl -LiteralPath $path
  $sid=ND-UserSid
  $rules=@($acl.GetAccessRules($true,$true,[System.Security.Principal.SecurityIdentifier]))
  ND-Need ($rules.Count -gt 0) 'REFUSED: private ACL missing.'
  foreach ($r in $rules) {
    ND-Need ($r.IdentityReference.Equals($sid) -and $r.AccessControlType -eq [System.Security.AccessControl.AccessControlType]::Allow) 'REFUSED: ACL includes another principal or non-allow rule.'
  }
  if ($requireProtected) {ND-Need $acl.AreAccessRulesProtected 'REFUSED: staging ACL is not protected.'}
}
function ND-NewSecurity([bool]$directory) {
  if ($directory) {$acl=[System.Security.AccessControl.DirectorySecurity]::new();$inherit=[System.Security.AccessControl.InheritanceFlags]'ContainerInherit,ObjectInherit'}
  else {$acl=[System.Security.AccessControl.FileSecurity]::new();$inherit=[System.Security.AccessControl.InheritanceFlags]::None}
  $sid=ND-UserSid
  $acl.SetOwner($sid)
  $acl.SetAccessRuleProtection($true,$false)
  $acl.AddAccessRule([System.Security.AccessControl.FileSystemAccessRule]::new($sid,[System.Security.AccessControl.FileSystemRights]::FullControl,$inherit,[System.Security.AccessControl.PropagationFlags]::None,[System.Security.AccessControl.AccessControlType]::Allow))
  return $acl
}
function ND-NewPrivateDirectory([string]$path) {
  ND-Need (!(Test-Path -LiteralPath $path)) 'REFUSED: staging path already exists.'
  $null=[IO.Directory]::CreateDirectory($path,(ND-NewSecurity $true))
  ND-Private $path $true
}
function ND-InitializeNative {
  if ('NDMigrationFileInfo' -as [type]) {return}
  Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
using Microsoft.Win32.SafeHandles;
public static class NDMigrationFileInfo {
  [StructLayout(LayoutKind.Sequential)] struct Info {
    public uint attrs,createdLow,createdHigh,accessLow,accessHigh,writeLow,writeHigh;
    public uint volume,sizeHigh,sizeLow,links,indexHigh,indexLow;
  }
  [DllImport("kernel32.dll",SetLastError=true)]
  static extern bool GetFileInformationByHandle(SafeFileHandle handle,out Info info);
  public static bool IsSingleRegular(SafeFileHandle handle) {
    Info i;
    return GetFileInformationByHandle(handle,out i) && i.links==1 && (i.attrs & 0x410)==0;
  }
}
'@
}
function ND-Inventory([string]$root) {
  ND-Need (ND-Owned $root).PSIsContainer 'REFUSED: source must be a directory.'
  $stack=[System.Collections.Generic.Stack[string]]::new()
  $stack.Push($root)
  while ($stack.Count) {
    $dir=$stack.Pop()
    foreach ($child in @(Get-ChildItem -LiteralPath $dir -Force -ErrorAction Stop)) {
      $item=ND-Owned $child.FullName
      $rel=$item.FullName.Substring($root.Length+1)
      ND-Need ($rel -and !$rel.Contains(':')) 'REFUSED: invalid relative path.'
      if ($item.PSIsContainer) {
        [pscustomobject]@{Rel=$rel;Full=$item.FullName;Directory=$true}
        $stack.Push($item.FullName)
      } else {
        $streams=@(Get-Item -LiteralPath $item.FullName -Stream * -ErrorAction Stop)
        ND-Need (@($streams | Where-Object {$_.Stream -ne ':$DATA' -and $_.Stream -ne '$DATA'}).Count -eq 0) 'REFUSED: a named data stream exists; no stream was discarded.'
        [pscustomobject]@{Rel=$rel;Full=$item.FullName;Directory=$false}
      }
    }
  }
}
$NDRequired=@('config.ini','trusted-devices\devices.json','trusted-devices\identity.json','server_identities.json','secure_cache_v3.enc')
function ND-CheckRequired([string]$source) {
  foreach ($rel in $NDRequired) {
    $p=Join-Path $source $rel
    ND-Need (Test-Path -LiteralPath $p -PathType Leaf) 'REFUSED: a required profile file is missing.'
    $null=ND-Owned $p
  }
  $trust=@(Get-Content -LiteralPath (Join-Path $source 'config.ini') | Where-Object {$_ -match '^\s*trusted_devices_only\s*='})
  ND-Need ($trust.Count -eq 1 -and $trust[0] -match '^\s*trusted_devices_only\s*=\s*(true|yes|1)\s*$') 'REFUSED: source does not explicitly keep trusted-device restrictions enabled.'
  # Source is the user's known Explorer copy. Its ACL may be broad; no
  # ownership, identity or ACL in the source is changed. The destination is
  # a newly created, byte-identical private copy. Trust policy stays enabled.
}
function ND-ReadHash([string]$path) {
  $f=[IO.File]::Open($path,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
  try {
    ND-Need ([NDMigrationFileInfo]::IsSingleRegular($f.SafeFileHandle)) 'REFUSED: source is not a single-link regular file.'
    $acl=$f.GetAccessControl()
    ND-Need ($acl.GetOwner([System.Security.Principal.SecurityIdentifier]).Equals((ND-UserSid))) 'REFUSED: open file owner differs.'
    $sha=[System.Security.Cryptography.SHA256]::Create()
    try {return [BitConverter]::ToString($sha.ComputeHash($f))} finally {$sha.Dispose()}
  } finally {$f.Dispose()}
}
function ND-CopyPrivateFile([string]$source,[string]$target) {
  $f=[IO.File]::Open($source,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
  try {
    ND-Need ([NDMigrationFileInfo]::IsSingleRegular($f.SafeFileHandle)) 'REFUSED: source is not a single-link regular file.'
    $acl=$f.GetAccessControl()
    ND-Need ($acl.GetOwner([System.Security.Principal.SecurityIdentifier]).Equals((ND-UserSid))) 'REFUSED: open source owner differs.'
    $dest=[IO.FileStream]::new($target,[IO.FileMode]::CreateNew,[System.Security.AccessControl.FileSystemRights]::FullControl,[IO.FileShare]::None,65536,[IO.FileOptions]::WriteThrough,(ND-NewSecurity $false))
    try {$f.CopyTo($dest);$dest.Flush($true)} finally {$dest.Dispose()}
    $f.Position=0
    $sha=[System.Security.Cryptography.SHA256]::Create()
    try {$hash=[BitConverter]::ToString($sha.ComputeHash($f))} finally {$sha.Dispose()}
    ND-Private $target $true
    ND-Need ((ND-ReadHash $target) -ceq $hash) 'REFUSED: destination bytes differ from source.'
    return $hash
  } finally {$f.Dispose()}
}
function ND-Verify([string]$root,$inventory,$hashes,[bool]$private) {
  if($private){ND-Private $root $true}
  $now=@(ND-Inventory $root)
  ND-Need ($now.Count -eq $inventory.Count) 'REFUSED: profile tree changed during copy.'
  $map=@{}
  foreach($entry in $inventory){ND-Need (!$map.ContainsKey($entry.Rel)) 'REFUSED: duplicate relative names.';$map[$entry.Rel]=$entry.Directory}
  foreach($entry in $now){
    ND-Need ($map.ContainsKey($entry.Rel) -and $map[$entry.Rel] -eq $entry.Directory) 'REFUSED: profile tree changed.'
    if($private){ND-Private $entry.Full $true}
    if(!$entry.Directory){ND-Need ((ND-ReadHash $entry.Full) -ceq $hashes[$entry.Rel]) 'REFUSED: profile content changed.'}
  }
}
function ND-Stopped {
  ND-Need (!(Get-Process -Name CrossDesk,crossdesk_service,crossdesk_session_helper,crossdesk_privacy_cursor_helper -ErrorAction SilentlyContinue)) 'REFUSED: a CrossDesk process is running. Nothing was stopped.'
  ND-Need (!(@(Get-CimInstance Win32_Service -Filter "Name='CrossDeskService'" -ErrorAction Stop).Count)) 'REFUSED: CrossDeskService exists. No service was changed.'
}
function ND-Transaction([string]$root,[scriptblock]$beforeSwap) {
  ND-InitializeNative
  $root=ND-LocalPath $root
  $target=Join-Path $root 'data'
  ND-Need (Test-Path -LiteralPath $target -PathType Container) 'REFUSED: expected existing data; no first-run recreation.'
  $null=ND-Owned $target
  $source=ND-LocalPath $target
  # User explicitly confirmed this is the complete sole Explorer copy. Never
  # recreate an identity or try to adopt an object belonging to another user.
  ND-CheckRequired $source
  $entries=@(ND-Inventory $source)
  # Read-only preflight all bytes/owner/regular single-link file handles before
  # creating even the staging copy. Verify again after copying.
  $originalHashes=@{}
  foreach($entry in $entries | Where-Object {!$_.Directory}) {
    ND-Need (!$originalHashes.ContainsKey($entry.Rel)) 'REFUSED: duplicate file path.'
    $originalHashes[$entry.Rel]=ND-ReadHash $entry.Full
  }
  ND-Verify $source $entries $originalHashes $false
  Write-Host ('PREFLIGHT: current user owns all objects, regular complete profile; '+$originalHashes.Count+' file hashes recorded locally.')
  $suffix=[Guid]::NewGuid().ToString('N')
  $stage=Join-Path $root ('data.protected-stage-'+$suffix)
  $backup=Join-Path $root ('data.before-migration-'+$suffix)
  $failed=Join-Path $root ('data.failed-stage-'+$suffix)
  $hashes=@{}
  ND-NewPrivateDirectory $stage
  Write-Host 'STAGING: copying into new current-user-only files; existing data remains untouched.'
  foreach($entry in $entries | Where-Object Directory | Sort-Object {$_.Rel.Length}) {
    ND-NewPrivateDirectory (Join-Path $stage $entry.Rel)
  }
  foreach($entry in $entries | Where-Object {!$_.Directory}) {
    ND-Need (!$hashes.ContainsKey($entry.Rel)) 'REFUSED: duplicate file path.'
    $hashes[$entry.Rel]=ND-CopyPrivateFile $entry.Full (Join-Path $stage $entry.Rel)
    ND-Need ($hashes[$entry.Rel] -ceq $originalHashes[$entry.Rel]) 'REFUSED: source changed after preflight.'
  }
  ND-Verify $source $entries $hashes $false
  ND-Verify $stage $entries $hashes $true
  & $beforeSwap
  ND-Need (!(Test-Path -LiteralPath $backup)) 'REFUSED: backup path exists.'
  Write-Host ("VERIFIED: {0} file hashes match; all destination ACLs private. Activating without overwriting previous data." -f $hashes.Count)
  [IO.Directory]::Move($target,$backup)
  $installed=$false
  try {
    [IO.Directory]::Move($stage,$target)
    $installed=$true
    ND-Verify $target $entries $hashes $true
  } catch {
    # Never overwrite or delete either tree, even on rollback.
    if($installed -and (Test-Path -LiteralPath $target)){[IO.Directory]::Move($target,$failed)}
    if(!(Test-Path -LiteralPath $target)){[IO.Directory]::Move($backup,$target)}
    throw
  }
  Write-Host ('SUCCESS: protected copy activated; original data kept as '+[IO.Path]::GetFileName($backup))
  return [pscustomobject]@{Backup=$backup;Files=$hashes.Count;Directories=@($entries|Where-Object Directory).Count}
}
if ($MyInvocation.InvocationName -ne '.') {
  try {
    ND-Need ($PSVersionTable.PSEdition -eq 'Desktop' -and $PSVersionTable.PSVersion.Major -eq 5) 'REFUSED: use Windows PowerShell 5.1 under its existing security policy.'
    $id=[System.Security.Principal.WindowsIdentity]::GetCurrent()
    ND-Need (!( [System.Security.Principal.WindowsPrincipal]::new($id).IsInRole([System.Security.Principal.WindowsBuiltInRole]::Administrator))) 'REFUSED: run as your usual non-elevated Windows user.'
    ND-Need $Apply 'REFUSED: explicit -Apply is required; no changes made.'
    $root=ND-LocalPath $PortableRoot
    $program=Join-Path $root 'CrossDesk.exe'
    ND-Need ((Get-FileHash -LiteralPath $program -Algorithm SHA256).Hash -ieq 'f0022aba4cfb5e987ad5d708458ca496610f25e5eabcf8e22fdb9223944abfa9') 'REFUSED: this repair is pinned to the integrated developer package.'
    ND-Stopped
    $result=ND-Transaction $root {ND-Stopped}
    Write-Host 'No program, service, driver, remote connection or identity was started or changed.'
    Write-Host 'Keep the backup. Prior shared ACLs mean earlier changes cannot be ruled out; inspect the existing trusted device list locally before allowing remote access.'
  } catch {
    # Avoid printing secret-file contents or full traces. Existing data and any
    # stage/backup directories are retained on failures.
    $msg=$_.Exception.Message
    if($msg.StartsWith('REFUSED: ')){Write-Host $msg}
    else{Write-Host ("STOP: {0}; HRESULT=0x{1:X8}. Original data or its named backup has not been deleted." -f $_.Exception.GetType().Name,$_.Exception.HResult)}
    exit 1
  }
}
