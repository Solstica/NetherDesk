# NetherDesk Windows service security experiment

Separate development branch. The entire normal portable package, including the
service and helper, is retained. There is no attempt to change or circumvent
antivirus classification. CrossDesk and MiniRTC stay locked to the existing source
revisions. This does not certify the binaries as malware-free.

**Independent Microsoft Defender assessment: NOT_TESTED.** The previous
WAN-office CI service was quarantined by the user's Defender under
`Trojan:Win32/Wacatac.C!ml`. Do not restore that file or run it. Before even
launching this separate experimental package, scan the ZIP and every extracted
file with current Defender protection, preferably in an isolated Windows
environment. If any alert occurs, stop. Do not disable protection, add exclusions,
restore quarantined files or install a service. The binaries remain unsigned
development builds. Production distribution requires authenticated code signing,
dependency review, independent malware assessment and device tests.

## Security changes

- Service installation/start/repair and SYSTEM host/helper startup require
  protected local code and adjacent dependencies. Reject unverified owners,
  writable ACLs, junctions/reparse points and hardlinked binaries; do not
  automatically modify existing installation ACLs. Portable folders such as
  Desktop and Downloads cannot install this privileged service.
- Local IPC rejects remote clients, verifies OS-reported peer process, protected
  sibling image, token, session and user; reject unverified privileged requests.
  Ordinary logged-in desktop streaming/input remains on the existing path.
  Privileged requests require an already elevated administrator or SYSTEM host
  in the appropriate session; this does **not** grant elevation to ordinary
  clients. An ordinary GUI may not be able to inspect a SYSTEM service token;
  status then fails closed.
- Secure capture mappings/events are newly generated and authorized, with
  read/wait-only permissions for elevated administrators and ownership/lease
  checks. Unauthenticated shared secure frames are unavailable.
- Queued remote SAS requests bind to the admitted controller connection epoch,
  expire, and are rechecked immediately before dispatch. Native Windows policy
  must already allow SAS. No registry policy is written or temporarily weakened.
- Existing peer pairing, password admission, trusted-device/TLS/SRTP rules,
  Android controls and WAN experiment stay unchanged.

The normal GUI does not require installation of this optional privileged
service for ordinary logged-in desktop input and capture. Secure-desktop/UAC,
pre-login, elevated-window interaction and unattended service mode may be
unavailable in this conservative experiment. Do not elevate the portable GUI
or use a writable folder as privileged service deployment to work around that.
Service installation and unattended behavior require a separate protected
Windows integration and signing review before use.

## Test boundaries

The policy test exhausts abstract local-authority combinations and exercises
an actual queued-command guard without invoking Windows input. The Windows
fixture creates only synthetic nonexecutable files under its own temporary
test directory, verifies ACL/owner and hardlink rejection, and removes its
fixture. CI builds the unchanged full package, validates contents and publishes
hashes. Neither fixture executes the flagged artifact, installs the service,
captures a desktop, requests secure input nor scans the new package with an
independent Defender instance. No real Windows/Android remote session regression
or AV clearance is implied by passing tests.

Previous flagged service SHA-256:
`2f264da539a9b386d60e6d1010e33c1cce16a1c14badecd1a6eb955d39531b89`
(CI run 52871414050, overlay ac2abb2b98104d94bfa35a74bdc4b639d2c606d0).
A separate preceding developer build had identical machine code/imports and
differed in 13 timestamp bytes. That supports but does not prove a false
positive; the hardening addresses independent genuine security weaknesses.

For optional source/AV review use the exact provenance and hashes in
NETHERDESK-SOURCE.json and SHA256SUMS.txt. No sample was sent to any external
analysis service.
