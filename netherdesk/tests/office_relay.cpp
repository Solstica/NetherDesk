// SPDX-License-Identifier: GPL-3.0-only
#include "../office_relay.h"
#include <cassert>
#include <iostream>
using namespace netherdesk;
int main() {
  for (const auto* bad : {"", "0", "999", "20001", "999999999999",
                         "8000kbps", " 8000", "8000 ", "+8000", "-1", "8.0"})
    assert(ParseOfficeCeilingBps(bad) == 0);
  assert(ParseOfficeCeilingBps(nullptr) == 0);
  assert(ParseOfficeCeilingBps("1000") == 1000000);
  assert(ParseOfficeCeilingBps("8000") == 8000000);
  assert(ParseOfficeCeilingBps("20000") == 20000000);
  for (int route : {-1, 0, 1}) {
    for (bool screen : {false, true}) {
      for (int existing : {0, 2000000, 8000000, 16000000}) {
        for (int cap : {0, 4000000, 8000000}) {
          const int want = (route == 1 && screen && cap > 0) ?
              (existing ? std::min(existing,cap) : cap) : existing;
          assert(EffectiveVideoLimit(existing,cap,route,screen) == want);
        }
      }
    }
  }
  for (bool enabled : {false, true})
    for (int route : {-1, 0, 1})
      for (bool pressure : {false, true})
        for (bool recovery : {false, true})
          for (int fps : {1, 7, 19, 20, 30, 60, 120})
            for (int64_t gap : {-1, 0, 1, 16, 33, 50, 51, 1000}) {
              const auto budget = OfficeQueueBudget(enabled,route,fps,gap,pressure,recovery,80);
              const bool eligible = enabled && route == 1 && pressure && !recovery &&
                                    fps >= 20 && gap >= 1 && gap <= 50;
              if (!eligible) assert(budget == 80);
              else assert(budget >= 40 && budget <= 60);
            }
  assert(OfficeQueueBudget(true,1,30,33,true,false,80)==60);
  assert(OfficeQueueBudget(true,1,60,16,true,false,80)==40);
  assert(OfficeQueueBudget(true,1,120,8,true,false,45)==40);
  assert(OfficeQueueBudget(true,1,30,33,true,false,35)==35);
  std::cout << "PASS: 15 parser, 72 path/limit, 1344 admission combinations + 4 exact cases\n";
}
