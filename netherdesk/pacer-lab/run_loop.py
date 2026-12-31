"""Matched synthetic real sender/feedback replays, trace on/off."""
import argparse,csv,itertools,os,statistics,subprocess
from pathlib import Path
HERE=Path(__file__).resolve().parent
SCENARIOS=['p2p','relay_trace','relay_no_padding','relay_audio64','relay_idr_queue','relay_idr_hold','relay_loss','relay_limited']
SEEDS=[20261231,20270101,20270102,20270103,20270104]
FIELDS='kind scenario seed final_target_bps time_to_650k_ms time_to_1m_ms floor_after_ms cap_after_ms plan_pad_bit_ms_after generated_rtp_after ordinary_submitted_after ordinary_acked_after generator_calls requested_payload generator_rtp empty_callback probes completed aborted frames keys rejected_frames key_drain_max_ms peak_queue_ms peak_oldest_ms hold_ms queue_positive_pad_ms pad_positive_ms adapter_lookup_misses'.split()
for k in ['media','ordinary','probe','keepalive','audio']:
 FIELDS.extend([k+'_packets',k+'_bytes',k+'_acked_packets',k+'_acked_bytes'])
FLOW='seed kind scenario pad_kind requested_payload_bytes generated_rtp_bytes generated_packets submitted_rtp_bytes submitted_packets rejected_packets ack_feedback_bytes ack_packets'.split()
GATE='seed kind scenario planned_pad_bps queue_attempt congestion_attempt debt_attempt schedule_queue schedule_congestion schedule_paused schedule_probe schedule_before_media schedule_audio gen_shutdown gen_paused gen_no_callback gen_hold gen_no_video gen_empty hold_requests hold_extended_ms'.split()
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--quick',action='store_true');p.add_argument('--output',type=Path,default=HERE/'results-local');a=p.parse_args()
 a.output.mkdir(parents=True,exist_ok=True)
 rows=[];flows=[];gates=[]
 for scenario,seed in itertools.product(SCENARIOS,SEEDS[:1] if a.quick else SEEDS):
  def run(enabled):
   env=os.environ.copy();env['NETHERDESK_OFFICE_TRACE']=str(enabled)
   return subprocess.check_output([str(HERE/'pacer-feedback-loop'),scenario,str(seed)],env=env,text=True,timeout=45).splitlines()
  on=run(1);off=run(0);points=lambda ls:[x for x in ls if x.startswith(('point,','summary,'))]
  assert points(on)==points(off),(scenario,seed)
  value=next(x for x in on if x.startswith('summary,')).split(',')
  assert len(value)==len(FIELDS)
  rows.append(dict(zip(FIELDS,value)))
  for line in on:
   fields,data=(FLOW,line) if line.startswith('diagnostic,') else (GATE,line) if line.startswith('gate,') else (None,None)
   if fields:
    value=[str(seed)]+data.split(',')
    assert len(value)==len(fields),(fields,value)
    (flows if fields is FLOW else gates).append(dict(zip(fields,value)))
  if seed==SEEDS[0]:(a.output/f'{scenario}.csv').write_text('\n'.join(on)+'\n')
 for name,fields,data in [('summary',FIELDS,rows),('padding-flow',FLOW,flows),('padding-gates',GATE,gates)]:
  with (a.output/f'{name}.csv').open('w',newline='') as f:
   w=csv.DictWriter(f,fieldnames=fields,lineterminator='\n');w.writeheader();w.writerows(data)
 assert len(flows)==3*len(rows) and len(gates)==len(rows)
 assert all(int(r['adapter_lookup_misses'])==0 for r in rows)
 for scenario in SCENARIOS:
  ds=[r for r in rows if r['scenario']==scenario]
  def med(key):return statistics.median(int(r[key]) for r in ds)
  if scenario=='relay_trace':assert all(int(r['time_to_1m_ms'])>=0 and int(r['ordinary_acked_after'])>0 for r in ds)
  if scenario=='relay_no_padding':assert all(int(r['time_to_650k_ms'])<0 and int(r['final_target_bps'])<350000 and int(r['ordinary_acked_after'])==0 for r in ds)
  if scenario in ['relay_loss','relay_limited']:assert all(int(r['final_target_bps'])<350000 for r in ds)
  if scenario=='p2p':assert all(int(r['cap_after_ms'])==0 for r in ds)
  print(scenario,'final',med('final_target_bps'),'1m',sum(int(r['time_to_1m_ms'])>=0 for r in ds),'650k/1m',med('time_to_650k_ms'),med('time_to_1m_ms'),'cap',med('cap_after_ms'),'ordinary_sent/ACK',med('ordinary_submitted_after'),med('ordinary_acked_after'))
 print('PASS',len(rows),'paired trace on/off real sender runs; matching telemetry and zero synthetic adapter lookup mismatches')
if __name__=='__main__':main()
