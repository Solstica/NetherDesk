"""Linux host regression, with real ConfigCenter, MiniRTC parsers, and logger."""
import argparse
from pathlib import Path
import subprocess
import tempfile
p = argparse.ArgumentParser()
p.add_argument("source", type=Path, help="materialized CrossDesk/NetherDesk source")
p.add_argument("json_include", type=Path, help="nlohmann v3.11.3 single_include")
p.add_argument("spdlog_include", type=Path, help="spdlog v1.14.1 include")
p.add_argument("asio_include", type=Path, help="standalone asio 1.32.0 include")
args = p.parse_args()
root = args.source.resolve()
up = root / "apps/desktop/src"
rtc = root / "deps/submodules/minirtc/src"
inc = [args.asio_include.resolve(), args.json_include.resolve(), args.spdlog_include.resolve(), up, up/"common",
       up/"log", up/"autostart", up/"config_center", rtc/"api", rtc/"common",
       root/"libs/controller/include"]
with tempfile.TemporaryDirectory() as tmp:
    exe = Path(tmp) / "profile-test"
    subprocess.run(["c++", "-std=c++17", "-ffunction-sections", "-fdata-sections", "-pthread", "-DCROSSDESK_PUBLIC_PROXY_WSS_PORT=9099",
                    *["-I"+str(i) for i in inc], str(Path(__file__).with_name("profile.cpp")),
                    str(up/"config_center/config_center.cpp"), str(up/"config_center/proxy_settings.cpp"), str(up/"log/rd_log.cpp"),
                    str(rtc/"rtc/address_api.cpp"), "-Wl,--gc-sections", "-o", str(exe)], check=True)
    subprocess.run([str(exe), tmp], check=True)
print("PASS: read-only, creation, reopen, existing preferences")
