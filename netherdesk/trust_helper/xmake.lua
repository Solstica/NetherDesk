set_project("NetherDeskFirstRunRepair")
set_xmakever("3.1.1")
set_languages("c++20")
set_runtimes("MT")
add_rules("mode.release")
local source = path.absolute(path.join(os.projectdir(), "../../source"))
-- Use locked CrossDesk source and original trust/identity/ACL implementation.
add_requires("nlohmann_json 3.11.3", {system=false})
add_requires("openssl3 3.3.2", {system=false, configs={shared=false}})
target("NetherDesk-FirstRun-Repair")
    set_kind("binary")
    set_targetdir("out")
    add_files("fresh_trust_recovery.cpp",
              path.join(source,"apps/desktop/src/gui/runtime/trusted_devices.cpp"),
              path.join(source,"apps/desktop/src/gui/runtime/device_identity_store.cpp"),
              path.join(source,"apps/desktop/src/common/private_file.cpp"))
    add_includedirs(path.join(source,"apps/desktop/src/gui"),
                   path.join(source,"apps/desktop/src/common"),
                   path.join(source,"apps/desktop/src/config_center"))
    add_packages("nlohmann_json", "openssl3")
    add_syslinks("Advapi32", "Crypt32", "Ws2_32", "User32")
target_end()
