#!/usr/bin/env python3
"""
analyze_log.py  -  Reads the CSV files from the SD card and prints a summary.
Use it for the FYP-II evaluation (alarm count, response time, how often each layer decided).

USAGE
    python analyze_log.py  path/to/cabin_log.csv  [path/to/events.csv]
    python analyze_log.py  path/to/cabin_log.csv  --occupied 1200 3600     # optional ground truth

--occupied START_MS END_MS  can be given several times: the time ranges (in the t_ms column)
when a real occupant (or a test dummy / heated bottle) was really inside. With it the script also
computes recall (was the alarm raised while it was needed?) and false alarms (alarm while empty).
Only the Python standard library is needed.
"""
import csv
import sys


def read_csv(path):
    with open(path, newline="") as f:
        return list(csv.DictReader(f))


def fnum(row, key, default=0.0):
    try:
        return float(row[key])
    except (KeyError, ValueError, TypeError):
        return default


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 1
    log_path = argv[1]
    events_path = None
    occupied = []
    i = 2
    while i < len(argv):
        if argv[i] == "--occupied" and i + 2 < len(argv):
            occupied.append((float(argv[i + 1]), float(argv[i + 2])))
            i += 3
        else:
            events_path = argv[i]
            i += 1

    rows = read_csv(log_path)
    if not rows:
        print("The log is empty.")
        return 1
    mon = [r for r in rows if r["unattended"] == "1"]
    print("Log lines            :", len(rows))
    print("Duration             : %.1f minutes" % ((fnum(rows[-1], "t_ms") - fnum(rows[0], "t_ms")) / 60000.0))
    print("Lines while locked   :", len(mon))
    if mon:
        temps = [fnum(r, "temp_c") for r in mon]
        print("Cabin temp min/max   : %.1f / %.1f C" % (min(temps), max(temps)))
        print("Max CO2              : %.0f ppm" % max(fnum(r, "co2_ppm") for r in mon))

    # How often did each layer reach each level?
    for col in ("rule", "ai", "final"):
        counts = {}
        for r in mon:
            counts[r[col]] = counts.get(r[col], 0) + 1
        print("Level counts (%-5s) :" % col, counts)

    # Alarm periods: consecutive lines with alarm == 1
    alarms = []
    start = None
    for r in rows:
        on = r["alarm"] == "1"
        if on and start is None:
            start = fnum(r, "t_ms")
        if not on and start is not None:
            alarms.append((start, fnum(r, "t_ms")))
            start = None
    if start is not None:
        alarms.append((start, fnum(rows[-1], "t_ms")))
    print("Alarm periods        :", len(alarms))
    for a, b in alarms:
        # response time = from first line with rule/final = HAZARD before this alarm to alarm start
        first_haz = None
        for r in rows:
            if fnum(r, "t_ms") > a:
                break
            if r["final"] == "HAZARD":
                if first_haz is None:
                    first_haz = fnum(r, "t_ms")
            else:
                first_haz = None
        lat = (a - first_haz) / 1000.0 if first_haz is not None else float("nan")
        print("  alarm at %.1f s, lasted %.1f s, hazard-to-alarm (log resolution) ~ %.1f s" % (a / 1000.0, (b - a) / 1000.0, lat))

    if occupied:
        def in_occ(t):
            return any(s <= t <= e for s, e in occupied)
        need = [r for r in rows if in_occ(fnum(r, "t_ms")) and r["final"] == "HAZARD"]
        got = [r for r in need if r["alarm"] == "1"]
        empty_lines = [r for r in rows if not in_occ(fnum(r, "t_ms")) and r["unattended"] == "1"]
        false_alarm = [r for r in empty_lines if r["alarm"] == "1"]
        print("Ground-truth check:")
        if need:
            print("  hazard lines inside occupied periods :", len(need), " of which alarmed: %d (%.0f %%)" % (len(got), 100.0 * len(got) / len(need)))
        else:
            print("  no hazard lines inside the occupied periods")
        print("  alarm lines while cabin was empty    :", len(false_alarm), "of", len(empty_lines))

    if events_path:
        ev = read_csv(events_path)
        counts = {}
        for e in ev:
            counts[e["event"]] = counts.get(e["event"], 0) + 1
        print("Events               :", counts)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
