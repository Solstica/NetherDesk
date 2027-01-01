# Read-only probes against exact prior CI artifacts; no remote host, services or drivers.
$ErrorActionPreference='Stop'
$root = Join-Path $env:RUNNER_TEMP 'NetherDesk Startup Check'
New-Item -ItemType Directory -Path $root | Out-Null
$inputs=@(
  @{Tag='input';Id='18382157458';Outer='7cbc24c0453a8476adcb9b2552935c77570ebfa41be2865a784346da9be7bab5';Inner='eb7e072a62b5076889eac183110c656ce03de5a625be369d3e467bd8d89e7581';Name='NetherDesk-win-x64-input-recovery-dev.zip'},
  @{Tag='integrated';Id='18383761692';Outer='2b5060aca1c697cddf005d41a87004515052459ccae2a14c96691b7c76e520c1';Inner='c9586f7abdef24d2a52bb3036520dc543e887ef3fcc878c04098deee513fa479';Name='NetherDesk-win-x64-integrated-dev.zip'}
)
function Invoke-Finite([string]$File,[string]$Arguments,[string]$Directory,[string[]]$InputLines=@(),[int]$Timeout=30000,[hashtable]$ExtraEnv=@{}) {
  $si=New-Object System.Diagnostics.ProcessStartInfo
  $si.FileName=$File
  $si.Arguments=$Arguments
  $si.WorkingDirectory=$Directory
  $si.UseShellExecute=$false
  $si.RedirectStandardInput=$true
  $si.RedirectStandardOutput=$true
  $si.RedirectStandardError=$true
  foreach ($key in $ExtraEnv.Keys) {$si.EnvironmentVariables[$key]=[string]$ExtraEnv[$key]}
  $p=[System.Diagnostics.Process]::Start($si)
  try {
    $out=$p.StandardOutput.ReadToEndAsync()
    $err=$p.StandardError.ReadToEndAsync()
    foreach ($line in $InputLines) {$p.StandardInput.WriteLine($line)}
    $p.StandardInput.Close()
    if (!$p.WaitForExit($Timeout)) {
      # Only the child created in this disposable CI fixture, never a user process.
      $p.Kill();$p.WaitForExit()
      return [pscustomobject]@{Code=-1;Hex='timeout';Output='';Error='timeout'}
    }
    # Avoid indefinite wait on any unexpected inherited pipe handle.
    if (!$out.Wait(3000) -or !$err.Wait(3000)) {throw 'Probe output pipe did not close.'}
    $hex=('{0:X8}' -f $p.ExitCode)
    return [pscustomobject]@{Code=$p.ExitCode;Hex=$hex;Output=$out.Result;Error=$err.Result}
  } finally {$p.Dispose()}
}
function Check($condition,[string]$message) {if (!$condition) {throw $message}}
$integrated=$null
foreach ($item in $inputs) {
  $dir=Join-Path $root $item.Tag
  New-Item -ItemType Directory -Path $dir | Out-Null
  $outer=Join-Path $dir 'artifact.zip'
  # The scoped CI token is passed to the repository REST API only; curl
  # drops Authorization on the storage redirect. Never print it.
  & curl.exe --fail --silent --show-error --location --max-time 120 --header "Authorization: Bearer $env:GH_TOKEN" --output $outer "https://api.github.com/repos/Solstica/NetherDesk/actions/artifacts/$($item.Id)/zip"
  Check ($LASTEXITCODE -eq 0) 'Read-only artifact retrieval failed.'
  Check ((Get-FileHash -LiteralPath $outer -Algorithm SHA256).Hash -ieq $item.Outer) 'Outer artifact mismatch.'
  Expand-Archive -LiteralPath $outer -DestinationPath (Join-Path $dir 'outer')
  $inner=Join-Path (Join-Path $dir 'outer') $item.Name
  Check ((Get-FileHash -LiteralPath $inner -Algorithm SHA256).Hash -ieq $item.Inner) 'Inner artifact mismatch.'
  $pkg=Join-Path $dir ('portable '+[char]0x6D4B+[char]0x8BD5)
  Expand-Archive -LiteralPath $inner -DestinationPath $pkg
  $exe=Join-Path $pkg 'CrossDesk.exe'
  # Review of main.cpp shows --service-help is a printing-only branch;
  # before any GUI, network, service or driver manipulation.
  $r=Invoke-Finite -File $exe -Arguments '--service-help' -Directory $root
  Write-Host ("{0} exact binary, service-help exit={1} (0x{2})" -f $item.Tag,$r.Code,$r.Hex)
  Check ($r.Code -eq 0 -and $r.Output.Contains('CrossDesk service management commands')) 'Exact executable failed read-only loader/CLI probe.'
  # Existing independent off-screen renderer probe; safe on a fresh runner.
  # It never starts a remote host. A headless runner may lack graphics.
  $r=Invoke-Finite -File $exe -Arguments '--slint-renderer-probe' -Directory $pkg
  Write-Host ("{0} native renderer probe: exit={1} (0x{2}); physical GPU NOT_TESTED" -f $item.Tag,$r.Code,$r.Hex)
  if ($item.Tag -eq 'integrated') {$integrated=$pkg}
}
# Real PowerShell and cmd launcher path, but a benign console stub replaces
# the executable only inside a separate temporary fixture. No remote program
# is started by the menu, and no user's configuration or environment is used.
$fixture=Join-Path $root ('launcher fixture '+[char]0x6D4B+[char]0x8BD5)
New-Item -ItemType Directory -Path $fixture | Out-Null
foreach ($name in @('Start-NetherDesk-Menu.cmd','Start-NetherDesk.ps1','NetherDesk-Profile.ps1')) {
  Copy-Item -LiteralPath (Join-Path $integrated $name) -Destination $fixture
}
$stub=@'
using System;
using System.IO;
public class Fixture {
  public static int Main() {
    string dir=AppDomain.CurrentDomain.BaseDirectory;
    string actual=Environment.CurrentDirectory;
    if (!String.Equals(Path.GetFullPath(dir).TrimEnd('\\'),Path.GetFullPath(actual).TrimEnd('\\'),StringComparison.OrdinalIgnoreCase)) return 2;
    string[] keys={"NETHERDESK_OFFICE_RELAY_KBPS","NETHERDESK_OFFICE_RELAY_QUEUE","NETHERDESK_OFFICE_TRACE","NETHERDESK_OFFICE_ENDPOINT","NETHERDESK_WAN_QUEUE","NETHERDESK_LOW_BW_OFFICE","NETHERDESK_PRIVATE_TURN_URL","NETHERDESK_PRIVATE_TURN_EXPIRY_UTC"};
    foreach (string key in keys) if (Environment.GetEnvironmentVariable(key)!=null) return 3;
    File.WriteAllText(Path.Combine(dir,"fixture-result.txt"),"baseline-auto-clean-cwd");
    return 0;
  }
}
'@
Add-Type -TypeDefinition $stub -Language CSharp -OutputAssembly (Join-Path $fixture 'CrossDesk.exe') -OutputType ConsoleApplication
$stale=@{}
foreach ($key in @('NETHERDESK_OFFICE_RELAY_KBPS','NETHERDESK_OFFICE_RELAY_QUEUE','NETHERDESK_OFFICE_TRACE','NETHERDESK_OFFICE_ENDPOINT','NETHERDESK_WAN_QUEUE','NETHERDESK_LOW_BW_OFFICE','NETHERDESK_PRIVATE_TURN_URL','NETHERDESK_PRIVATE_TURN_EXPIRY_UTC')) {$stale[$key]='synthetic-only'}
$ps=Join-Path $PSHOME 'powershell.exe'
$launcher=Join-Path $fixture 'Start-NetherDesk.ps1'
$result=Join-Path $fixture 'fixture-result.txt'
$r=Invoke-Finite -File $ps -Arguments ('-NoProfile -File "'+$launcher+'" -Mode Baseline') -Directory $root -ExtraEnv $stale
Write-Host ("Packaged PowerShell CLI exit={0}; {1}" -f $r.Code,$r.Output)
if ($r.Code -ne 0) {Write-Host $r.Error}
Check ($r.Code -eq 0) 'Packaged PowerShell CLI failed.'
Check ((Get-Content -LiteralPath $result -ErrorAction Stop) -eq 'baseline-auto-clean-cwd') 'CLI did not launch benign baseline stub.'
Remove-Item -LiteralPath $result
# Let the very short-lived console stub exit before another launch.
Start-Sleep -Milliseconds 500
$r=Invoke-Finite -File $env:ComSpec -Arguments '/d /c Start-NetherDesk-Menu.cmd' -Directory $fixture -InputLines @('1','1','n') -ExtraEnv $stale
Write-Host ("Packaged menu exit={0}; {1}" -f $r.Code,$r.Output)
if ($r.Code -ne 0) {Write-Host $r.Error}
Check ($r.Code -eq 0) 'Packaged menu failed.'
Check ((Get-Content -LiteralPath $result -ErrorAction Stop) -eq 'baseline-auto-clean-cwd') 'Menu did not launch benign baseline stub.'
Write-Host 'PASS exact archived executables loader/CLI check and real packaged CLI/menu launch with benign stub; no remote host or services started.'
