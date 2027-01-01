#define MINIRTC_TURN_INLINE
#include "netherdesk_local_turn.h"
#include <cassert>
#include <iostream>

using namespace minirtc;
using nlohmann::json;

int main() {
  const int64_t now = IceUnixTime();
  const auto local = MakeLocalTurnOverride("turn:relay.example:3478?transport=udp",
      "fixture-user", "fixture-short-lived-secret", now + 900, now);
  assert(local && !local->tcp && !local->tls && local->host == "relay.example");
  const auto tcp = MakeLocalTurnOverride("turn:relay.example:3478?transport=tcp",
      "fixture-user", "fixture-short-lived-secret", now + 900, now);
  assert(tcp && tcp->tcp);
  const std::string nul("a\0b", 3);
  for (auto bad : {"stun:relay.example", "turns:relay.example",
                   "turn:username:pass@relay.example", "turn:host:0",
                   "turn:host:65536", "turn:host?transport=bogus", "turn:host/secret"}) {
    assert(!MakeLocalTurnOverride(bad, "u", "p", now + 900, now));
  }
  for (auto expiry : {now - 1, now, now + 5, now + 86401, INT64_MAX}) {
    assert(!MakeLocalTurnOverride("turn:relay.example", "u", "p", expiry, now));
  }
  assert(!MakeLocalTurnOverride("turn:relay.example", nul, "p", now + 60, now));
  assert(!MakeLocalTurnOverride("turn:relay.example", "u", "", now + 60, now));
  assert(!MakeLocalTurnOverride("turn:relay.example", "u", "x\ny", now + 60, now));
  assert(!MakeLocalTurnOverride("turn:relay.example", "u", std::string(513,'a'), now + 60, now));

  const json public_ticket = {{"version",1},{"id","01234567-abcd"},{"expires_at",now+180},
    {"servers",json::array({{{"urls","stun:stun.example:3478"}},
      {{"urls",json::array({"turn:public.example?transport=udp","turn:public.example?transport=tcp"})},
       {"username","public-issued-user"},{"credential","public-issued-secret"},{"expires_at",now+120}}})}};
  const auto original_json = public_ticket.dump();
  IceServerConfiguration original;
  assert(ParseIceServerConfiguration(public_ticket,original));
  assert(original.servers.size()==3 && !original.local_turn_override);
  original.path_cache_scope="public-signaling.example";
  original.path_cache_directory="fixture-data";
  auto selected = original;
  assert(ApplyLocalTurnOverride(selected,*local,MiniRtcTurnAutoUdpTcp,true,false,true,now));
  assert(selected.local_turn_override && selected.id == original.id);
  assert(selected.expires_at == original.expires_at);
  assert(selected.servers.size() == 2 && !selected.servers[0].turn);
  assert(selected.servers[0].host == original.servers[0].host);
  assert(selected.servers[1].host == "relay.example" && selected.servers[1].password == local->password);
  assert(selected.path_cache_scope.empty() && selected.path_cache_directory.empty());
  assert(original.servers.size() == 3 && !original.local_turn_override);
  assert(original.servers[1].host=="public.example" && public_ticket.dump()==original_json);
  assert(public_ticket.dump().find(local->password)==std::string::npos);
  // Forced/disabled mode, proxy, non-native peer or weakened SRTP must fail
  // atomically. Refusing the session is the caller's contract.
  auto refuse=[&](MiniRtcTurnMode mode,bool srtp,bool proxy,bool native,int64_t t){
    auto candidate=original;
    assert(!ApplyLocalTurnOverride(candidate,*local,mode,srtp,proxy,native,t));
    assert(candidate.servers.size()==3 && !candidate.local_turn_override);
    assert(candidate.servers[1].host=="public.example");
    assert(candidate.path_cache_scope=="public-signaling.example");
  };
  refuse(MiniRtcTurnDisabled,true,false,true,now);
  refuse(MiniRtcTurnForceTcp,true,false,true,now);
  refuse(MiniRtcTurnAutoUdpTcp,false,false,true,now);
  refuse(MiniRtcTurnAutoUdpTcp,true,true,true,now);
  refuse(MiniRtcTurnAutoUdpTcp,true,false,false,now);
  refuse(MiniRtcTurnAutoUdpTcp,true,false,true,now+176);
  refuse(MiniRtcTurnAutoUdpTcp,true,false,true,now+116);
  assert(!ApplyLocalTurnOverride(selected,*local,MiniRtcTurnAutoUdpTcp,true,false,true,now));
  auto selected_tcp=original;
  assert(ApplyLocalTurnOverride(selected_tcp,*tcp,MiniRtcTurnForceTcp,true,false,true,now));
  auto selected_udp=original;
  assert(ApplyLocalTurnOverride(selected_udp,*local,MiniRtcTurnForceUdp,true,false,true,now));
  auto nearly_expired=MakeLocalTurnOverride("turn:relay.example","u","p",now+7,now);
  assert(nearly_expired);
  auto expired=original;
  assert(!ApplyLocalTurnOverride(expired,*nearly_expired,MiniRtcTurnAutoUdpTcp,true,false,true,now+2));
  assert(!selected.Fresh(now+176));
  IceServerConfiguration unissued;
  assert(!ApplyLocalTurnOverride(unissued,*local,MiniRtcTurnAutoUdpTcp,true,false,true,now));

  // Same parser used by actual IceTransport; reject legacy video-only and
  // malformed/duplicate declarations before calling ICE.
  auto modern=ParseAudioDataSrtpCapability("v=0\r\na=x-minirtc-audio-data-srtp:1\r\n");
  auto legacy=ParseAudioDataSrtpCapability("v=0\r\n");
  auto malformed=ParseAudioDataSrtpCapability("a=x-minirtc-audio-data-srtp:2\r\n");
  auto duplicate=ParseAudioDataSrtpCapability("a=x-minirtc-audio-data-srtp:1\na=x-minirtc-audio-data-srtp:1\n");
  assert(modern && *modern && legacy && !*legacy && !malformed && !duplicate);
  assert(LocalTurnAcceptsSrtp(true,true,*modern));
  assert(!LocalTurnAcceptsSrtp(true,true,*legacy));
  assert(!LocalTurnAcceptsSrtp(true,false,*modern));
  assert(!LocalTurnAcceptsSrtp(false,true,*modern));
  std::cout<<"PASS: native local-only TURN policy, expiry, mode, no ticket mutation, full SRTP\n";
}
