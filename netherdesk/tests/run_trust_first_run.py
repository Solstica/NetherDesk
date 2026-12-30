"""Linux regression using the actual upstream trust store, config loader and crypto."""
from pathlib import Path
import argparse
import subprocess
import tempfile
p = argparse.ArgumentParser()
p.add_argument("source", type=Path)
p.add_argument("json_include", type=Path)
p.add_argument("spdlog_include", type=Path)
p.add_argument("asio_include", type=Path)
a=p.parse_args()
root=a.source.resolve()
up=root/"apps/desktop/src";rtc=root/"deps/submodules/minirtc/src"
tests=Path(__file__).resolve().parent
inc=[a.json_include.resolve(),a.spdlog_include.resolve(),a.asio_include.resolve(),up,
     up/"common",up/"log",up/"autostart",up/"config_center",up/"gui",
     rtc/"api",rtc/"common",root/"libs/controller/include",tests.parent/"trust_helper"]
with tempfile.TemporaryDirectory() as tmp:
    exe=Path(tmp)/"trust-test"
    subprocess.run(["c++","-std=c++20","-ffunction-sections","-fdata-sections","-pthread",
      "-DCROSSDESK_PUBLIC_PROXY_WSS_PORT=9099",*["-I"+str(p) for p in inc],
      str(tests/"trust_first_run.cpp"),str(up/"config_center/config_center.cpp"),
      str(up/"config_center/proxy_settings.cpp"),str(up/"log/rd_log.cpp"),
      str(rtc/"rtc/address_api.cpp"),str(up/"gui/runtime/trusted_devices.cpp"),
      str(up/"gui/runtime/device_identity_store.cpp"),str(up/"common/private_file.cpp"),
      "-Wl,--gc-sections","-lcrypto","-o",str(exe)],check=True)
    subprocess.run([str(exe),tmp],check=True)

