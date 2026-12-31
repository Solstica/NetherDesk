from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import subprocess, sys, os
here=Path(__file__).absolute().parent
mini=Path(sys.argv[1]).resolve()/'src'
q=mini/'qos'
names='acknowledged_bitrate_estimator acknowledged_bitrate_estimator_interface alr_detector aimd_rate_control bitrate_estimator bitrate_prober bwe_defines delay_based_bwe inter_arrival_delta interval_budget link_capacity_estimator loss_based_bwe_v2 overuse_detector overuse_estimator packet_loss_tracker probe_bitrate_estimator probe_controller robust_throughput_estimator send_side_bandwidth_estimation trendline_estimator'.split()
sources=[here/'gcc_feedback_lab.cpp',q/'congestion_control.cpp']+[q/(name+'.cc') for name in names]+list((mini/'common/api/units').glob('*.cc'))+[mini/'common/api/transport/network_types.cc']+list((mini/'common/rtc_base/numerics').glob('*.cc'))+[mini/'fec/fec_adaptation_controller.cpp']
incs=[here/'no-logger',mini/'common',mini/'api',q,mini/'rtp/rtp_packet',mini/'rtcp',mini/'rtcp/rtcp_packet',mini/'rtcp/rtp_feedback',mini/'fec',mini/'transport']
obj=here/'obj';obj.mkdir(exist_ok=True)
flags=['-std=c++17','-O2','-pthread','-include','functional']+['-I'+str(i) for i in incs]
def compile_(source):
    target=obj/(source.name+'.o')
    subprocess.run(['g++',*flags,'-c',str(source),'-o',str(target)],check=True)
    return target
with ThreadPoolExecutor(max_workers=3) as pool: targets=list(pool.map(compile_,sources))
subprocess.run(['g++','-pthread',*map(str,targets),'-o',str(here/'gcc-feedback-lab')],check=True)
