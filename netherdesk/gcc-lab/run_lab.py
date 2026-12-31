"""Drive an unchanged pinned MiniRTC controller with synthetic transport feedback."""
import argparse
import csv
import itertools
from pathlib import Path
import statistics
import subprocess

FIELDS = ("kind scenario profile seed min_target_bps max_target_bps final_target_bps "
          "floor_ms floor_after_recovery_ms time_to_650k_ms time_to_1m_ms probe_clusters "
          "probes_in_bad_loss probes_after_recovery probe_bytes synthetic_media_bytes packets "
          "lost_packets cap_ms cap_after_recovery_ms release_cap_ms alr_ms final_pixel_cap "
          "probe_aborts max_probe_during_bad_loss_bps synthetic_padding_bytes padding_fraction").split()
SCENARIOS = ("p2p_clean", "relay_trace", "relay_persistent", "relay_recover_busy",
             "relay_recover_idle", "relay_low_capacity")
PROFILES = ("default", "upstream")
SEEDS = (20261231, 20270101, 20270102, 20270103, 20270104)
FRACTIONS = (0., .5, 1.)

def main():
    here = Path(__file__).resolve().parent
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--quick", action="store_true", help="one seed (CI smoke test)")
    p.add_argument("--output", type=Path, default=here/"results-local")
    args = p.parse_args()
    out = args.output
    out.mkdir(parents=True, exist_ok=True)
    seeds = SEEDS[:1] if args.quick else SEEDS
    rows = []
    for scenario, profile, seed, fraction in itertools.product(SCENARIOS, PROFILES, seeds, FRACTIONS):
        result = subprocess.check_output(
            [str(here/"gcc-feedback-lab"), scenario, profile, str(seed), str(fraction)], text=True,
            timeout=60).splitlines()
        summary = next(line for line in reversed(result) if line.startswith("summary,")).split(",")
        if len(summary) != len(FIELDS):
            raise ValueError("unexpected summary size")
        rows.append(dict(zip(FIELDS, summary)))
        if seed == seeds[0]:
            (out/f"{scenario}_{profile}_{fraction:g}.csv").write_text("\n".join(result)+"\n")
    with (out/"summary.csv").open("w", newline="") as f:
        writer = csv.DictWriter(f, fieldnames=FIELDS, lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)

    def select(scenario, fraction, profile="default"):
        return [r for r in rows if r["scenario"] == scenario and
                r["profile"] == profile and float(r["padding_fraction"]) == fraction]
    for seed in seeds:
        direct = [r for r in rows if r["scenario"] == "p2p_clean" and int(r["seed"]) == seed]
        exclude = {"profile", "padding_fraction"}
        assert all({k:v for k,v in r.items() if k not in exclude} ==
                   {k:v for k,v in direct[0].items() if k not in exclude} for r in direct)
        assert all(int(r["cap_ms"]) == 0 for r in direct)
    for scenario in ("relay_persistent", "relay_low_capacity"):
        assert all(int(r["final_target_bps"]) <= 350000 for r in rows if r["scenario"] == scenario)
    # Deterministic reproduction of the conditional recovery observation, not
    # a performance threshold for real networks or a proposed new estimator.
    for scenario in ("relay_trace", "relay_recover_idle"):
        for fraction in (0., .5):
            assert all(int(r["time_to_650k_ms"]) < 0 for r in select(scenario, fraction))
        assert all(int(r["time_to_1m_ms"]) >= 0 for r in select(scenario, 1.))
    print(f"PASS: {len(rows)} real-controller synthetic scenarios")
    for scenario in SCENARIOS:
        for fraction in FRACTIONS:
            group = select(scenario, fraction)
            recovered = [r for r in group if int(r["time_to_1m_ms"]) >= 0]
            def med(k): return statistics.median(int(r[k]) for r in group)
            print(f"{scenario:20s} padding={fraction:g} final={med('final_target_bps'):.0f} "
                  f"1Mbps={len(recovered)}/{len(group)} cap_after_ms={med('cap_after_recovery_ms'):.0f}")
if __name__ == "__main__":
    main()
