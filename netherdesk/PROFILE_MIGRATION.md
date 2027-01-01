# Portable data-copy ACL recovery (developer integrated build)

This does not fix the application's permissions checks by disabling them.
Windows Explorer copies may inherit destination ACLs; the application refuses
a private identity file unless all DACL allow entries belong to the current
user. The affected integrated EXE was verified via SHA and the user's log
contained this exact refusal before SDL initialization.

This local recovery is specific to the integrated package
7dfebd4f2d5858b5855be2b49f6c8905a7438f5d and a known complete sole profile
copy. It reads the source locally, refuses another user's ownership, reparse
points, hard links, alternate streams and missing required identity files.
It requires the existing trusted-only flag, the exact EXE hash, ordinary user,
and no CrossDesk processes or registered service. It never creates a new
identity or clears trust records. If any preflight fails, no new stage is
created. A private stage is created with current-user-only ACL at creation,
all file bytes are verified against the original, then the original data
directory is renamed to a backup without modifying its ACL or bytes, and the
stage moved into place. No data is deleted. No app, service, driver, firewall
or external connection is started or modified.

Use Windows PowerShell 5.1 under its existing execution policy, with a safe
local/backup means of accessing the PC. Only when you can safely exit all
CrossDesk/NetherDesk processes, use this script:

```powershell
powershell -NoProfile -File .\Migrate-NetherDeskData.ps1 -PortableRoot 'C:\Users\admin\Downloads\NetherDesk-win-x64-integrated-dev' -Apply
```

The result prints SUCCESS and the same-directory data.before-migration backup
name. Don't delete or share any backup. If it prints REFUSED/STOP, do not
change permissions, run elevated, or delete data; send only the status text.
The new ACL does not prove that the earlier broad-ACL copy was not changed by
another local principal. Before remote use, locally confirm the expected
trusted device list; the application still validates its stored data and
fails closed. The script does not launch the real host, and its test fixture
uses only synthetic files, not any actual credentials. The user-side GUI
remains unverified until a real successful start.
