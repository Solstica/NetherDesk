// SPDX-License-Identifier: GPL-3.0-only
#include "netherdesk_service_policy.h"
#include "service_query_worker.h"
#include <cassert>
#include <atomic>
#include <cstdlib>
#include <chrono>
#include <iostream>
#include <thread>
using namespace crossdesk::service_security;
using namespace std::chrono_literals;

int main() {
  unsigned checked = 0;
  for (auto role : {Role::unknown, Role::client, Role::service, Role::helper}) {
    for (unsigned bits = 0; bits < 128; ++bits) {
      Principal p{role, bool(bits&1), bool(bits&2), bool(bits&4), bool(bits&8),
                  bool(bits&16), bool(bits&32), bool(bits&64)};
      for (auto op : {Operation::status, Operation::input, Operation::rdp_handoff,
                      Operation::helper_status, Operation::helper_input, Operation::capture}) {
        const bool result = Allow(p, op);
        if (!p.verified_image || !p.live || role == Role::unknown) assert(!result);
        if (result && op != Operation::status) {
          assert(p.system || p.elevated_admin);
          if (op == Operation::rdp_handoff) assert(role == Role::client && p.session_owner);
          if (op == Operation::input || op == Operation::capture)
            assert(role == Role::client && p.active_console && (p.system || p.session_owner));
          if (op == Operation::helper_input || op == Operation::helper_status)
            assert(role == Role::service && p.system && p.service_session);
        }
        ++checked;
      }
    }
  }
  Principal desktop{Role::client, true, true, false, false, true, true, false};
  assert(Allow(desktop, Operation::status));
  assert(!Allow(desktop, Operation::input));
  assert(!Allow(desktop, Operation::capture));
  assert(!Allow(desktop, Operation::rdp_handoff));
  desktop.elevated_admin = true;
  assert(Allow(desktop, Operation::input) && Allow(desktop, Operation::capture));
  desktop.active_console = false;
  assert(!Allow(desktop, Operation::input) && !Allow(desktop, Operation::capture));
  assert(Allow(desktop, Operation::rdp_handoff));
  Principal svc{Role::service, true, true, true, false, false, false, true};
  assert(Allow(svc, Operation::helper_status) && Allow(svc, Operation::helper_input));
  assert(!Allow(svc, Operation::capture) && !Allow(svc, Operation::input));
  for (unsigned k=0; k<8; ++k) {
    assert(!AllowsServiceSas(false,k));
    assert(AllowsServiceSas(true,k)==(k==1||k==3));
  }

  // Exercise actual queue gate, never call a Windows service or input API.
  std::atomic<int> calls{0};
  crossdesk::ServiceQueryWorker worker([&](const std::string&) {
    ++calls;
    return crossdesk::ServiceQueryResult{"", "called", false};
  });
  const auto result = [&] {
    for (int i=0; i<200; ++i) {
      if (auto got=worker.Take()) return *got;
      std::this_thread::sleep_for(5ms);
    }
    std::abort();
  };
  worker.RequestSas([] { return false; });
  assert(result().response.find("service_authorization_expired") != std::string::npos);
  assert(calls == 0);
  worker.RequestSas([] { return true; });
  assert(result().response == "called");
  assert(calls == 1);
  std::cout << "Passed " << checked << " authorization combinations, native SAS policy, queue dispatch guards\n";
}
