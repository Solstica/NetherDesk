#!/usr/bin/env python3
"""Read only a bounded local CrossDesk log tail, emit fixed aggregate fields."""
import argparse
import json
from pathlib import Path
import re

MAX_BYTES = 4 * 1024 * 1024
ROUTE = re.compile(
    r"Windows input: kind=(keyboard|motion|pointer), reason="
    r"(higher_integrity|foreground_access_denied|window_unknown|"
    r"target_integrity_unknown|foreground_changed|host_integrity_unknown|input_retry), "
    r"selected=(local|service), final=(local|service), service_available=(true|false), "
    r"outcome=(applied|failed)$")
RESULT = re.compile(r"Remote input result: queue_ms=(\d{1,15}) "
                    r"execution_ms=(\d{1,15}) result=(applied|failed|ignored)$")
DENIED = re.compile(r'"error"\s*:\s*"service_input_denied"')
COUNTS = ("higher_integrity_fail service_failed local_failed route_applied "
          "native_key_fail native_mouse_fail native_text_fail desktop_unavailable "
          "service_release_fail service_release_denied native_release_fail "
          "input_failed queue_overflow key_cleanup").split()


def summarize(lines):
    counts = dict.fromkeys(COUNTS, 0)
    records = 0
    first = last = None
    max_queue_ms = max_execute_ms = None
    line_count = 0
    for line in lines:
        line_count += 1
        route = ROUTE.search(line)
        if route:
            _, reason, _, final, _, outcome = route.groups()
            records += 1
            if outcome == "failed":
                counts["higher_integrity_fail"] += reason == "higher_integrity"
                counts["service_failed"] += final == "service"
                counts["local_failed"] += final == "local"
            else:
                counts["route_applied"] += 1
            continue
        result = RESULT.search(line)
        if result:
            queue, execution, outcome = result.groups()
            records += 1
            counts["input_failed"] += outcome == "failed"
            first = first or outcome
            last = outcome
            max_queue_ms = max(max_queue_ms or 0, int(queue))
            max_execute_ms = max(max_execute_ms or 0, int(execution))
            continue
        # Never export the line, session ID, key code, mouse coordinate, raw
        # service reply, title, text, timestamp, path or any other argument.
        for literal, key in (
            ("SendInput failed for key_code=", "native_key_fail"),
            ("SendInput failed for mouse ", "native_mouse_fail"),
            ("SendInput failed for committed text,", "native_text_fail"),
            ("User desktop input unavailable:", "desktop_unavailable"),
            ("Release remote mouse button failed,", "native_release_fail"),
            ("Remote input queue overflow:", "queue_overflow"),
        ):
            if literal in line:
                counts[key] += 1
                records += 1
                break
        else:
            if "Service mouse button release failed:" in line:
                counts["service_release_fail"] += 1
                if DENIED.search(line):
                    counts["service_release_denied"] += 1
                records += 1
            elif re.search(r"Releasing \d+ remote keyboard keys, reason=", line):
                counts["key_cleanup"] += 1
                records += 1
    return dict(status="matched" if records else "no_matching_records",
                log_lines=line_count, matched_records=records, **counts,
                first_input_result=first, last_input_result=last,
                max_queue_ms=max_queue_ms, max_execute_ms=max_execute_ms,
                interpretation="counts_of_logged_records_not_all_input_events")


def read_log(path):
    try:
        with Path(path).open("rb") as f:
            size = f.seek(0, 2)
            start = max(0, size - MAX_BYTES)
            f.seek(start)
            data = f.read(MAX_BYTES)
    except FileNotFoundError:
        return {"status": "log_missing"}
    except OSError:
        return {"status": "log_unreadable"}
    # The first record may have been cut; discard it, never guess its prefix.
    if start:
        _, _, data = data.partition(b"\n")
    result = summarize(data.decode("utf-8-sig", errors="replace").splitlines())
    result["tail_truncated"] = bool(start)
    return result


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--log", default="logs/crossdesk.log")
    args = p.parse_args()
    print(json.dumps(read_log(args.log), ensure_ascii=True, indent=2))


if __name__ == "__main__":
    main()
