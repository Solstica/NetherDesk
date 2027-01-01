"""Package only fresh, verified development artifacts plus matching source notices.

The upstream builders perform native/architecture verification. This script
also checks the files actually shipped, their hashes, and the source bases.
Never signs with production keys or runs the remote-control applications.
"""
import argparse
from copy import copy
import hashlib
import json
import os
from pathlib import Path
from shutil import copy2
import struct
import subprocess
import zipfile

OVERLAY = Path(__file__).resolve().parents[1]
LOCK = json.loads((OVERLAY / "netherdesk/upstream.json").read_text(encoding="utf-8"))
VERSION = "1.7.14-1"

def rev(path):
    sha = subprocess.check_output(["git", "-C", str(path), "rev-parse", "HEAD"], text=True).strip()
    if len(sha) != 40 or any(c not in "0123456789abcdef" for c in sha): raise ValueError("invalid revision")
    return sha

def provenance(source, platform):
    mini = source / LOCK["minirtc"]["path"]
    if rev(source) != LOCK["commit"] or rev(mini) != LOCK["minirtc"]["commit"]:
        raise ValueError("source base does not match lock file")
    overlay = rev(OVERLAY)
    if os.environ.get("GITHUB_SHA") and overlay != os.environ["GITHUB_SHA"]:
        raise ValueError("overlay checkout not equal to workflow SHA")
    workstation = (source/"apps/android/app/src/main/java/cn/crossdesk/mobile/RemoteFileDrop.java").is_file() and (source/"apps/android/app/src/main/java/cn/crossdesk/mobile/RemoteGameStick.java").is_file()
    office = platform == "windows" and (mini/"src/transport/netherdesk_office_relay.h").is_file()
    lowband = platform == "windows" and (mini/"src/transport/netherdesk_low_bandwidth_guard.h").is_file()
    padding_trace = platform == "windows" and (mini/"src/common/netherdesk_padding_trace.h").is_file()
    security = platform == "windows" and (source/"apps/desktop/src/platform/windows/service/netherdesk_service_security.h").is_file()
    private_turn = platform == "windows" and (mini/"src/ice/netherdesk_local_turn.h").is_file()
    input_recovery = platform == "windows" and (source/"apps/desktop/src/platform/windows/service/netherdesk_input_recovery.h").is_file()
    mode_pin = None
    if workstation and platform == "windows":
        mode_directory = Path(os.environ["NETHERDESK_MODE_OUTPUT"])
        mode_pin = json.loads((mode_directory/"MODE-LAUNCHER-PIN.json").read_bytes())
    return {
        **({"native_auto_menu": mode_pin} if mode_pin else {}),
        "kind": "NetherDesk development build (not CrossDesk official)",
        "platform": platform,
        "overlay_revision": overlay,
        "corresponding_source": f"https://github.com/Solstica/NetherDesk/tree/{overlay}",
        "rebuild": "python netherdesk/bootstrap.py source" + (" --keyboard-redirection --wan-office" if office else " --wan-experiment" if platform == "windows" else "") + (" --service-hardening" if security else "") + (" --low-bandwidth-office" if lowband else "") + (" --padding-trace" if padding_trace else "") + (" --input-recovery" if input_recovery else "") + (" --private-turn" if private_turn else ""),
        **({"rebuild": f"python netherdesk/materialize_workstation.py source --platform {platform}",
            "workstation": "combined confirmed file drop, completion-only Windows receipt, and game controls",
            "android_application_id": "cn.crossdesk.mobile.netherdeskworkgame",
            "android_pairing_identity": "new side-by-side installation; separate key; no old APK overwrite"} if workstation else {}),
        "crossdesk": LOCK["commit"],
        "minirtc": LOCK["minirtc"]["commit"],
        "sender_experiment": platform == "windows",
        **({"wan_office": "optional relay video budget, raw-frame admission and local trace"} if office else {}),
        **({"service_hardening": "protected deployment, local peer authorization, private secure-capture IPC, native SAS policy",
            "independent_defender": "NOT_TESTED"} if security else {}),
        **({"low_bandwidth_office": "opt-in fresh-feedback weak relay spatial cap; no GCC or authorization changes"} if lowband else {}),
        **({"private_turn": "explicit native local-only TURN, mandatory full SRTP and temporary vault credentials; real provider route NOT_TESTED"} if private_turn else {}),
        **({"integrated_profiles": "four independently selected media profiles, explicit TURN or external overlay route selection; opt-in numeric tracing"} if private_turn and input_recovery and padding_trace else {}),
        **({"input_recovery": "rollback new service mouse-down ownership on provably pre-injection admission denial; no privilege or safety guard changes"} if input_recovery else {}),
        **({"padding_trace": "aggregate sender padding, generation and matched feedback counters; no rate/queue policy changes; enable Office trace"} if padding_trace else {}),
        "version": VERSION,
        "signing": "unsigned application; upstream signed driver files unchanged" if platform == "windows" else "ephemeral Gradle debug key",
        "testing": "build-time file verification only, not Windows/Android hardware or network performance validation",
        "workflow_run": os.environ.get("GITHUB_RUN_ID"),
    }

