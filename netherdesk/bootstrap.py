"""Create a NEW full-source working tree from the locked upstream tag and this overlay."""
import argparse
import json
from pathlib import Path
import shutil
import subprocess
import sys

HERE = Path(__file__).resolve().parent
LOCK = json.loads((HERE / "upstream.json").read_text(encoding="utf-8"))

def git(cwd, *args, capture=False):
    return subprocess.run(["git", "-C", str(cwd), *map(str, args)], check=True,
                          stdout=subprocess.PIPE if capture else None, text=True).stdout

def build(dest, cache=None, wan_experiment=False, lan_diagnostics=False, keyboard_shortcuts=False, workstation_controls=False, keyboard_redirection=False, wan_office=False, service_hardening=False, low_bandwidth_office=False, padding_trace=False, input_recovery=False, private_turn=False):
    if private_turn and not (keyboard_redirection and wan_office and service_hardening and low_bandwidth_office):
        raise ValueError("private TURN requires the locked weak-relay and security baseline")
    if input_recovery and not (service_hardening and padding_trace):
        raise ValueError("input recovery requires the exact hardened padding trace baseline")
    if padding_trace and not low_bandwidth_office:
        raise ValueError("padding trace requires the locked weak-relay and security baseline")
    if low_bandwidth_office and not (wan_office and service_hardening):
        raise ValueError("low-bandwidth experiment requires WAN office and security hardening")
    if wan_experiment and wan_office:
        raise ValueError("choose one independent sender experiment")
    # Never update or remove an existing checkout. A failed run is inspectable.
    dest = dest.resolve()
    if dest == HERE or HERE in dest.parents or dest == HERE.parent:
        raise ValueError("choose a new directory outside the overlay's netherdesk/ folder")
    dest.mkdir(parents=False, exist_ok=False)
    git(dest, "init", "-q")
    git(dest, "remote", "add", "upstream", LOCK["url"])
    tag = "refs/tags/" + LOCK["tag"]
    # A complete fetch retains upstream history (no shallow clone).
    bundled = HERE.parent / "vendor/crossdesk"
    if cache is None and (bundled / ".git").exists():
        # A recursive checkout supplies a local source mirror. Shallow clones
        # may lack the tag/history, so fall back to the authoritative remote.
        probe = subprocess.run(["git", "-C", str(bundled), "rev-parse", "--verify", tag+"^{commit}"],
                               capture_output=True, text=True)
        if (probe.returncode == 0 and probe.stdout.strip() == LOCK["commit"]
            and git(bundled, "rev-parse", "--is-shallow-repository", capture=True).strip() == "false"):
            cache = bundled
    if cache and git(cache, "rev-parse", "--is-shallow-repository", capture=True).strip() != "false":
        raise ValueError("source cache must be a full clone")
    git(dest, "fetch", "--no-tags", str(cache.resolve()) if cache else "upstream", tag)
    if git(dest, "rev-parse", "FETCH_HEAD^{commit}", capture=True).strip() != LOCK["commit"]:
        raise ValueError("upstream tag no longer resolves to the locked commit")
    git(dest, "switch", "-c", "netherdesk-dev", LOCK["commit"])
    mini = LOCK["minirtc"]
    path = mini["path"]
    line = git(dest, "ls-tree", "HEAD", "--", path, capture=True).split()
    if line != ["160000", "commit", mini["commit"], path]:
        raise ValueError("unexpected MiniRTC gitlink")
    if git(dest, "config", "-f", ".gitmodules", "--get",
           "submodule."+path+".url", capture=True).strip() != mini["url"]:
        raise ValueError("unexpected MiniRTC URL")
    git(dest, "submodule", "update", "--init", "--recursive", "--depth", "1", "--", path)
    if git(dest/path, "rev-parse", "HEAD", capture=True).strip() != mini["commit"]:
        raise ValueError("wrong MiniRTC checkout")
    if wan_experiment:
        # Keep the submodule gitlink fixed and its downstream diff visible.
        git(dest/path,"apply","--check",HERE/"wan-queue.patch")
        git(dest/path,"apply","--index",HERE/"wan-queue.patch")
        header="src/transport/netherdesk_wan_admission.h"
        shutil.copy2(HERE/"wan_admission.h",dest/path/header)
        git(dest/path,"add","--",header)
    if wan_office:
        git(dest/path,"apply","--check",HERE/"wan-office.patch")
        git(dest/path,"apply","--index",HERE/"wan-office.patch")
        header="src/transport/netherdesk_office_relay.h"
        shutil.copy2(HERE/"office_relay.h",dest/path/header)
        git(dest/path,"add","--",header)
    if low_bandwidth_office:
        git(dest/path,"apply","--check",HERE/"low-bandwidth-office.patch")
        git(dest/path,"apply","--index",HERE/"low-bandwidth-office.patch")
        header="src/transport/netherdesk_low_bandwidth_guard.h"
        shutil.copy2(HERE/"low_bandwidth_guard.h",dest/path/header)
        git(dest/path,"add","--",header)
    if padding_trace:
        git(dest/path, "apply", "--check", HERE/"padding-trace.patch")
        git(dest/path, "apply", "--index", HERE/"padding-trace.patch")
    if private_turn:
        git(dest/path, "apply", "--check", HERE/"private-turn-minirtc.patch")
        git(dest/path, "apply", "--index", HERE/"private-turn-minirtc.patch")
    if lan_diagnostics or keyboard_shortcuts or workstation_controls or keyboard_redirection:
        git(dest,"apply","--check",HERE/"lan-diagnostics.patch")
        git(dest,"apply","--index",HERE/"lan-diagnostics.patch")
    if keyboard_shortcuts or workstation_controls or keyboard_redirection:
        git(dest,"apply","--check",HERE/"keyboard-shortcuts.patch")
        git(dest,"apply","--index",HERE/"keyboard-shortcuts.patch")
    if workstation_controls or keyboard_redirection:
        git(dest,"apply","--check",HERE/"workstation-controls.patch")
        git(dest,"apply","--index",HERE/"workstation-controls.patch")
    if keyboard_redirection:
        git(dest,"apply","--check",HERE/"keyboard-redirection.patch")
        git(dest,"apply","--index",HERE/"keyboard-redirection.patch")
    # Keep references but do not activate upstream CI, signing, sponsorship or release jobs.
    (dest/"upstream").mkdir()
    git(dest, "mv", ".github/workflows", "upstream/workflows")
    git(dest, "mv", ".github/FUNDING.yml", "upstream/FUNDING.yml")
    git(dest, "mv", "README.md", "README_CROSSDESK.md")
    patch = HERE/"first-run.patch"
    git(dest, "apply", "--check", patch)
    git(dest, "apply", "--index", patch)
    if service_hardening:
        git(dest, "apply", "--check", HERE/"service-hardening.patch")
        git(dest, "apply", "--index", HERE/"service-hardening.patch")
    if private_turn:
        git(dest, "apply", "--check", HERE/"private-turn-desktop.patch")
        git(dest, "apply", "--index", HERE/"private-turn-desktop.patch")
    if input_recovery:
        git(dest, "apply", "--check", HERE/"input-recovery.patch")
        git(dest, "apply", "--index", HERE/"input-recovery.patch")
    shutil.copy2(HERE.parent/"README.md", dest/"README.md")
    # Copy only tracked overlay files, not local test outputs, secrets or untracked additions.
    paths = git(HERE.parent, "ls-files", "-z", "--", "netherdesk", capture=True).split("\0")
    for rel in filter(None,paths):
        src, out = HERE.parent/rel, dest/rel
        out.parent.mkdir(parents=True,exist_ok=True)
        shutil.copy2(src,out)
    git(dest, "add", "--", "README.md", "netherdesk")
    print("Full source ready:", dest)
    print("Branch netherdesk-dev; downstream changes are staged for review, not published.")
    return dest

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("dest",type=Path,help="NEW directory; parent must exist")
    parser.add_argument("--upstream-cache",type=Path,help="optional trusted full clone containing the locked tag")
    parser.add_argument("--wan-experiment", action="store_true",
                        help="also apply the opt-in MiniRTC sender A/B patch")
    parser.add_argument("--lan-diagnostics", action="store_true",
                        help="apply Android LAN diagnostic fixes and side-by-side debug package")
    parser.add_argument("--keyboard-shortcuts", action="store_true", help="apply Android debug-only scoped Alt+Tab capture on top of LAN diagnostics")
    parser.add_argument("--workstation-controls", action="store_true", help="apply compact controls, manual clipboard default and three-state presence on top of keyboard experiment")
    parser.add_argument("--keyboard-redirection", action="store_true", help="apply generalized scoped keyboard redirection on top of the workstation controls")
    parser.add_argument("--wan-office", action="store_true", help="apply the opt-in TURN desktop office ceilings, queue guard, and local timing trace")
    parser.add_argument("--service-hardening", action="store_true", help="apply defensive Windows service authorization and protected deployment checks")
    parser.add_argument("--low-bandwidth-office", action="store_true", help="opt-in temporary weak-relay spatial ceiling and aggregate diagnostics")
    parser.add_argument("--padding-trace", action="store_true", help="aggregate trace-only sender/generation/feedback counters; no bitrate behavior change")
    parser.add_argument("--input-recovery", action="store_true", help="correct pre-injection service mouse denial bookkeeping only")
    parser.add_argument("--private-turn", action="store_true", help="explicit native ID private TURN trial; public ticket/full SRTP retained")
    args=parser.parse_args()
    try: build(args.dest,args.upstream_cache,args.wan_experiment,args.lan_diagnostics,args.keyboard_shortcuts,args.workstation_controls,args.keyboard_redirection,args.wan_office,args.service_hardening,args.low_bandwidth_office,args.padding_trace,args.input_recovery,args.private_turn)
    except (OSError,ValueError,subprocess.CalledProcessError) as e:
        print("Not materialized:",e,file=sys.stderr);return 1
    return 0
if __name__=="__main__": sys.exit(main())
