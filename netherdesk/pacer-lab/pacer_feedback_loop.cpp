// SPDX-License-Identifier: GPL-3.0-only
// Actual MiniRTC PacedSender, PacingController, RTP H.265 packetizer,
// TransportFeedbackAdapter and GCC. Virtual scheduling + link/encoder inputs;
// no ICE/SRTP/socket/OS/renderer or genuine codec quality simulation.
#include "paced_sender.h"
#include "congestion_control.h"
#include "transport_feedback_adapter.h"
#include "rtp_packetizer_h265.h"
#include "netherdesk_low_bandwidth_guard.h"
#include "desktop_startup.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <map>
#include <random>
#include <string>
#include <tuple>
#include <vector>

using namespace minirtc;
using namespace minirtc::webrtc;
namespace {
constexpr int64_t kEpoch=1000000;
constexpr uint32_t kVideo=1001, kPad=1002, kAudio=1003;
class VirtualClock : public webrtc::Clock {
 public:
  Timestamp CurrentTime() override {return Timestamp::Micros(sender_lab::now_us);}
  NtpTime ConvertTimestampToNtpTime(Timestamp t) override {
    const uint64_t us=t.us();
    return NtpTime(uint32_t(us/1000000),uint32_t(((us%1000000)<<32)/1000000));
  }
};
struct Scenario { const char* name; bool relay; int duration_ms, recovered_ms, audio_bps;
                  bool trace_loss, persistent, queue_stress, no_padding, hold_stress;
                  int64_t capacity_bps; double demand; int field_model=0; };
struct Impairment {double loss; int rtt,jitter;};
Impairment Sample(const Scenario& sc,int t) {
  static constexpr double loss[]={.49,.32,.40,.41,.19,.33,.25,.04,.51,0,0,0};
  static constexpr int rtt[]={170,65,60,90,90,85,85,65,60,60,75,75};
  if(sc.field_model) {
    // Independent stress assumptions, not a reconstruction of user's network.
    double loss=0;
    if(sc.field_model==1) loss=t<45000?.40:0;
    if(sc.field_model==2) loss=t<45000?.40:((t-45000)%35000<15000?0:.32);
    if(sc.field_model==4) loss=.51;
    return {loss,sc.relay?75:14,sc.relay?5:1};
  }
  if(sc.trace_loss) {
    size_t i=std::min(t/5000,11);
    return {loss[i],rtt[i],4};
  }
  return {sc.persistent?.51:0,sc.relay?75:14,sc.relay?5:1};
}
enum Kind {Media,OrdinaryPad,ProbePad,Keepalive,Audio,Count};
struct CountStats {int64_t packets=0,bytes=0,acked_packets=0,acked_bytes=0;};
struct Flight {
  uint32_t ssrc; uint16_t rtp_seq; int64_t sent_seq, due_us, arrival_us;
  bool lost; Kind kind; size_t bytes;
};
struct Stats {
  std::array<CountStats,Count> sends{};
  int64_t pad_calls=0,pad_requested_payload=0,pad_generated_rtp=0,pad_empty=0;
  int64_t padding_rate_integral_bit_ms=0,requested_pad_integral_after_recovery=0;
  int64_t generated_padding_after_recovery=0, ordinary_after_recovery=0,ordinary_acked_after_recovery=0;
  int64_t frames=0,keys=0,rejected_frames=0,first_key_submit_ms=-1,last_key_submit_ms=-1,max_key_drain_ms=0;
  int64_t probes=0,completed=0,aborted=0,held_ms=0,windows_no_padding=0,adapter_lookup_misses=0;
  int64_t floor_after=0,first_650k=-1,first_1m=-1,cap_after=0;
  int64_t peak_queue_ms=0,peak_oldest_ms=0,last_target=0;
  int64_t requested_pad_positive_ms=0,positive_pad_queue_ms=0,pad_rate_max=0;
};
class Loop {
 public:
  Loop(Scenario sc,uint32_t seed):sc_(sc),rng_(seed),dist_(0,1),engine_({},true,RelayQosConfig{},12'000'000),
      clock_(std::make_shared<VirtualClock>()),queue_(std::make_shared<TaskQueue>("lab")),
      p_(nullptr,clock_,queue_,true,true),media_(kVideo),padding_(kPad) {
    sender_lab::now_us=kEpoch;
    // Use real PacedSender callbacks. RTP sequence numbers are assigned by
    // production SendPacket; the fake channel gets the actual RTP packet.
    media_.SetAbsoluteSendTimeExtensionId(3);
    padding_.SetAbsoluteSendTimeExtensionId(3);
    p_.SetOnSentPacketFunc([this](std::unique_ptr<RtpPacketToSend> packet,const PacedPacketInfo& info){return Send(std::move(packet),info);});
    p_.SetGeneratePaddingFunc([this](uint32_t bytes,int64_t t){
      ++out_.pad_calls;out_.pad_requested_payload+=bytes;
      if(sc_.no_padding&&Now()>=sc_.recovered_ms){++out_.pad_empty;return std::vector<std::unique_ptr<RtpPacket>>{};}
      auto packets=padding_.BuildPadding(bytes,uint32_t(t/1000*90),true);
      if(packets.empty())++out_.pad_empty;
      for(const auto& packet:packets){
        assert(packet->HasPadding());
        out_.pad_generated_rtp+=packet->size();
        if(Now()>=sc_.recovered_ms)out_.generated_padding_after_recovery+=packet->size();
      }
      return packets;
    });
    p_.SetProbeCompletedCallback([this](int id,int sent,Timestamp at){++out_.completed;engine_.OnProbeCompleted(id,sent,at);});
    p_.SetProbeAbortedCallback([this](int id,Timestamp at,const char* why){++out_.aborted;engine_.OnProbeAborted(id,at,why);});
    p_.SetVideoSendPausedCallback([this](bool paused,Timestamp at){engine_.OnVideoSendPaused(paused,at);});
    p_.RegisterVideoSsrc(kVideo,kPad,[]{});
    p_.SetSendBurstInterval(TimeDelta::Millis(5));
    p_.SetQueueTimeLimit(TimeDelta::Millis(100));
    p_.SetPacingRates(DataRate::BitsPerSec(300000),DataRate::Zero());
    p_.SetTransportReady(true);
    p_.SetAllowProbeWithoutMediaPacket(true);
    p_.EnsureStarted();
    rtc::NetworkRoute route;route.connected=true;route.local=route.local.CreateWithTurn(sc_.relay);
    adapter_.SetNetworkRoute(route);
    Apply(engine_.SetRelayPath(sc_.relay,clock_->CurrentTime(),true,false));
    Apply(engine_.OnNetworkAvailability({clock_->CurrentTime(),true}));
    queue_->RunUntil(kEpoch);
  }
  ~Loop(){p_.Shutdown();queue_->Stop();}
  Stats Run() {
    for(int ms=0;ms<sc_.duration_ms;++ms){
      queue_->RunUntil(kEpoch+int64_t(ms)*1000);
      if(ms%100==0)Feedback();
      if(ms%25==0){
        ProcessInterval tick; tick.at_time=clock_->CurrentTime();
        adapter_.ExpireInFlight(tick.at_time,TimeDelta::Millis(rtt_));
        tick.data_in_flight=adapter_.GetOutstandingData();
        Apply(engine_.OnProcessInterval(tick));
      }
      // For audio reserve scenarios, media bypass uses the same real sequencer
      // and feedback path. The audio payload is synthetic, not a sound signal.
      if(sc_.audio_bps&&ms%20==0)AudioPacket();
      if(ms%200==0)Frame(ms);
      // Post controller updates then execute any immediate native pacer work.
      queue_->RunUntil(kEpoch+int64_t(ms)*1000);
      if(ms%250==0)ObserveGuard(ms);
      const auto backlog=p_.GetVideoBacklog();
      if(backlog.remaining.IsFinite())out_.peak_queue_ms=std::max(out_.peak_queue_ms,backlog.remaining.ms());
      if(backlog.oldest.IsFinite())out_.peak_oldest_ms=std::max(out_.peak_oldest_ms,backlog.oldest.ms());
      out_.padding_rate_integral_bit_ms+=pad_bps_;
      if(ms>=sc_.recovered_ms)out_.requested_pad_integral_after_recovery+=pad_bps_;
      if(pad_bps_>0){++out_.requested_pad_positive_ms;if(backlog.remaining>TimeDelta::Zero())++out_.positive_pad_queue_ms;}
      if(ms<hold_until_ms_)++out_.held_ms;
      if(ms>=sc_.recovered_ms){
        if(target_<=300000)++out_.floor_after;
        if(guard_.Active())++out_.cap_after;
        if(target_>=650000&&out_.first_650k<0)out_.first_650k=ms-sc_.recovered_ms;
        if(target_>=1000000&&out_.first_1m<0)out_.first_1m=ms-sc_.recovered_ms;
      }
      if(ms%1000==0){
        std::cout<<"point,"<<sc_.name<<","<<ms<<","<<target_<<","<<pad_bps_<<","<<loss_<<","
           <<guard_.PixelLimit()<<","<<backlog.remaining.ms_or(-1)<<","<<out_.sends[OrdinaryPad].bytes<<","
           <<out_.sends[OrdinaryPad].acked_bytes<<","<<out_.probes<<","<<out_.aborted<<","<<out_.keys<<"\n";
      }
    }
    out_.last_target=target_;
#ifdef ND_PADDING_TRACE_LAB
    const auto pacer=p_.GetPaddingPacerTrace();
    const auto generator=p_.GetPaddingGeneratorTrace();
    const auto ack=adapter_.GetPaddingAckTrace();
    const bool trace=netherdesk::PaddingTraceEnabled();
    int64_t generated=0,requests=0;
    for(size_t i=0;i<netherdesk::kPaddingKinds;++i){
      const Kind kind=i==0?OrdinaryPad:i==1?ProbePad:Keepalive;
      const auto f=pacer.flow[i];const auto a=ack[i];const auto& ext=out_.sends[kind];
      generated+=f.generated_rtp_bytes;requests+=f.requested_payload_bytes;
      if(trace) {
        assert(f.submitted_packets==uint64_t(ext.packets));
        assert(f.submitted_rtp_bytes==uint64_t(ext.bytes-16*ext.packets));
        assert(a.packets==uint64_t(ext.acked_packets));
        assert(a.feedback_bytes==uint64_t(ext.acked_bytes));
      } else {
        assert(!f.submitted_packets&&!f.generated_rtp_bytes&&!f.requested_payload_bytes&&!a.packets);
      }
      std::cout<<"diagnostic,"<<sc_.name<<","<<i<<","<<f.requested_payload_bytes<<","<<f.generated_rtp_bytes<<","
        <<f.generated_packets<<","<<f.submitted_rtp_bytes<<","<<f.submitted_packets<<","<<f.rejected_packets<<","
        <<a.feedback_bytes<<","<<a.packets<<"\n";
    }
    if(trace){
      assert(generated==out_.pad_generated_rtp);
      assert(requests>=out_.pad_requested_payload);
      if(sc_.no_padding)assert(generator.blocked[size_t(netherdesk::PaddingGeneratorBlock::Empty)]>0);
      assert(generator.hold_requests>=1);
    }
    std::cout<<"gate,"<<sc_.name<<","<<pacer.planned_bps;
    for(auto v:pacer.blocked)std::cout<<","<<v;
    for(auto v:generator.blocked)std::cout<<","<<v;
    std::cout<<","<<generator.hold_requests<<","<<generator.hold_extended_ms<<"\n";
#endif
    return out_;
  }
 private:
  int Now() const {return int((sender_lab::now_us-kEpoch)/1000);}
  void Apply(const NetworkControlUpdate& update){
    if(update.target_rate){target_=update.target_rate->target_rate.bps();loss_=update.target_rate->network_estimate.loss_rate_ratio;rtt_=update.target_rate->network_estimate.round_trip_time.ms_or(100);}
    if(update.congestion_window) p_.SetCongested(adapter_.GetOutstandingData()>=*update.congestion_window);
    if(update.pacer_config){
      int64_t data=update.pacer_config->data_rate().bps();
      int64_t pad=update.pacer_config->pad_rate().bps();
      // Same arithmetic as production IceTransportController::PostUpdates.
      int64_t reserve=std::min<int64_t>(data/2,sc_.audio_bps);
      pad_bps_=std::max<int64_t>(0,pad-reserve);
      out_.pad_rate_max=std::max(out_.pad_rate_max,pad_bps_);
      p_.SetPacingRates(DataRate::BitsPerSec(data-reserve),DataRate::BitsPerSec(pad_bps_));
      if(update.pacer_config->max_burst_size)p_.SetMaxBurstSize(*update.pacer_config->max_burst_size);
      if(update.pacer_config->max_hold_back_window)p_.SetMaxHoldBackWindow(*update.pacer_config->max_hold_back_window);
    }
    if(!update.probe_cluster_configs.empty()){
      out_.probes+=update.probe_cluster_configs.size();p_.CreateProbeClusters(update.probe_cluster_configs);
    }
  }
  bool Send(std::unique_ptr<RtpPacketToSend> packet,const PacedPacketInfo& info){
    assert(packet&&packet->transport_sequence_number());
    const auto type=packet->packet_type();
    const auto kind=type==RtpPacketMediaType::kAudio?Audio:
       type!=RtpPacketMediaType::kPadding?Media:packet->is_keepalive()?Keepalive:
       info.probe_cluster_id!=PacedPacketInfo::kNotAProbe?ProbePad:OrdinaryPad;
    const int64_t sent=sender_lab::now_us;
    const auto bytes=packet->size()+16; // hypothetical SRTP tag, no encryption
    ++out_.sends[kind].packets;out_.sends[kind].bytes+=bytes;
    if(kind==OrdinaryPad&&Now()>=sc_.recovered_ms)out_.ordinary_after_recovery+=bytes;
    if(kind==Media&&packet->is_key_frame()){
      if(out_.first_key_submit_ms<0)out_.first_key_submit_ms=Now();
      if(packet->Marker()){
        out_.last_key_submit_ms=Now();
        out_.max_key_drain_ms=std::max(out_.max_key_drain_ms,clock_->TimeInMilliseconds()-packet->capture_time().ms());
      }
    }
    auto id=adapter_.AddPacket(*packet,info,16,clock_->CurrentTime());
    assert(id>=0);
    rtc::SentPacket s;s.packet_id=int(*packet->transport_sequence_number());s.send_time_ms=clock_->TimeInMilliseconds();
    s.info.included_in_feedback=true;s.info.included_in_allocation=true;s.info.packet_size_bytes=bytes;s.info.packet_type=rtc::PacketType::kData;
    const auto result=adapter_.ProcessSentPacket(s);assert(result);
    adapter_.CommitFecSend(id);
    engine_.OnSentPacket(bytes,clock_->CurrentTime(),info.probe_cluster_id,kind==Media,result->data_in_flight);
    // A successful local submission is not receipt. Fixed FIFO link and seed.
    auto impairment=Sample(sc_,Now());
    int64_t reverse_us=(sc_.relay?30:7)*1000;
    int jitter=impairment.jitter?int(rng_()%unsigned(2*impairment.jitter+1))-impairment.jitter:0;
    int64_t start=std::max(sent,wire_free_);
    // Residual service rate sensitivity model; no real UU or other flow.
    int64_t capacity=sc_.capacity_bps;
    if(sc_.field_model==3&&(Now()<45000||((Now()-45000)%35000>=15000&&Now()<150000)))
      capacity=180000;
    int64_t service=(bytes*8000000LL+capacity-1)/capacity;
    bool queue_drop=start-sent>250000;
    if(!queue_drop)wire_free_=start+service;
    bool lost=queue_drop||dist_(rng_)<impairment.loss;
    int64_t arrival=(queue_drop?sent:start+service)+std::max<int64_t>(1000,impairment.rtt*1000LL-reverse_us+jitter*1000LL);
    pending_.push_back({packet->Ssrc(),packet->SequenceNumber(),result->sequence_number,arrival+reverse_us,arrival,lost,kind,bytes});
    live_counts_[result->sequence_number]={kind,bytes,Now()};
    return true;
  }
  void Feedback(){
    std::vector<Flight> next;std::vector<rtcp::CongestionControlFeedback::PacketInfo> reports;
    int64_t receive_clock=sender_lab::now_us-(sc_.relay?30000:7000);
    for(auto& item:pending_){
      if(item.due_us>sender_lab::now_us){next.push_back(item);continue;}
      rtcp::CongestionControlFeedback::PacketInfo p;
      p.ssrc=item.ssrc;p.sequence_number=item.rtp_seq;p.received=!item.lost;
      p.arrival_time_offset=item.lost?TimeDelta::MinusInfinity():TimeDelta::Micros(std::max<int64_t>(0,receive_clock-item.arrival_us));
      reports.push_back(p);
    }
    pending_.swap(next);
    if(reports.empty())return;
    std::sort(reports.begin(),reports.end(),[](const auto&a,const auto&b){return std::tie(a.ssrc,a.sequence_number)<std::tie(b.ssrc,b.sequence_number);});
    // Actual adapter accepts an RFC8888 feedback object. Here it is constructed
    // directly from synthetic arrivals (no actual RTCP network or wire parser).
    rtcp::CongestionControlFeedback feedback(std::move(reports),uint32_t(receive_clock*65536/1000000));
    const auto msg=adapter_.ProcessCongestionControlFeedback(feedback,clock_->CurrentTime());
    if(!msg)return;
    for(const auto& packet:msg->packet_feedbacks){
      auto it=live_counts_.find(packet.sent_packet.sequence_number);
      if(it==live_counts_.end()){++out_.adapter_lookup_misses;continue;}
      auto [kind,bytes,created]=it->second;
      if(packet.IsReceived()){
        ++out_.sends[kind].acked_packets;out_.sends[kind].acked_bytes+=bytes;
        if(kind==OrdinaryPad&&created>=sc_.recovered_ms)out_.ordinary_acked_after_recovery+=bytes;
      }
      live_counts_.erase(it);
    }
    Apply(engine_.OnTransportPacketsFeedback(*msg));
  }
  void AudioPacket(){
    const int bytes=sc_.audio_bps/8/50;std::vector<uint8_t> wire(12+bytes,0x55);
    wire[0]=0x80;wire[1]=rtp::OPUS;wire[8]=uint8_t(kAudio>>24);wire[9]=uint8_t(kAudio>>16);wire[10]=uint8_t(kAudio>>8);wire[11]=uint8_t(kAudio);
    auto packet=std::make_unique<RtpPacketToSend>();assert(packet->Build(wire.data(),wire.size()));
    packet->set_packet_type(RtpPacketMediaType::kAudio);packet->set_capture_time(clock_->CurrentTime());
    // Emulate the audio bypass using real per-SSRC/transport sequencing.
    // Serialized into the same virtual queue to avoid concurrent send callbacks.
    queue_->PostTask([this,p=std::move(packet)]()mutable{p_.SendPacket(std::move(p),{});});
  }
  void Frame(int ms){
    auto backlog=p_.GetVideoBacklog();
    if(backlog.remaining>TimeDelta::Millis(80)||backlog.oldest>=TimeDelta::Millis(100)||backlog.keyframe_ssrc){++out_.rejected_frames;return;}
    bool key=!out_.frames||(sc_.queue_stress&&ms>=sc_.recovered_ms&&ms%2000<200);
    int64_t media_bps=std::max<int64_t>(20000,target_-sc_.audio_bps);
    const double frame_demand=sc_.field_model?((ms%10000<2000)?.60:.025):sc_.demand;
    int bytes=std::clamp(int(media_bps*frame_demand/40.0),100,100000);
    if(key)bytes=std::max(bytes,sc_.queue_stress?12000:7000);
    // Benign synthetic Annex B bytes, not a decodable/meaningful video frame.
    std::vector<uint8_t> nal(bytes+4,0x55);nal[0]=nal[1]=nal[2]=0;nal[3]=1;nal[4]=key?38:2;nal[5]=1;
    auto packets=media_.Build(nal.data(),nal.size(),uint32_t(ms*90),true);
    std::vector<std::unique_ptr<RtpPacketToSend>> send;
    for(size_t i=0;i<packets.size();++i){
      std::unique_ptr<RtpPacketToSend> p(static_cast<RtpPacketToSend*>(packets[i].release()));
      p->set_packet_type(RtpPacketMediaType::kVideo);p->set_capture_time(clock_->CurrentTime());
      p->set_is_key_frame(key);p->set_first_packet_of_frame(i==0);send.push_back(std::move(p));
    }
    if(send.empty())return;
    ++out_.frames;if(key)++out_.keys;
    if(key&&(out_.frames==1||sc_.hold_stress)){
      // Only first startup is ordinary behavior. Repeated hold is a named
      // sensitivity scenario, not asserted to happen on all later real IDRs.
      int64_t hold=startup_.OnQueued(ms,640*400,bytes,media_bps,rtt_);
      hold_until_ms_=std::max(hold_until_ms_,ms+hold);
      const auto until=clock_->CurrentTime()+TimeDelta::Millis(hold);
      p_.PauseProbingUntil(until);engine_.HoldProbesUntil(until);
    }
    p_.EnqueuePackets(std::move(send));
  }
  void ObserveGuard(int /*ms*/){
    const int64_t now_abs=clock_->TimeInMilliseconds();
    auto snapshots=adapter_.FecFeedback(now_abs,rtt_);FecNetworkSnapshot s;
    auto it=snapshots.find(kVideo);if(it!=snapshots.end())s.feedback=it->second;
    s.now_ms=now_abs;s.rtt_ms=rtt_;s.transport_bps=target_;s.queue_ms=p_.ExpectedQueueTime().ms_or(0);s.rtx_available=true;s.congested=engine_.IsOverusing();
    const auto rate=AllocateFecBudget(fec_.Update(FecMode::kAdaptive,s),std::max<int64_t>(0,target_-sc_.audio_bps),s.feedback.payload_fraction);
    bool fresh=s.feedback.samples>0&&s.feedback.last_feedback_ms>=0&&now_abs-s.feedback.last_feedback_ms<=1200;
    guard_.Observe({now_abs,true,true,true,fresh,sc_.relay?1:0,target_,rate.media_bitrate_bps,rtt_,s.queue_ms,fresh?std::max(loss_,s.feedback.loss_rate()):-1.});
  }
  Scenario sc_;std::mt19937 rng_;std::uniform_real_distribution<double> dist_;
  CongestionControl engine_;std::shared_ptr<VirtualClock> clock_;std::shared_ptr<TaskQueue> queue_;
  PacedSender p_;RtpPacketizerH265 media_,padding_;
  TransportFeedbackAdapter adapter_;FecAdaptationController fec_;netherdesk::LowBandwidthOfficeGuard guard_;
  DesktopStartup startup_;Stats out_;std::vector<Flight> pending_;std::map<int64_t,std::tuple<Kind,size_t,int>> live_counts_;
  int64_t target_=300000,pad_bps_=0,rtt_=100,wire_free_=kEpoch,hold_until_ms_=0;
  double loss_=0;
};
} // namespace
int main(int argc,char**argv){
  if(argc<2)return 2;
  const std::vector<Scenario> scenarios={
    {"p2p",false,60000,0,0,false,false,false,false,false,8000000,.6},
    {"relay_trace",true,105000,45000,0,true,false,false,false,false,5000000,.6},
    {"relay_no_padding",true,105000,45000,0,true,false,false,true,false,5000000,.6},
    {"relay_audio64",true,105000,45000,64000,true,false,false,false,false,5000000,.6},
    {"relay_idr_queue",true,105000,45000,0,true,false,true,false,false,5000000,.6},
    {"relay_idr_hold",true,105000,45000,0,true,false,true,false,true,5000000,.6},
    {"relay_loss",true,60000,60000,0,false,true,false,false,false,5000000,.9},
    {"relay_limited",true,90000,90000,0,false,false,false,false,false,250000,.9},
    {"field_clean_sparse",true,150000,45000,0,false,false,false,false,false,5000000,.6,1},
    {"field_intermittent_sparse",true,210000,45000,0,false,false,false,false,false,5000000,.6,2},
    {"field_residual_capacity",true,210000,45000,0,false,false,false,false,false,5000000,.6,3},
    {"field_persistent_sparse",true,150000,45000,0,false,false,false,false,false,5000000,.6,4},
    {"field_low_capacity_sparse",true,150000,45000,0,false,false,false,false,false,250000,.6,5},
    {"field_p2p_sparse",false,150000,45000,0,false,false,false,false,false,8000000,.6,6}
  };
  auto sc=std::find_if(scenarios.begin(),scenarios.end(),[&](const auto&s){return s.name==std::string(argv[1]);});
  if(sc==scenarios.end())return 2;
  uint32_t seed=argc>=3?uint32_t(std::stoul(argv[2])):20261231;
  Loop loop(*sc,seed);auto a=loop.Run();
  std::cout<<"summary,"<<sc->name<<","<<seed<<","<<a.last_target<<","<<a.first_650k<<","<<a.first_1m<<","<<a.floor_after<<","<<a.cap_after<<","
     <<a.requested_pad_integral_after_recovery<<","<<a.generated_padding_after_recovery<<","<<a.ordinary_after_recovery<<","<<a.ordinary_acked_after_recovery<<","
     <<a.pad_calls<<","<<a.pad_requested_payload<<","<<a.pad_generated_rtp<<","<<a.pad_empty<<","<<a.probes<<","<<a.completed<<","<<a.aborted<<","
     <<a.frames<<","<<a.keys<<","<<a.rejected_frames<<","<<a.max_key_drain_ms<<","<<a.peak_queue_ms<<","<<a.peak_oldest_ms<<","<<a.held_ms<<","
     <<a.positive_pad_queue_ms<<","<<a.requested_pad_positive_ms<<","<<a.adapter_lookup_misses;
  for(auto s:a.sends)std::cout<<","<<s.packets<<","<<s.bytes<<","<<s.acked_packets<<","<<s.acked_bytes;
  std::cout<<"\n";
  return 0;
}
