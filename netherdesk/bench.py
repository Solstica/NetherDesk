"""Offline summaries only; paths are supplied by an operator, not inferred from RTT."""
import argparse
import csv
import math
import statistics
import sys
from collections import defaultdict

FIELDS = ["path","resolution","target_fps","rtt_ms","video_ms","fps","loss_pct","click_to_photon_ms"]
ROUTES = {"lan-ip","wan-p2p","wan-turn","vpn","unknown"}
METRICS = FIELDS[3:]
def summarize(stream):
    rows=csv.DictReader(stream)
    if rows.fieldnames!=FIELDS: raise ValueError("expected columns: "+",".join(FIELDS))
    groups=defaultdict(lambda:defaultdict(list))
    for i,row in enumerate(rows,2):
        def bad(msg): raise ValueError("line %d: %s" % (i,msg))
        if None in row or None in row.values(): bad("wrong number of columns")
        route=row["path"]
        if route not in ROUTES: bad("unrecognized path; use unknown when not verified")
        import re
        if not re.fullmatch(r"[1-9][0-9]{1,4}x[1-9][0-9]{1,4}",row["resolution"]): bad("use WIDTHxHEIGHT")
        target=row["target_fps"]
        if not target.isdecimal() or not 1<=int(target)<=1000: bad("invalid target_fps")
        group=groups[(route,row["resolution"],int(target))]
        present=False
        for key in METRICS:
            if row[key]=="": continue
            try: x=float(row[key])
            except ValueError: bad("not a number: "+key)
            if not math.isfinite(x) or x<0 or (key=="loss_pct" and x>100): bad("out of range: "+key)
            group[key].append(x);present=True
        if not present: bad("empty measurement")
    if not groups: raise ValueError("no data rows")
    result={}
    for case,group in sorted(groups.items()):
        result[case]={}
        for key,xs in group.items():
            # Nearest-rank P95. Sparse rows/missing values are never converted to zero.
            result[case][key]=(len(xs),statistics.median(xs),sorted(xs)[math.ceil(.95*len(xs))-1])
    return result
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("csv");a=p.parse_args()
    try:
        with open(a.csv,encoding="utf-8-sig",newline="") as stream: result=summarize(stream)
    except (OSError,ValueError) as e:
        print(str(e),file=sys.stderr);return 2
    for case,group in result.items():
        print("%s | %s @ %dfps" % case)
        for key,(n,med,p95) in group.items():
            print("  %-19s n=%-4d median=%g p95=%g%s" % (key,n,med,p95," (n<20; descriptive only)" if n<20 else ""))
    return 0
if __name__=="__main__": sys.exit(main())
