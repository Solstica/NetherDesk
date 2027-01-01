"""Regression test for the real workstation Windows repacker; no executable runs."""
from pathlib import Path
from tempfile import TemporaryDirectory
from unittest.mock import patch
import hashlib
import io
import json
import os
import struct
import sys
import zipfile

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import package_dev as pack

def sha(blob):
    return hashlib.sha256(blob).hexdigest()

def fake_pe(label):
    # A deliberately non-runnable header fixture, sufficient for the PE parser.
    body = bytearray(128)
    body[:2] = b"MZ"
    struct.pack_into("<I", body, 0x3c, 0x40)
    body[0x40:0x44] = b"PE\0\0"
    struct.pack_into("<H", body, 0x44, 0x8664)
    return bytes(body) + label * 23

def create(root):
    source = root / "source"
    overlay = root / "overlay"
    docs = overlay / "netherdesk"
    docs.mkdir(parents=True)
    archive = source / "apps/desktop/scripts/windows" / f"crossdesk-win-x64-portable-{pack.VERSION}.zip"
    archive.parent.mkdir(parents=True)
    mode_dir = root / "mode"
    mode_dir.mkdir()
    for name in ("TRY_DEV.md","host-check.html","WORKSTATION_INCREMENT.md","FILE_DROP.md","GAME_TOUCH.md",
                 "PRIVATE_TURN.md","Start-PrivateTurn.ps1","INTEGRATED_PROFILES.md",
                 "NetherDesk-Profile.ps1","Start-NetherDesk.ps1","Start-NetherDesk-Menu.cmd",
                 "INPUT_RECOVERY.md","summarize_input_log.py","PACER_FEEDBACK_LOOP.md",
                 "LOW_BANDWIDTH.md","SERVICE_SECURITY.md","Start-WanOffice.ps1","WAN_OFFICE.md"):
        (docs / name).write_text("synthetic notice", encoding="utf-8")
    for name in ("LICENSE","PRIVACY.md","deps/submodules/minirtc/LICENSE","deps/submodules/minirtc/THIRD_PARTY_NOTICES.md"):
        dest = source / name
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_text("synthetic notice", encoding="utf-8")
    # A valid ZIP with a harmless prepended marker and mixed compression ensures
    # the source and destination member offsets differ on every Python version.
    archive.write_bytes(b"SYNTHETIC ZIP PREFIX -- NOT AN EXECUTABLE\n" * 31)
    nested = io.BytesIO()
    with zipfile.ZipFile(nested, "w") as n:
        n.writestr("fixture-only.txt", "no driver files")
    payloads = {"vdd/license.txt": b"license" * 100, "CrossDesk.exe": fake_pe(b"client"),
                "slint_cpp.dll": fake_pe(b"slint"), "wgc_plugin.dll": fake_pe(b"wgc"),
                "crossdesk_service.exe": fake_pe(b"service"),
                "crossdesk_session_helper.exe": fake_pe(b"helper"),
                "crossdesk_privacy_cursor_helper.exe": fake_pe(b"cursor"),
                "crossdesk_privacy_window.dll": fake_pe(b"privacy"),
                "vdd/nested-fixture.zip": nested.getvalue()}
    with zipfile.ZipFile(archive, "a") as z:
        for index, (name, data) in enumerate(payloads.items()):
            info = zipfile.ZipInfo(name, date_time=(2026,12,28,1,2,4))
            info.compress_type = zipfile.ZIP_STORED if index % 2 == 0 else zipfile.ZIP_DEFLATED
            info.external_attr = 0o100644 << 16
            z.writestr(info, data)
    launcher = fake_pe(b"menu")
    (mode_dir / "NetherDesk-Modes.exe").write_bytes(launcher)
    pin = {"target_crossdesk_sha256": sha(payloads["CrossDesk.exe"]),
           "launcher_sha256": sha(launcher)}
    (mode_dir / "MODE-LAUNCHER-PIN.json").write_text(json.dumps(pin))
    info = {"workstation": True, "native_auto_menu": pin, "integrated_profiles": True,
            "private_turn": True, "input_recovery": True, "padding_trace": True,
            "low_bandwidth_office": True, "service_hardening": True, "wan_office": True}
    return source, overlay, archive, mode_dir, payloads, launcher, info

def expect_reject(source, root, label, info, field, reason):
    bad = dict(info, native_auto_menu=dict(info["native_auto_menu"], **{field: "0"*64}))
    with patch.object(pack, "provenance", return_value=bad):
        try:
            pack.package(source, root / label, "windows")
        except ValueError as error:
            assert reason in str(error), error
        else:
            raise AssertionError("Incorrect hash must fail before artifact delivery")
    assert not (root / label / "SHA256SUMS.txt").exists()

def main():
    with TemporaryDirectory() as tmp:
        root = Path(tmp)
        source, overlay, original, mode_dir, payloads, launcher, info = create(root)
        original_sha = sha(original.read_bytes())
        with patch.object(pack, "OVERLAY", overlay), patch.dict(os.environ, {"NETHERDESK_MODE_OUTPUT": str(mode_dir)}):
            with patch.object(pack, "provenance", return_value=info):
                pack.package(source, root / "out", "windows")
            final = root / "out/NetherDesk-win-x64-workstation-dev.zip"
            with zipfile.ZipFile(original) as src, zipfile.ZipFile(final) as dst:
                assert src.testzip() is None and dst.testzip() is None
                assert src.getinfo("CrossDesk.exe").header_offset != dst.getinfo("CrossDesk.exe").header_offset
                for name, data in payloads.items():
                    assert src.read(name) == dst.read(name) == data, name
                    assert src.getinfo(name).external_attr == dst.getinfo(name).external_attr, name
                    assert src.getinfo(name).date_time == dst.getinfo(name).date_time, name
                assert dst.read("NetherDesk-Modes.exe") == launcher
                assert json.loads(dst.read("NETHERDESK-SOURCE.json")) == info
                assert json.loads(dst.read("MODE-LAUNCHER-PIN.json")) == info["native_auto_menu"]
            assert sha(original.read_bytes()) == original_sha
            assert (root / "out/SHA256SUMS.txt").read_text().split()[0] == sha(final.read_bytes())
            expect_reject(source, root, "wrong-target", info, "target_crossdesk_sha256", "Native menu not pinned")
            expect_reject(source, root, "wrong-launcher", info, "launcher_sha256", "Unexpected native menu output")
        print("PASS: distinct ZIP offsets; source immutable, all original bytes and metadata preserved; final CRC and exact client/menu SHA; both wrong pins rejected")

if __name__ == "__main__":
    main()
