// Test-only deterministic scheduling boundary: actual PacedSender chooses task
// deadlines; this single-thread virtual event queue executes them at those times.
#pragma once
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <map>
#include <stdexcept>
#include <string>
#include <utility>
#include "any_invocable.h"
namespace minirtc {
namespace sender_lab { inline int64_t now_us = 1000000; }
class TaskQueue {
 public:
  explicit TaskQueue(std::string) {}
  bool IsCurrent() const { return executing_; }
  bool PostTask(AnyInvocable<void()> task) {
    return PostDelayedHighPrecisionTask(std::move(task), std::chrono::microseconds(0));
  }
  bool PostDelayedTask(AnyInvocable<void()> task,int delay_ms) {
    return PostDelayedHighPrecisionTask(std::move(task),std::chrono::milliseconds(delay_ms));
  }
  bool PostDelayedHighPrecisionTask(AnyInvocable<void()> task,std::chrono::microseconds delay) {
    if(stopped_)return false;
    tasks_.emplace(std::make_pair(sender_lab::now_us+std::max<int64_t>(0,delay.count()),seq_++),std::move(task));
    return true;
  }
  void RunUntil(int64_t until) {
    if(until<sender_lab::now_us)throw std::runtime_error("virtual clock reversed");
    int n=0;
    while(!tasks_.empty()&&tasks_.begin()->first.first<=until) {
      if(++n>200000)throw std::runtime_error("virtual queue did not make progress");
      auto item=tasks_.extract(tasks_.begin());
      sender_lab::now_us=std::max(sender_lab::now_us,item.key().first);
      executing_=true;
      try { item.mapped()(); } catch(...) { executing_=false; throw; }
      executing_=false;
    }
    sender_lab::now_us=until;
  }
  void ClearTasks(){tasks_.clear();}
  void Stop(){stopped_=true;ClearTasks();}
 private:
  bool executing_=false,stopped_=false;
  uint64_t seq_=0;
  std::map<std::pair<int64_t,uint64_t>,AnyInvocable<void()>> tasks_;
};
} // namespace minirtc
