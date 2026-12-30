// SPDX-License-Identifier: GPL-3.0-only
// Deterministic pacer queue model, not a network/codec/device benchmark.
#include "../wan_admission.h"
#include <cassert>
#include <cmath>
#include <iostream>
#include <vector>
using netherdesk::ExpectedQueueBudget;
using netherdesk::WanCapture;
double p95(std::vector<double> x) {
  if(x.empty()) return 0;
  std::sort(x.begin(),x.end());
  return x[static_cast<size_t>(std::ceil(.95*x.size()))-1];
}
struct Result {int accepted=0, skipped=0; double queue95=0, gap95=0, worstgap=0;};
Result replay(bool opt, int fps, bool relay, bool lan, bool constrained) {
  const double interval=1000./fps;
  double remaining=0, last_exit=-1;
  std::vector<double> wait, gaps;
  Result out;
  for(int i=0;i<fps*12;i++) {
    const double t=i*interval;
    remaining=std::max(0.,remaining-interval);
    const bool busy=constrained && t>=2000 && t<10000;  // synthetic feedback
    const bool key=(i%(fps*2)==0);
    // Units: milliseconds of link service needed to serialize this frame;
    // deliberately independent of the admission threshold. No GCC/codec simulation.
    const double cost=(busy?1.42:.48)*interval*(i%7==0?1.6:1.)*(key?2.:1.);
    WanCapture input{relay?1:0,lan?1:0,fps,(int64_t)std::lround(interval),busy,key};
    const auto budget=ExpectedQueueBudget(opt,input,80);
    // Oldest-packet guard and keyframe pacing are constant/unmodeled. Only
    // compare the expected-queue gate; no RTT or decoder timing is simulated.
    if(remaining>=budget) {out.skipped++; continue;}
    wait.push_back(remaining);remaining+=cost;
    const double exit=t+remaining;
    if(last_exit>=0)gaps.push_back(exit-last_exit);
    last_exit=exit;out.accepted++;
  }
  out.queue95=p95(wait);out.gap95=p95(gaps);
  out.worstgap=*std::max_element(gaps.begin(),gaps.end());return out;
}
int main(int argc, char** argv) {
  if (argc == 2) {
    const std::string_view expected=argv[1];
    assert(expected=="on" || expected=="off");
    assert(netherdesk::WanQueueEnabled()==(expected=="on"));
  }
  WanCapture a{1,0,60,17,true,false};
  assert(ExpectedQueueBudget(true,a,80)==50 && ExpectedQueueBudget(false,a,80)==80);
  {auto x=a;x.fps=120;x.gap_ms=8;assert(ExpectedQueueBudget(true,x,80)==40);}
  {auto x=a;x.fps=30;assert(ExpectedQueueBudget(true,x,80)==80);}
  {auto x=a;x.gap_ms=67;assert(ExpectedQueueBudget(true,x,80)==80);}
  {auto x=a;x.protect=true;assert(ExpectedQueueBudget(true,x,80)==80);}
  {auto x=a;x.pressure=false;assert(ExpectedQueueBudget(true,x,80)==80);}
  {auto x=a;x.relay=-1;assert(ExpectedQueueBudget(true,x,80)==80);}
  {auto x=a;x.direct_host=1;assert(ExpectedQueueBudget(true,x,80)==80);}
  std::cout<<"case,mode,admitted,rejected,p95_preencode_queue_ms,p95_serialized_gap_ms,max_serialized_gap_ms\n";
  for(int k=0;k<5;k++) {
    const char* names[]={"clean-p2p60","busy-lan60","busy-relay30","busy-relay60","busy-p2p120"};
    const int fps=k==2?30:k==4?120:60;
    const auto base=replay(false,fps,k==2||k==3,k==1,k!=0);
    const auto other=replay(true,fps,k==2||k==3,k==1,k!=0);
    if(k<=2){assert(base.accepted==other.accepted && base.queue95==other.queue95);}
    else {assert(other.queue95<base.queue95);}
    for(int j=0;j<2;j++){auto x=j?other:base;
      std::cout<<names[k]<<","<<(j?"experiment":"baseline")<<","<<x.accepted<<","<<x.skipped<<","
        <<x.queue95<<","<<x.gap95<<","<<x.worstgap<<"\n";
    }
  }
}
