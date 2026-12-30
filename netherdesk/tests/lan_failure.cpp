// SPDX-License-Identifier: GPL-3.0-only
#include "netherdesk_lan_failure.h"
#include <cassert>
#include <iostream>
#include <string_view>
using crossdesk::mobile_controller::NetherDeskLanFailure;
int main() {
    struct Row {std::string_view reason,code;};
    const Row rows[]={
        {"DirectPortUnreachable","tcp_unreachable"},
        {"ConnectionFailed: sensitive 10.125.182.16","tcp_or_tls_failed"},
        {"ConnectionTimeout","tcp_or_tls_failed"},{"IceConnectionTimeout","udp_negotiation_timeout"},
        {"UnsupportedNetworkPath","network_path_rejected"},{"NetworkPolicyFailed","network_path_rejected"},
        {"InvalidCertificate","identity_verification_failed"},{"HostKeyChanged","identity_verification_failed"},
        {"DnsTimeout","name_resolution_failed"},{"InvalidCredentials","credentials_rejected"},
        {"AuthenticationRateLimited","host_busy"},{"DtlsHandshakeFailed","secure_transport_failed"},
        {"InvalidSignal","incompatible_or_interrupted_handshake"},{"Timeout","handshake_timeout"},
        {"RemoteClosed","remote_closed"},{"ConnectionClosed","remote_closed"},
        {"PeerPreparationFailed","peer_preparation_failed"},
        {"arbitrary sensitive payload","unknown"},{"","unknown"}
    };
    for(auto x:rows) assert(NetherDeskLanFailure(x.reason)==x.code);
    std::cout<<"PASS: "<<std::size(rows)<<" fixed LAN failure classifications; no raw detail exported\n";
}
