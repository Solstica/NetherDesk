// GPL-3.0-only. Synthetic feedback driver around the REAL pinned MiniRTC
// CongestionControl, BitrateProber, FEC adaptation and weak-relay guard.
#include "congestion_control.h"
#include "bitrate_prober.h"
#include "fec_adaptation_controller.h"
#include "netherdesk_low_bandwidth_guard.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <random>
#include <string>
#include <vector>

using namespace minirtc;
using namespace minirtc::webrtc;
namespace {
constexpr int kPacket = 700;
struct Scenario {
  const char* name;
  bool relay;
  int duration_ms;
  int recovered_ms;
  double demand_fraction;
  int64_t link_bps;
  bool trace_loss;
  double fixed_loss;
  int base_rtt;
  int jitter_ms;
};
struct LinkSample {
  double loss;
  int rtt;
};
LinkSample Sample(const Scenario& sc,int t) {
  // Aggregate trace-inspired impairment epochs, NOT measured packet arrivals
  // or inferred link capacity. The true loss process and exact RTT are unknown.
  static constexpr double losses[] = {
    .49,.32,.40,.41,.19,.33,.25,.04,.51,0,0,0
  };
  static constexpr int rtts[] = {170,65,60,90,90,85,85,65,60,60,75,75};
  if(sc.trace_loss) {
    const int i = std::min<int>(t/5000,11);
    return {losses[i],rtts[i]};
  }
  return {t < sc.recovered_ms ? sc.fixed_loss : 0.0,sc.base_rtt};
}
struct InFlight {
  PacketResult result;
  int64_t due_us;
  int64_t reverse_us;
  bool probe;
  bool padding;
};
struct Stats {
  int64_t previous_target=0, min_target=INT64_MAX, max_target=0;
  int64_t floor_ms=0, floor_after_recovery_ms=0, first_650k=-1, first_1m=-1;
  int64_t first_full_resolution=-1, capped_ms=0, capped_after_recovery_ms=0;
  int64_t sent_packets=0, lost_packets=0, probe_bytes=0, media_bytes=0, padding_bytes=0;
  int64_t probes=0, probes_after_recovery=0, probes_during_bad=0, probe_aborts=0;
  int64_t max_probe_bps=0, max_bad_probe_bps=0, alr_ms=0, last_media_bps=0;
  int64_t last_target=0, last_rtt=0, last_pixels=0;
  int64_t last_partition=0;
  double gcc_loss=0;
  bool had_cap=false;
};
class Replay {
public:
  Replay(const Scenario& scenario,RelayQosConfig config, bool with_guard, uint32_t seed, double padding_delivery):
     sc_(scenario), guard_enabled_(with_guard), engine_({},true,config,12'000'000),
     rng_(seed), loss_distribution_(0,1), padding_delivery_(padding_delivery) {
    prober_.SetAllowProbeWithoutMediaPacket(false);
    prober_.SetProbeCompletedCallback([&](int id,int sent,Timestamp at) {
      engine_.OnProbeCompleted(id,sent,at);
    });
    prober_.SetProbeAbortedCallback([&](int id,const char* why) {
      ++stats_.probe_aborts;
      engine_.OnProbeAborted(id,Stamp(now_ms_),why);
    });
    // No route change or authentication sim: initialize the selected route.
    Apply(engine_.SetRelayPath(sc_.relay,Stamp(0),true,false),0);
    Apply(engine_.OnNetworkAvailability({Stamp(0),true}),0);
  }
  Stats Run() {
    for(now_ms_=0;now_ms_<sc_.duration_ms;++now_ms_) {
      const auto sample=Sample(sc_,now_ms_);
      if(now_ms_%100==0) Feedback();
      if(now_ms_%25==0) {
        ProcessInterval tick;
        tick.at_time=Stamp(now_ms_);
        tick.data_in_flight=DataSize::Bytes(pending_bytes_);
        Apply(engine_.OnProcessInterval(tick),now_ms_);
      }
      // Virtual sender demand. During a probe, generate the requested probe
      // bytes rather than sending a second full media stream alongside it.
      // Actual BitrateProber schedules and completes clusters, not our model.
      prober_.RemoveExpiredClusters(Stamp(now_ms_));
      if(!prober_.is_probing()) {
        const double demand=sc_.demand_fraction;
        credit_+=std::max<int64_t>(target_,300000)*demand/8000.0;
        while(credit_>=kPacket) {
          credit_-=kPacket;
          prober_.OnIncomingPacket(DataSize::Bytes(kPacket));
          Submit(kPacket,{},false,false,sample);
          if(prober_.is_probing())break;
        }
        if (!prober_.is_probing()) {
          // PacerConfig pad_rate is the minimum wire rate, not additional
          // media. Approximate its ordinary padding with synthetic packets.
          pad_credit_+=padding_delivery_*std::max(0.0,padding_target_-target_*demand)/8000.0;
          if(!padding_target_)pad_credit_=0;
          while(pad_credit_>=kPacket){
            pad_credit_-=kPacket;
            Submit(kPacket,{},false,true,sample);
          }
        }
      } else if(prober_.NextProbeTime(Stamp(now_ms_))<=Stamp(now_ms_)) {
        auto cluster=prober_.CurrentCluster(Stamp(now_ms_));
        if(cluster) {
          const int bytes=std::max(200,prober_.RecommendedMinProbeSize().bytes<int>());
          int remaining=bytes,count=0;
          while(remaining>0) {
            int packet=std::min(remaining,1100);
            Submit(packet,*cluster,true,false,sample);
            remaining-=packet;
            ++count;
          }
          prober_.ProbeSent(Stamp(now_ms_),DataSize::Bytes(bytes),count);
        }
      }
      if(now_ms_%250==0) ReadProductionGuard();
      if(now_ms_%1000==0) {
        int64_t current=target_;
        if(now_ms_>=sc_.recovered_ms && current>=650000 && stats_.first_650k<0)
          stats_.first_650k=now_ms_-sc_.recovered_ms;
        if(now_ms_>=sc_.recovered_ms && current>=1000000 && stats_.first_1m<0)
          stats_.first_1m=now_ms_-sc_.recovered_ms;
        if(guard_.Active())stats_.had_cap=true;
        if(stats_.had_cap && !guard_.Active() && now_ms_>=sc_.recovered_ms &&
           stats_.first_full_resolution<0)stats_.first_full_resolution=now_ms_-sc_.recovered_ms;
        std::cout<<"point,"<<sc_.name<<","<<now_ms_<<","<<target_<<","
                 <<stats_.gcc_loss<<","<<stats_.last_rtt<<","<<stats_.last_media_bps<<","
                 <<guard_.PixelLimit()<<","<<stats_.probes<<","<<in_alr_<<"\n";
      }
      if(target_<=300000) {
        ++stats_.floor_ms;
        if(now_ms_>=sc_.recovered_ms)++stats_.floor_after_recovery_ms;
      }
      if(guard_.Active()) {
        ++stats_.capped_ms;
        if(now_ms_>=sc_.recovered_ms)++stats_.capped_after_recovery_ms;
      }
      if(in_alr_)++stats_.alr_ms;
      stats_.min_target=std::min(stats_.min_target,target_);
      stats_.max_target=std::max(stats_.max_target,target_);
    }
    stats_.last_target=target_;
    return stats_;
  }
private:
  static Timestamp Stamp(int ms) { return Timestamp::Millis(1000LL+ms); }
  void Apply(const NetworkControlUpdate& u,int ms) {
    if(u.pacer_config)padding_target_=u.pacer_config->pad_rate().bps();
    if(u.target_rate) {
      target_=u.target_rate->target_rate.bps();
      stats_.gcc_loss=u.target_rate->network_estimate.loss_rate_ratio;
      stats_.last_rtt=u.target_rate->network_estimate.round_trip_time.ms_or(-1);
      in_alr_=u.target_rate->network_estimate.in_alr;
    }
    for(const auto& probe:u.probe_cluster_configs) {
      ++stats_.probes;
      if(ms>=sc_.recovered_ms)++stats_.probes_after_recovery;
      const auto loss=Sample(sc_,ms).loss;
      if(loss>=0.10)++stats_.probes_during_bad;
      stats_.max_probe_bps=std::max(stats_.max_probe_bps,probe.target_data_rate.bps());
      if(loss>=0.10)stats_.max_bad_probe_bps=std::max(stats_.max_bad_probe_bps,probe.target_data_rate.bps());
      prober_.CreateProbeCluster(probe);
    }
  }
  void Submit(int bytes,PacedPacketInfo info,bool probe,bool padding,LinkSample sample) {
    // Only a synthetic feedback generator, not an end-to-end transport.
    // One FIFO serialization clock + loss realization + bounded arrival jitter.
    // Fixed capacity is an explicit experimental factor, not inferred from user BWE.
    const int64_t sent=Stamp(now_ms_).us();
    const int64_t wire_start=std::max(sent,wire_free_);
    const int64_t service=(bytes*8000000LL+sc_.link_bps-1)/sc_.link_bps;
    const bool queue_drop=wire_start-sent>250000;
    if(!queue_drop)wire_free_=wire_start+service;
    bool lost=queue_drop || loss_distribution_(rng_)<sample.loss;
    int jitter=sc_.jitter_ms?int(rng_()%unsigned(2*sc_.jitter_ms+1))-sc_.jitter_ms:0;
    const int64_t receive=(queue_drop?sent:wire_start+service)+
                          int64_t(std::max(1,sample.rtt/2+jitter))*1000;
    const int64_t reverse=int64_t(std::max(1,sample.rtt-sample.rtt/2))*1000;
    InFlight f;
    f.result.sent_packet.sequence_number=++sequence_;
    f.result.sent_packet.send_time=Stamp(now_ms_);
    f.result.sent_packet.size=DataSize::Bytes(bytes);
    f.result.sent_packet.pacing_info=info;
    pending_bytes_+=bytes;
    f.result.sent_packet.data_in_flight=DataSize::Bytes(pending_bytes_);
    f.result.receive_time=lost?Timestamp::PlusInfinity():Timestamp::Micros(receive);
    f.due_us=receive+reverse;
    f.reverse_us=reverse;
    f.probe=probe;
    f.padding=padding;
    engine_.OnSentPacket(bytes,Stamp(now_ms_),info.probe_cluster_id,!probe&&!padding,
                         DataSize::Bytes(pending_bytes_));
    if(!probe&&!padding) {
      tracker_.Register(sequence_,1,FecPacketKind::kMedia,bytes,
                        size_t(bytes*0.94),now_ms_);
      tracker_.Commit(sequence_);
    }
    pending_.push_back(f);
    ++stats_.sent_packets;
    if(lost)++stats_.lost_packets;
    if(probe)stats_.probe_bytes+=bytes; else if(padding)stats_.padding_bytes+=bytes; else stats_.media_bytes+=bytes;
  }
  void Feedback() {
    TransportPacketsFeedback report;
    report.feedback_time=Stamp(now_ms_);
    std::vector<InFlight> remaining;
    for(auto& f:pending_) {
      if(f.due_us>report.feedback_time.us()) {
        remaining.push_back(f);continue;
      }
      pending_bytes_-=f.result.sent_packet.size.bytes();
      if(f.result.IsReceived())
        f.result.arrival_time_offset=TimeDelta::Micros(
            std::max<int64_t>(0,report.feedback_time.us()-f.result.receive_time.us()-f.reverse_us));
      report.packet_feedbacks.push_back(f.result);
      if(!f.probe&&!f.padding) tracker_.Feedback(f.result.sent_packet.sequence_number,
                                     f.result.IsReceived(),now_ms_);
    }
    pending_.swap(remaining);
    if(!report.packet_feedbacks.empty()) {
      report.data_in_flight=DataSize::Bytes(pending_bytes_);
      Apply(engine_.OnTransportPacketsFeedback(report),now_ms_);
    }
  }
  void ReadProductionGuard() {
    const auto snapshots=tracker_.Snapshot(now_ms_,stats_.last_rtt);
    FecNetworkSnapshot network;
    auto it=snapshots.find(1);
    if(it!=snapshots.end())network.feedback=it->second;
    network.now_ms=now_ms_;
    network.transport_bps=target_;
    network.rtt_ms=stats_.last_rtt;
    // Encoder/pacer not modeled here; no synthetic queue pressure fed to guard.
    network.queue_ms=0;
    network.rtx_available=true;
    network.congested=engine_.IsOverusing();
    auto protection=adaptation_.Update(FecMode::kAdaptive,network);
    const auto allocation=AllocateFecBudget(protection,target_,
                                            network.feedback.payload_fraction);
    stats_.last_media_bps=allocation.media_bitrate_bps;
    const bool fresh=network.feedback.samples>0 &&
       network.feedback.last_feedback_ms>=0 &&
       now_ms_-network.feedback.last_feedback_ms<=1200;
    const double observed=fresh?std::max(stats_.gcc_loss,network.feedback.loss_rate()):-1.0;
    guard_.Observe({now_ms_,guard_enabled_,true,true,fresh,sc_.relay?1:0,
                    target_,allocation.media_bitrate_bps,stats_.last_rtt,0,observed});
    stats_.last_pixels=guard_.PixelLimit();
  }
  Scenario sc_;
  bool guard_enabled_;
  CongestionControl engine_;
  BitrateProber prober_;
  FecFeedbackTracker tracker_;
  FecAdaptationController adaptation_;
  netherdesk::LowBandwidthOfficeGuard guard_;
  std::mt19937 rng_;
  std::uniform_real_distribution<double> loss_distribution_;
  Stats stats_;
  std::vector<InFlight> pending_;
  int now_ms_=0;
  int64_t target_=300000, pending_bytes_=0,sequence_=0,wire_free_=0;
  bool in_alr_=false;
  double credit_=0, pad_credit_=0;
  int64_t padding_target_=0;
  double padding_delivery_=1.0;
};
} // namespace