def json_bytes(value):
    return (json.dumps(value, ensure_ascii=False, indent=2) + "\n").encode("utf-8")

def pe_arch(data):
    if len(data)<64 or data[:2]!=b"MZ": raise ValueError("missing PE DOS header")
    offset = struct.unpack_from("<I",data,0x3c)[0]
    if offset+6>len(data) or data[offset:offset+4]!=b"PE\0\0": raise ValueError("missing PE header")
    return struct.unpack_from("<H",data,offset+4)[0]

def package(source, output, platform):
    info = provenance(source,platform)
    output.mkdir(parents=True,exist_ok=False)
    if platform == "windows":
        # Upstream pkg.ps1 checks PE architecture, complete native DLL set,
        # signed driver component hashes and portable-vs-installer identity.
        original = source/"apps/desktop/scripts/windows"/f"crossdesk-win-x64-portable-{VERSION}.zip"
        binary = output/("NetherDesk-win-x64-workstation-dev.zip" if info.get("workstation") else "NetherDesk-win-x64-integrated-dev.zip" if info.get("integrated_profiles") else "NetherDesk-win-x64-input-recovery-dev.zip" if info.get("input_recovery") else "NetherDesk-win-x64-padding-trace-dev.zip" if info.get("padding_trace") else "NetherDesk-win-x64-low-bandwidth-office-dev.zip" if info.get("low_bandwidth_office") else "NetherDesk-win-x64-service-hardening-dev.zip" if info.get("service_hardening") else "NetherDesk-win-x64-dev.zip")
        required={"crossdesk.exe","slint_cpp.dll","wgc_plugin.dll","crossdesk_service.exe",
                  "crossdesk_session_helper.exe","crossdesk_privacy_cursor_helper.exe","crossdesk_privacy_window.dll",
                  "vdd/license.txt"}
        with zipfile.ZipFile(original) as src, zipfile.ZipFile(binary,"w",compression=zipfile.ZIP_DEFLATED) as dst:
            have={x.filename.replace("\\","/").lower():x.filename for x in src.infolist()}
            if not required<=have.keys(): raise ValueError(f"incomplete upstream portable ZIP: {required-have.keys()}")
            for name in required:
                if name.endswith((".exe",".dll")) and pe_arch(src.read(have[name]))!=0x8664:
                    raise ValueError(f"not x64: {name}")
            mode_bytes = None
            if info.get("workstation"):
                mode_directory = Path(os.environ["NETHERDESK_MODE_OUTPUT"])
                modes = mode_directory/"NetherDesk-Modes.exe"
                mode_bytes = modes.read_bytes()
                pin = info["native_auto_menu"]
                if pe_arch(mode_bytes) != 0x8664 or hashlib.sha256(mode_bytes).hexdigest() != pin["launcher_sha256"]:
                    raise ValueError("Unexpected native menu output")
                if hashlib.sha256(src.read(have["crossdesk.exe"])).hexdigest() != pin["target_crossdesk_sha256"]:
                    raise ValueError("Native menu not pinned to zipped client")
            # Do not extract or execute any inherited binary on the build runner.
            # ZipFile.writestr mutates ZipInfo (including header_offset). Never
            # pass it a ZipInfo owned by the source archive: keep its index readable.
            for item in src.infolist(): dst.writestr(copy(item),src.read(item))
            dst.writestr("NETHERDESK-SOURCE.json",json_bytes(info))
            for name in ("LICENSE","PRIVACY.md"): dst.write(source/name,name)
            dst.write(source/"deps/submodules/minirtc/LICENSE","MiniRTC-LICENSE.txt")
            dst.write(source/"deps/submodules/minirtc/THIRD_PARTY_NOTICES.md","MiniRTC-THIRD-PARTY-NOTICES.md")
            dst.write(OVERLAY/"netherdesk/TRY_DEV.md","TRY_DEV.md")
            dst.write(OVERLAY/"netherdesk/host-check.html","host-check.html")
            if info.get("workstation"):
                dst.writestr("NetherDesk-Modes.exe", mode_bytes)
                dst.write(mode_directory/"MODE-LAUNCHER-PIN.json","MODE-LAUNCHER-PIN.json")
                for name in ("WORKSTATION_INCREMENT.md", "FILE_DROP.md", "GAME_TOUCH.md"):
                    dst.write(OVERLAY/"netherdesk"/name,name)
            if info.get("private_turn"):
                dst.write(OVERLAY/"netherdesk/PRIVATE_TURN.md","PRIVATE_TURN.md")
                dst.write(OVERLAY/"netherdesk/Start-PrivateTurn.ps1","Start-PrivateTurn.ps1")
            if info.get("integrated_profiles"):
                for name in ("INTEGRATED_PROFILES.md", "NetherDesk-Profile.ps1",
                             "Start-NetherDesk.ps1", "Start-NetherDesk-Menu.cmd"):
                    dst.write(OVERLAY/"netherdesk"/name,name)
            if info.get("input_recovery"):
                dst.write(OVERLAY/"netherdesk/INPUT_RECOVERY.md","INPUT_RECOVERY.md")
                dst.write(OVERLAY/"netherdesk/summarize_input_log.py","summarize_input_log.py")
            if info.get("padding_trace"):
                dst.write(OVERLAY/"netherdesk/PACER_FEEDBACK_LOOP.md","PACER_FEEDBACK_LOOP.md")
            if info.get("low_bandwidth_office"):
                dst.write(OVERLAY/"netherdesk/LOW_BANDWIDTH.md","LOW_BANDWIDTH.md")
            if info.get("service_hardening"):
                dst.write(OVERLAY/"netherdesk/SERVICE_SECURITY.md","SERVICE_SECURITY.md")
            if info.get("wan_office"):
                dst.write(OVERLAY/"netherdesk/Start-WanOffice.ps1","Start-WanOffice.ps1")
                dst.write(OVERLAY/"netherdesk/WAN_OFFICE.md","WAN_OFFICE.md")
        # Reopen the finished archive; every member must pass CRC and the
        # packaged menu must still pin the actual shipped client (not a runner path).
        with zipfile.ZipFile(binary) as packed:
            corrupt = packed.testzip()
            if corrupt is not None:
                raise ValueError(f"corrupt final ZIP member: {corrupt}")
            if info.get("workstation"):
                if hashlib.sha256(packed.read(have["crossdesk.exe"])).hexdigest() != pin["target_crossdesk_sha256"]:
                    raise ValueError("Packaged client hash mismatch")
                if hashlib.sha256(packed.read("NetherDesk-Modes.exe")).hexdigest() != pin["launcher_sha256"]:
                    raise ValueError("Packaged native menu hash mismatch")
                if json.loads(packed.read("MODE-LAUNCHER-PIN.json")) != pin:
                    raise ValueError("Packaged native menu pin manifest mismatch")
    elif platform == "android":
        original = source/"apps/android/app/build/outputs/apk/debug/app-debug.apk"
        binary = output/("NetherDesk-android-arm64-workstation-test.apk" if info.get("workstation") else "NetherDesk-android-arm64-dev.apk")
        with zipfile.ZipFile(original) as apk:
            actual=json.loads(apk.read("assets/NETHERDESK-SOURCE.json"))
            if actual != info: raise ValueError("APK missing exact matching downstream provenance")
            library=apk.read("lib/arm64-v8a/libcrossdesk_android.so")
            if library[:6]!=b"\x7fELF\x02\x01" or struct.unpack_from("<H",library,18)[0]!=183:
                raise ValueError("APK does not contain the expected AArch64 library")
            if "assets/THIRD_PARTY_NOTICES.txt" not in apk.namelist(): raise ValueError("missing notices")
        copy2(original,binary)  # no post-signing APK mutations
    else:
        raise ValueError("invalid target")
    (output/"NETHERDESK-SOURCE.json").write_bytes(json_bytes(info))
    if info.get("workstation"):
        for name in ("WORKSTATION_INCREMENT.md", "FILE_DROP.md", "GAME_TOUCH.md"):
            copy2(OVERLAY/"netherdesk"/name, output/name)
    copy2(OVERLAY/"netherdesk/TRY_DEV.md", output/"TRY_DEV.md")
    copy2(OVERLAY/"netherdesk/host-check.html", output/"host-check.html")
    with binary.open("rb") as stream:
        digest=hashlib.file_digest(stream,"sha256").hexdigest()
    (output/"SHA256SUMS.txt").write_text(f"{digest}  {binary.name}\n",encoding="ascii")
    print(f"Verified output: {binary.name} ({binary.stat().st_size} bytes) SHA256 {digest}")

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("target",choices=["windows","android","android-source"])
    p.add_argument("--source",required=True,type=Path)
    p.add_argument("--output",type=Path)
    a=p.parse_args()
    if a.target=="android-source":
        out=a.source/"apps/android/app/src/main/assets"
        out.mkdir(parents=True,exist_ok=True)
        (out/"NETHERDESK-SOURCE.json").write_bytes(json_bytes(provenance(a.source,"android")))
    elif not a.output:
        p.error("--output is required for binary packaging")
    else:
        package(a.source,a.output,a.target)
if __name__=="__main__":
    main()
