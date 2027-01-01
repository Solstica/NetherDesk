# NetherDesk standalone profile recovery utility v2

This separate, inspectable .NET Framework Windows x64 console utility is
for the integrated developmental package pinned to 7dfebd4f2d5858b5855be2b49f6c8905a7438f5d.
It does not run PowerShell or other scripts, modify execution policy, change
the application's private ACL checks or request elevation. It uses ordinary
Windows APIs to create a secure copy of the current user's only local data
folder, byte-verify it, retain the original data directory with its original
ACLs, and activate the verified private copy. No identity, trust list,
credential, or configuration is regenerated. It performs no network I/O.

The first tool could preflight all source files but stop with
PathTooLongException while staging. Its long stage name increased every
leaf path by 49 characters. V2 gives the sibling stage, original backup and
failure retention directory 4-character noncolliding names (sXYZ, bXYZ,
fXYZ), exactly the length of "data". Thus no verified source path grows
merely because it is copied or renamed. Old partial stage directories and
all unrelated names are untouched. No system long-path policy change,
path aliases, junctions or special path prefix is used. If the original
source itself cannot be securely read, preflight still fails closed.

The tool checks the package EXE hash, current user ownership of profile
objects, local NTFS/ordinary account, presence of all required identity
files, trusted-only policy, no running CrossDesk or service registration,
no reparse points/hard links/alternate data streams, and hashes all source
and target content before activation. It refuses or retains copies on error.
It cannot establish that a previously shared ACL copy was not modified
before recovery. Inspect the trusted-device list locally before remote use.

Only when safe backup access is available, close CrossDesk normally. Scan
the downloaded utility with Microsoft Defender; stop at any detection or
application-control restriction. This is an **unsigned development utility**.
Never disable protections, change execution policy, or bypass a security block.

Double-click Migrate-NetherDeskData-v2.exe. It presents the default integrated
folder in Downloads, asks for explicit Y confirmation, and displays status.
Alternatively run:

```
Migrate-NetherDeskData-v2.exe --portable-root "C:\path\to\NetherDesk-win-x64-integrated-dev" --apply
```

SUCCESS indicates the protected copy is installed; keep the original
backup bXYZ printed by the tool (do not delete or share). REFUSED/STOP: stop,
preserve all folders, and share only the status text. This tool does not
launch CrossDesk and does not prove real device GUI startup/Defender status.
