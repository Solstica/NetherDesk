// SPDX-License-Identifier: GPL-3.0-only
// Actual production RemoteInputDispatcher, RemoteMouseButtons and mask policy.
// Only the Windows OS injection and IPC results are inert fixture callbacks.
#include "netherdesk_input_recovery.h"
#include "remote_input_dispatcher.h"
#include "remote_mouse_buttons.h"
#include <atomic>
#include <cassert>
#include <chrono>
#include <future>
#include <iostream>
#include <thread>
#include <vector>
using namespace crossdesk;
using namespace std::chrono_literals;

static RemoteAction Button(MouseFlag flag) {
  RemoteAction a{};
  a.type = ControlType::mouse;
  a.m = {};
  a.m.flag = flag;
  return a;
}
static RemoteAction KeyAction(int n) {
  RemoteAction a{};
  a.type = ControlType::keyboard;
  a.k = {};
  a.k.key_value = n;
  return a;
}
template <class F> static void Wait(F f) {
  const auto deadline = std::chrono::steady_clock::now() + 5s;
  while (!f() && std::chrono::steady_clock::now() < deadline) std::this_thread::sleep_for(2ms);
  assert(f());
}
static void PushSync(RemoteInputDispatcher& d, const RemoteAction& a, InputOutcome expected) {
  auto promise=std::make_shared<std::promise<InputOutcome>>();
  auto future=promise->get_future();
  assert(d.Push("trusted-fixture", a, [promise](auto outcome){promise->set_value(outcome);})
         == RemoteInputDispatcher::Result::queued);
  assert(future.wait_for(5s)==std::future_status::ready);
  assert(future.get()==expected);
}

struct Fixture {
  RemoteMouseButtons buttons;
  std::atomic<bool> local_ordinary{false};
  std::atomic<bool> can_release{false};
  std::atomic<bool> uncertain_service_down{false};
  std::atomic<bool> local_initial_down{false};
  std::atomic<unsigned> service_mask{0}, local_mask{0};
  std::atomic<unsigned> cleanup_calls{0}, service_release_attempts{0}, key_calls{0};
  std::vector<int> applied_keys; // read only after callback/future synchronization
  const bool legacy_policy;
  RemoteInputDispatcher dispatcher;
  explicit Fixture(bool legacy=false) : legacy_policy(legacy), dispatcher(
    [this](const std::string& id,const RemoteAction& a) {
      if(a.type==ControlType::keyboard) {
        // Service denial / wrong desktop cannot be bypassed by the fix.
        if(!local_ordinary.load()) return InputOutcome::failed;
        applied_keys.push_back(a.k.key_value);++key_calls;
        return InputOutcome::applied;
      }
      assert(a.type==ControlType::mouse);
      return buttons.Apply(id,a.m.flag,[&] {
        const auto bit=1u<<MouseButtonIndex(a.m.flag);
        if(!IsMouseButtonUp(a.m.flag)) {
          if(local_initial_down.load()) {local_mask.fetch_or(bit);return InputOutcome::applied;}
          // Fixture models new-down bookkeeping around the real helper.
          unsigned previous=service_mask.fetch_or(bit);
          const auto error=uncertain_service_down.load() ? "pipe_read_failed" : "service_input_denied";
          // The counterfactual models only the missing case in the prior code.
          service_mask=legacy_policy && std::string_view(error)=="service_input_denied"
              ? previous | bit : ServiceMouseDownMaskAfterReply(previous,bit,error);
        }
        return InputOutcome::failed;
      });
    },
    [this](const std::string& id){return Release(id,kAllMouseButtons);},
    {},{},[this](const std::string& id,unsigned mask){return Release(id,mask);}) {
      dispatcher.Connect("trusted-fixture");
  }
  InputOutcome Release(const std::string& id,unsigned mask) {
    bool ok=buttons.ReleaseController(id,[this](unsigned observed) {
      unsigned released=observed;
      if(service_mask.load()&observed) {
        ++service_release_attempts;
        if(can_release.load()) service_mask.fetch_and(~observed);
        else released&=~service_mask.load();
      }
      if(local_mask.load()&observed) {
        if(can_release.load()) local_mask.fetch_and(~observed);
        else released&=~local_mask.load();
      }
      return released;
    },mask);
    ++cleanup_calls;
    return ok?InputOutcome::applied:InputOutcome::failed;
  }
  ~Fixture(){dispatcher.Stop();}
};

