"""Source-only sparse/intermittent link stress. All traces below synthetic."""
import argparse
import collections
import csv
import itertools
import os
from pathlib import Path
import statistics
import subprocess
from concurrent.futures import ThreadPoolExecutor

HERE = Path(__file__).resolve().parent
SCENARIOS = ['field_clean_sparse', 'field_intermittent_sparse',
             'field_residual_capacity', 'field_persistent_sparse',
             'field_low_capacity_sparse', 'field_p2p_sparse']
SEEDS = [20261231, 20270101, 20270102, 20270103, 20270104]
FIELDS = ('kind scenario seed final_target_bps time_to_650k_ms time_to_1m_ms '
          'floor_after_ms cap_after_ms plan_pad_bit_ms_after generated_rtp_after '
          'ordinary_submitted_after ordinary_acked_after generator_calls '
          'requested_payload generator_rtp empty_callback probes completed '
          'aborted frames keys rejected_frames key_drain_max_ms peak_queue_ms '
          'peak_oldest_ms hold_ms queue_positive_pad_ms pad_positive_ms '
          'adapter_lookup_misses').split()
SELECT = ['final_target_bps', 'time_to_650k_ms', 'time_to_1m_ms',
          'floor_after_ms', 'cap_after_ms', 'probes',
          'ordinary_submitted_after', 'ordinary_acked_after',
          'peak_queue_ms', 'key_drain_max_ms']


def run(job):
    scenario, seed = job

    def invoke(trace):
        return subprocess.run(
            [str(HERE / 'pacer-feedback-loop'), scenario, str(seed)],
            env=dict(os.environ, NETHERDESK_OFFICE_TRACE=str(trace)),
            capture_output=True, text=True, timeout=45, check=True)

    on, off = invoke(1), invoke(0)
    points = lambda result: [x for x in result.stdout.splitlines()
                             if x.startswith(('point,', 'summary,'))]
    assert points(on) == points(off), (scenario, seed)
    assert on.stderr == off.stderr, (scenario, seed, 'controller debug mismatch')
    summary = dict(zip(FIELDS, next(
        x for x in points(on) if x.startswith('summary,')).split(',')))
    b = [x.split(' | ')[1:] for x in on.stderr.splitlines()
         if x.startswith('BWE state:')]
    p = [x.split(' | ')[1:] for x in on.stderr.splitlines()
         if x.startswith('Probe state:')]
    assert b and len(b) == len(p), 'Build with --trace --field-debug'
    # Native DEBUG state every second, beginning at t=0. All field scenario
    # measurement windows start at t=45s, consistent with the harness.
    b = b[45:]
    assert len(b) == (165 if scenario in
                      ('field_intermittent_sparse', 'field_residual_capacity')
                      else 105)
    cause = collections.Counter(x[3] for x in b)
    assert int(summary['adapter_lookup_misses']) == 0, summary
    return dict(
        scenario=scenario, seed=seed,
        **{k: int(summary[k]) for k in SELECT},
        low_target_s=sum(int(x[0]) <= 310000 for x in b),
        pad_s=sum(int(x[7]) > 0 for x in b),
        alr_s=sum(x[2] == '1' for x in b),
        clean20_s=sum(x[4] == '0' and int(x[5]) >= 20 for x in b),
        clean20_loss_limited_s=sum(x[4] == '0' and int(x[5]) >= 20
                                   and x[3] == '1' for x in b),
        zero_sparse_s=sum(x[4] == '0' and int(x[5]) < 20 for x in b),
        loss_limited_s=cause['1'], delay_limited_s=cause['2'],
        delay_pressure_s=cause['3'], rtt_limited_s=cause['4'])


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--quick', action='store_true')
    ap.add_argument('--output', type=Path,
                    default=HERE / 'results-local' / 'field-summary.csv')
    args = ap.parse_args()
    jobs = itertools.product(SCENARIOS, SEEDS[:1] if args.quick else SEEDS)
    with ThreadPoolExecutor(max_workers=4) as pool:
        rows = list(pool.map(run, jobs))
    args.output.parent.mkdir(parents=True, exist_ok=True)
    with args.output.open('w', newline='') as f:
        w = csv.DictWriter(f, fieldnames=list(rows[0]), lineterminator='\n')
        w.writeheader()
        w.writerows(rows)
    for s in SCENARIOS:
        a = [x for x in rows if x['scenario'] == s]
        if s in ('field_clean_sparse', 'field_residual_capacity'):
            assert all(x['time_to_1m_ms'] >= 0 for x in a), s
        if s in ('field_persistent_sparse', 'field_low_capacity_sparse'):
            assert all(x['time_to_1m_ms'] < 0 and x['final_target_bps'] < 350000
                       for x in a), s
        if s == 'field_p2p_sparse':
            assert all(x['cap_after_ms'] == 0 for x in a), s
        if s == 'field_intermittent_sparse':
            assert all(x['final_target_bps'] < 350000 and x['floor_after_ms'] > 0
                       for x in a), s
        med = lambda key: statistics.median(x[key] for x in a)
        print(s, 'first 1M ms', med('time_to_1m_ms'), 'final bps',
              med('final_target_bps'), 'floor ms', med('floor_after_ms'),
              'probe clusters', med('probes'))
    print('PASS', len(rows), 'paired trace on/off native sparse-link runs;'
          ' no synthetic adapter lookup mismatches.')


if __name__ == '__main__':
    main()