int main(int argc,char**argv) {
  if(argc<3) {std::cerr<<"usage: gcc_feedback_lab SCENARIO PROFILE [SEED] [PADDING_FRACTION]\n";return 2;}
  const std::vector<Scenario> scenarios={
      {"p2p_clean",false,60000,0,.9,8000000,false,0,14,1},
      {"relay_trace",true,105000,45000,.6,5000000,true,0,80,4},
      {"relay_persistent",true,60000,60000,.9,5000000,false,.51,75,6},
      {"relay_recover_busy",true,100000,30000,.98,5000000,false,.40,75,5},
      {"relay_recover_idle",true,100000,30000,.4,5000000,false,.40,75,5},
      {"relay_low_capacity",true,90000,90000,.9,250000,false,0,90,8}
    };
  auto s=std::find_if(scenarios.begin(),scenarios.end(),[&](const auto& v){return v.name==std::string(argv[1]);});
  if(s==scenarios.end())return 2;
  std::string profile=argv[2];
  auto config=(profile=="upstream")?RelayQosConfig::Upstream():RelayQosConfig{};
  if(profile!="upstream" && profile!="default")return 2;
  uint32_t seed=argc>=4?uint32_t(std::stoul(argv[3])):20261231;
  double padding_delivery=argc>=5?std::stod(argv[4]):1.0;
  if(!std::isfinite(padding_delivery)||padding_delivery<0||padding_delivery>1)return 2;
  Replay replay(*s,config,true,seed,padding_delivery);
  const auto out=replay.Run();
  std::cout<<"summary,"<<s->name<<","<<profile<<","<<seed<<","<<out.min_target<<","
      <<out.max_target<<","<<out.last_target<<","<<out.floor_ms<<","<<out.floor_after_recovery_ms<<","
      <<out.first_650k<<","<<out.first_1m<<","<<out.probes<<","<<out.probes_during_bad<<","
      <<out.probes_after_recovery<<","<<out.probe_bytes<<","<<out.media_bytes<<","<<out.sent_packets<<","
      <<out.lost_packets<<","<<out.capped_ms<<","<<out.capped_after_recovery_ms<<","<<out.first_full_resolution<<","
      <<out.alr_ms<<","<<out.last_pixels<<","<<out.probe_aborts<<","<<out.max_bad_probe_bps<<","<<out.padding_bytes<<","<<padding_delivery<<"\n";
  if(!s->relay)assert(!out.capped_ms);
  assert(out.min_target>=300000);
}
