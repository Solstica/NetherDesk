// SPDX-License-Identifier: GPL-3.0-only
#include "netherdesk_low_bandwidth_guard.h"
#include "video_resolution_limit.h"
#include <cassert>
#include <iostream>
#include <limits>
using G=netherdesk::LowBandwidthOfficeGuard;
using S=G::Sample;
static S Sample(int64_t t, int64_t transport=300000, int64_t media=120000,
                double loss=.4) {
  return {t,true,true,true,true,1,transport,media,75,0,loss};
}
static void Hold(G& g,S s,int64_t duration) {
  for(int64_t dt=0;dt<=duration;dt+=100) {
    auto x=s; x.now_ms+=dt; g.Observe(x);
  }
}
int main() {
  G g;
  Hold(g,Sample(0),1400);
  assert(!g.Active());
  g.Observe(Sample(1500)); assert(g.PixelLimit()==G::kOfficePixels);
  auto f=minirtc::FitVideoResolution(2560,1600,0,0,{},g.LimitPixels(1920*1080));
  assert(f.first==640 && f.second==400);
  assert(g.LimitPixels(1280*720)==G::kOfficePixels);
  assert(g.LimitPixels(320*200)==320*200);
  assert(g.LimitFps(5)==5 && g.LimitFps(60)==15);
  // Noisy budget changes and short clean periods cannot raise the cap.
  for(int i=0;i<100;++i)g.Observe(Sample(1600+i*100,304416,i%2 ? 101227 : 184304,i%2?.51:0.0));
  assert(g.PixelLimit()==G::kOfficePixels);
  // More pressure steps down. Samples with missing feedback or absent media
  // don't count toward recovery and can't release a cap on idle desktop.
  Hold(g,Sample(11700,300000,80000,.42),1500);
  assert(g.PixelLimit()==G::kSmallPixels);
  auto stale=Sample(13300,2000000,1500000,0);
  stale.feedback_recent=false;Hold(g,stale,9000);
  assert(g.PixelLimit()==G::kSmallPixels);
  auto idle=Sample(22400,2000000,1500000,0);idle.active=false;Hold(g,idle,9000);
  assert(g.PixelLimit()==G::kSmallPixels);
  Hold(g,Sample(31500,2000000,1500000,.11),9000);
  assert(g.PixelLimit()==G::kSmallPixels);
  Hold(g,Sample(40600,2000000,1500000,-1),9000);
  assert(g.PixelLimit()==G::kSmallPixels);
  auto congested=Sample(49700,2000000,1500000,0);congested.queue_ms=150;Hold(g,congested,9000);
  assert(g.PixelLimit()==G::kSmallPixels);
  // Actual clean recovery moves one spatial rung per hold, never directly
  // from the smallest frame to the requested full resolution.
  Hold(g,Sample(58800,2000000,1500000,0),8000);
  assert(g.PixelLimit()==G::kOfficePixels);
  Hold(g,Sample(66900,2000000,1500000,0),8000);
  assert(g.PixelLimit()==G::kModeratePixels);
  Hold(g,Sample(75000,2000000,1500000,0),8000);
  assert(g.PixelLimit()==G::kRecoveryPixels);
  Hold(g,Sample(83100,2000000,1500000,0),8000);
  assert(!g.Active() && g.LimitPixels(1920*1080)==1920*1080 && g.LimitFps(60)==60);

  for(int gate=0;gate<6;++gate) {
    G x;auto sample=Sample(0);
    if(gate==0)sample.enabled=false;
    if(gate==1)sample.screen=false;
    if(gate==2)sample.relay=0;
    if(gate==3)sample.relay=-1;
    if(gate==4)sample.feedback_recent=false;
    if(gate==5)sample.active=false;
    Hold(x,sample,5000);assert(!x.Active());
  }
  G normal;Hold(normal,Sample(0,2500000,1500000,.2),5000);assert(!normal.Active());
  G gap;gap.Observe(Sample(0));gap.Observe(Sample(9000));assert(!gap.Active());
  gap.Observe(Sample(9100));gap.Observe(Sample(50));assert(!gap.Active());
  G change;Hold(change,Sample(0),1500);assert(change.Active());
  auto p2p=Sample(1600);p2p.relay=0;assert(change.Observe(p2p)&&!change.Active());
  auto portrait=minirtc::FitVideoResolution(1600,2560,0,0,{},G::kOfficePixels);
  assert(portrait.first==400&&portrait.second==640);

  // The user's 12 sanitized aggregate intervals, held constant at 100 ms
  // synthetic sampling (not a packet-level replay or measured performance).
  struct Window{int transport,media,rtt;double loss;};
  const Window log[] = {
      {300000,184304,169,.4863},{300000,101227,63,.3176},
      {300000,102536,61,.4},{300000,133770,89,.4078},
      {300000,120362,90,.1882},{300000,104918,86,.3333},
      {300000,114834,86,.2510},{300000,120727,65,.0353},
      {300000,137148,62,.5137},{300000,168429,61,0},
      {304416,145405,74,0},{304416,174860,74,0}};
  G replay;int64_t t=0;int transitions=0,protected_steps=0;
  for(const auto& w:log) {
    for(int j=0;j<50;++j,t+=100){
      auto s=Sample(t,w.transport,w.media,w.loss);s.rtt_ms=w.rtt;
      transitions+=replay.Observe(s);
      protected_steps+=replay.Active();
      assert(replay.LimitPixels(1920*1080)<=1920*1080);
    }
  }
  assert(transitions==1 && protected_steps==585);
  assert(replay.PixelLimit()==G::kOfficePixels);
  auto baseline=minirtc::FitVideoResolution(2560,1600,0,0,{},1920*1080);
  double ratio=double(baseline.first*baseline.second)/(f.first*f.second);
  std::cout<<"Guard tests passed; aggregate-window scenario transitions="<<transitions
           <<" protected_seconds="<<protected_steps/10.0<<" baseline="
           <<baseline.first<<"x"<<baseline.second<<" capped="<<f.first<<"x"<<f.second
           <<" area_ratio="<<ratio<<" (not measured bitrate or latency)\n";
}
