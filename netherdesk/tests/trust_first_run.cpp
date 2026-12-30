// SPDX-License-Identifier: GPL-3.0-only
#include "config_center.h"
#include "runtime/netherdesk_trust_setup.h"
#include "runtime/trusted_devices.h"
#include "fresh_trust_recovery.h"
#include "private_file.h"
#include <cassert>
#include <fstream>
#include <iostream>

namespace fs=std::filesystem;
using namespace crossdesk;
static std::string Read(fs::path p) {
    std::ifstream s(p,std::ios::binary);return {std::istreambuf_iterator<char>(s),{}};
}
int main(int argc,char** argv){
    assert(argc==2);
    fs::path base(argv[1]);
    fs::create_directories(base/"new");
    {
        ConfigCenter cfg(base/"new/config.ini");
        assert(cfg.IsTrustedDevicesOnly()&&cfg.IsNetherDeskTrustSetupPending());
        ConfigCenter restart(base/"new/config.ini");
        assert(restart.IsTrustedDevicesOnly()&&restart.IsNetherDeskTrustSetupPending());
        auto first=InitializeNetherDeskTrustStore(&restart,base/"new/trusted-devices",base/"new");
        assert(first->List().empty()&&restart.IsTrustedDevicesOnly()&&!restart.IsNetherDeskTrustSetupPending());
        const auto publicKey=first->PublicKey();
        first.reset();
        ConfigCenter normal(base/"new/config.ini");
        assert(normal.IsTrustedDevicesOnly()&&!normal.IsNetherDeskTrustSetupPending());
        auto second=InitializeNetherDeskTrustStore(&normal,base/"new/trusted-devices",base/"new");
        assert(second->PublicKey()==publicKey&&second->List().empty());
    }
    // Simulate only a scratch fixture of the v1 deadlocked profile.
    fs::create_directories(base/"old/data");
    const auto old=base/"old/data";
    std::ofstream(old/"config.ini")<<"[Settings]\nenable_ip_direct=true\nip_direct_only=true\ntrusted_devices_only=true\n";
    const auto before=Read(old/"config.ini");
    ConfigCenter legacy(old/"config.ini");
    assert(!legacy.IsNetherDeskTrustSetupPending()&&legacy.IsTrustedDevicesOnly());
    bool refused=false;try { InitializeNetherDeskTrustStore(&legacy,old/"trusted-devices",old); }
    catch(...) {refused=true;}
    assert(refused&&!fs::exists(old/"trusted-devices/identity.json")&&!fs::exists(old/"trusted-devices/devices.json"));
    netherdesk::RestoreEmptyFirstRun(base/"old");
    const auto key=Read(old/"trusted-devices/identity.json");
    const auto devices=Read(old/"trusted-devices/devices.json");
    assert(!key.empty()&&!devices.empty());
    assert(InitializeNetherDeskTrustStore(&legacy,old/"trusted-devices",old)->List().empty());
    refused=false;try{netherdesk::RestoreEmptyFirstRun(base/"old");}catch(...){refused=true;}
    assert(refused&&key==Read(old/"trusted-devices/identity.json")&&devices==Read(old/"trusted-devices/devices.json"));
    // Verify an already-initialized identity whose list was removed still fails closed.
    fs::rename(old/"trusted-devices/devices.json",old/"saved-fixture-devices.json");
    refused=false;try { InitializeNetherDeskTrustStore(&legacy,old/"trusted-devices",old); }catch(...){refused=true;}
    assert(refused&&key==Read(old/"trusted-devices/identity.json"));
    refused=false;try{netherdesk::RestoreEmptyFirstRun(base/"old");}catch(...){refused=true;}
    assert(refused&&key==Read(old/"trusted-devices/identity.json"));
    std::cout<<"PASS: fresh restricted creation, persistent marker, restart same key, old fail-closed then explicit empty recovery, no existing material overwritten, missing-list rejection\n";
}

