from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import subprocess,sys
here=Path(__file__).resolve().parent
mini=Path(sys.argv[1]).resolve()/'src'
q=mini/'qos'
names='acknowledged_bitrate_estimator acknowledged_bitrate_estimator_interface alr_detector aimd_rate_control bitrate_estimator bitrate_prober bwe_defines delay_based_bwe inter_arrival_delta interval_budget link_capacity_estimator loss_based_bwe_v2 overuse_detector overuse_estimator packet_loss_tracker probe_bitrate_estimator probe_controller robust_throughput_estimator send_side_bandwidth_estimation trendline_estimator pacing_controller prioritized_packet_queue transport_feedback_adapter'.split()
srcs=[here/'pacer_feedback_loop.cpp',q/'congestion_control.cpp']+[q/(name+'.cc') for name in names]+list((mini/'common/api/units').glob('*.cc'))+[mini/'common/api/transport/network_types.cc']+list((mini/'common/rtc_base/numerics').glob('*.cc'))+[mini/'fec/fec_adaptation_controller.cpp',mini/'transport/paced_sender/paced_sender.cpp',mini/'rtp/rtp_packet/rtp_packet.cpp',mini/'rtp/rtp_packet/rtp_packet_to_send.cpp',mini/'rtp/rtp_packetizer/rtp_packetizer_h265.cpp',mini/'rtp/rtp_packetizer/rtp_packetizer.cpp',mini/'rtcp/congestion_control_feedback.cpp',mini/'rtcp/rtcp_packet/rtcp_common_header.cpp',mini/'rtcp/rtcp_packet/rtcp_packet.cpp',mini/'rtcp/rtp_feedback/rtp_feedback.cpp',mini/'common/api/ntp/ntp_time_util.cc',mini/'common/rtc_base/network/sent_packet.cc',mini/'common/rtc_base/network_route.cc']
incs=[here/'shims',mini/'common',mini/'api',q,mini/'rtp/rtp_packet',mini/'rtp/rtp_packetizer',mini/'rtcp',mini/'rtcp/rtcp_packet',mini/'rtcp/rtp_feedback',mini/'fec',mini/'transport',mini/'transport/paced_sender']
obj=here/'obj';obj.mkdir(exist_ok=True)
flags=(['-DND_PADDING_TRACE_LAB'] if '--trace' in sys.argv else [])+['-std=c++17','-O2','-pthread','-include','functional','-ffunction-sections','-fdata-sections']+['-I'+str(i) for i in incs]
def compile_(s):
    t=obj/(s.name+'.o')
    # Existing named objects always rebuilt, so switching locked trees is safe.
    # Lab-only logger: enable the existing native controller/probe DEBUG
    # snapshots in three units. Runtime builds never see this macro.
    debug = ['-DND_LAB_DEBUG'] if '--field-debug' in sys.argv and s.name in (
        'congestion_control.cpp', 'probe_controller.cc', 'loss_based_bwe_v2.cc') else []
    subprocess.run(['g++',*flags,*debug,'-c',str(s),'-o',str(t)],check=True)
    return t
with ThreadPoolExecutor(max_workers=3) as pool: targets=list(pool.map(compile_,srcs))
subprocess.run(['g++','-pthread','-Wl,--gc-sections',*map(str,targets),'-o',str(here/'pacer-feedback-loop')],check=True)