int main() {
  // Every possible prior five-bit button mask and attempted single button.
  // Pre-injection denials roll back only new attempts, never earlier presses.
  constexpr std::string_view safe[]={"service_input_denied","pipe_unavailable",
      "pipe_connect_failed","unknown_command","invalid_mouse_flag"};
  constexpr std::string_view ambiguous[]={"","pipe_read_failed","pipe_write_failed",
      "timeout","invalid_response","service_client_denied","secure_input_helper_not_ready",
      "secure_input_not_active","input_partial","unrecognized"};
  for(unsigned prev=0;prev<=kAllMouseButtons;++prev) {
    for(unsigned i=0;i<kMouseButtonCount;++i) {
      unsigned bit=1u<<i;
      for(auto err:safe) assert(ServiceMouseDownMaskAfterReply(prev,bit,err)==prev);
      for(auto err:ambiguous) assert(ServiceMouseDownMaskAfterReply(prev,bit,err)==(prev|bit));
    }
  }

  // Counterfactual prior bookkeeping: merely receiving the pre-injection
  // denial invents a service button. The real unmodified dispatcher then
  // keeps retrying release and blocks even a normal-window key.
  {
    Fixture f(true);
    PushSync(f.dispatcher,Button(left_down),InputOutcome::failed);
    assert(f.service_mask==1); // no IPC actually ran
    PushSync(f.dispatcher,Button(left_up),InputOutcome::failed);
    Wait([&]{return f.cleanup_calls>0;});
    f.local_ordinary=true;
    assert(f.dispatcher.Push("trusted-fixture",KeyAction(10))==RemoteInputDispatcher::Result::queued);
    std::this_thread::sleep_for(250ms);
    assert(f.key_calls==0 && f.service_release_attempts>0 &&
           !f.dispatcher.CanContinueInput("trusted-fixture"));
    // End the test by allowing the inert fixture to acknowledge release; this
    // is never used as a production workaround.
    f.can_release=true;
    Wait([&]{return f.key_calls==1;});
  }

  // New down refused before any IPC. No actual or uncertain native button
  // exists, so cleanup completes without attempting protected service input.
  for(auto down:{left_down,right_down,middle_down,back_down,forward_down}) {
    Fixture f;
    auto up=kMouseButtonUps[MouseButtonIndex(down)];
    PushSync(f.dispatcher,Button(down),InputOutcome::failed);
    assert(f.service_mask.load()==0);
    PushSync(f.dispatcher,Button(up),InputOutcome::failed);
    Wait([&]{return f.cleanup_calls.load()>0&&f.dispatcher.CanContinueInput("trusted-fixture");});
    assert(f.service_release_attempts.load()==0);
    // While target remains elevated input is still denied.
    PushSync(f.dispatcher,KeyAction(1),InputOutcome::failed);
    f.local_ordinary=true;
    PushSync(f.dispatcher,KeyAction(2),InputOutcome::applied);
    assert(f.key_calls==1);
  }

  // Ambiguous service down retains ownership, even when a later repeated
  // down is explicitly denied. No later input may overtake failed cleanup.
  {
    Fixture f;f.uncertain_service_down=true;
    PushSync(f.dispatcher,Button(left_down),InputOutcome::failed);
    assert(f.service_mask==1);
    f.uncertain_service_down=false;
    PushSync(f.dispatcher,Button(left_down),InputOutcome::failed);
    assert(f.service_mask==1);
    PushSync(f.dispatcher,Button(left_up),InputOutcome::failed);
    Wait([&]{return f.cleanup_calls.load()>0;});
    assert(!f.dispatcher.CanContinueInput("trusted-fixture"));
    f.local_ordinary=true;
    assert(f.dispatcher.Push("trusted-fixture",KeyAction(3))==RemoteInputDispatcher::Result::queued);
    assert(f.dispatcher.Push("trusted-fixture",KeyAction(4))==RemoteInputDispatcher::Result::queued);
    std::this_thread::sleep_for(250ms);
    assert(f.key_calls==0&&f.service_mask==1&&f.service_release_attempts>0);
    f.can_release=true;
    Wait([&]{return f.key_calls==2;});
    assert(f.service_mask==0&&f.dispatcher.CanContinueInput("trusted-fixture"));
    assert((f.applied_keys==std::vector<int>{3,4}));
  }
  // A real local button still requires verified release after a focus change;
  // the service's rejected down must not be used as evidence of local release.
  {
    Fixture f;f.local_initial_down=true;
    PushSync(f.dispatcher,Button(left_down),InputOutcome::applied);
    f.local_initial_down=false;
    PushSync(f.dispatcher,Button(left_down),InputOutcome::failed);
    assert(f.local_mask==1&&f.service_mask==0);
    PushSync(f.dispatcher,Button(left_up),InputOutcome::failed);
    Wait([&]{return f.cleanup_calls>0;});
    assert(!f.dispatcher.CanContinueInput("trusted-fixture"));
    f.local_ordinary=true;
    assert(f.dispatcher.Push("trusted-fixture",KeyAction(5))==RemoteInputDispatcher::Result::queued);
    std::this_thread::sleep_for(250ms);
    assert(f.key_calls==0&&f.local_mask==1);
    f.can_release=true;
    Wait([&]{return f.key_calls==1;});
    assert(f.local_mask==0&&f.service_release_attempts==0);
  }
  // Reconnection doesn't clear uncertain releases or replay a stale queued
  // old key. The new connection can resume only after real cleanup.
  {
    Fixture f;f.uncertain_service_down=true;
    PushSync(f.dispatcher,Button(left_down),InputOutcome::failed);
    PushSync(f.dispatcher,Button(left_up),InputOutcome::failed);
    Wait([&]{return f.cleanup_calls>0;});
    f.local_ordinary=true;
    assert(f.dispatcher.Push("trusted-fixture",KeyAction(6))==RemoteInputDispatcher::Result::queued);
    f.dispatcher.Disconnect("trusted-fixture",false);
    f.dispatcher.Connect("trusted-fixture");
    assert(!f.dispatcher.CanContinueInput("trusted-fixture"));
    assert(f.dispatcher.Push("trusted-fixture",KeyAction(7))==RemoteInputDispatcher::Result::queued);
    std::this_thread::sleep_for(250ms);
    assert(f.key_calls==0);
    f.can_release=true;
    Wait([&]{return f.key_calls==1;});
    assert((f.applied_keys==std::vector<int>{7}));
    assert(f.service_mask==0);
  }
  // Overflow during uncertain release escalates to full cleanup and discards
  // queued stale inputs, instead of letting them execute across window changes.
  {
    Fixture f;f.uncertain_service_down=true;
    PushSync(f.dispatcher,Button(left_down),InputOutcome::failed);
    PushSync(f.dispatcher,Button(left_up),InputOutcome::failed);
    Wait([&]{return f.cleanup_calls>0;});
    assert(!f.dispatcher.CanContinueInput("trusted-fixture"));
    f.local_ordinary=true;
    for(size_t i=0;i<RemoteInputDispatcher::kMaxPendingPerController;++i)
      assert(f.dispatcher.Push("trusted-fixture",KeyAction(8))==RemoteInputDispatcher::Result::queued);
    assert(f.dispatcher.Push("trusted-fixture",KeyAction(8))==RemoteInputDispatcher::Result::overflow);
    assert(f.key_calls==0&&f.service_mask==1);
    f.can_release=true;
    Wait([&]{return f.dispatcher.CanContinueInput("trusted-fixture");});
    PushSync(f.dispatcher,KeyAction(9),InputOutcome::applied);
    assert((f.applied_keys==std::vector<int>{9}));
  }
  std::cout << "PASS exhaustive mask classification plus native dispatcher/owner denial, local recovery, ambiguous and real press guards, order, reconnect and overflow\n";
}
