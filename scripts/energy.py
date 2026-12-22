"""Summarize battery-only intervals from jacceOS log.csv or energy.csv."""
import argparse
import csv
from collections import defaultdict
from pathlib import Path

FIELDS = "profile standby modem data wifi lora ble gnss hub rrc front kbd_light silence".split()
LOCKS = "boot usb modem gnss panel light audio wifi game ble alert utility ssh".split()


def summarize(rows, warmup=120):
    groups = defaultdict(lambda: [0, 0, 0, 0, 0, 0, 0])
    prev = None
    for r in rows:
        try:
            now = int(r["up_s"])
            span = now - prev if prev is not None else 0
            start = prev
            prev = now
            if r["why"] == "b" or not 0 < span <= 90 or start < warmup or int(r["usb"]):
                continue
            key = tuple(r.get(k, "?") for k in FIELDS)
            n, ma, sleep, awake = int(r["n"]), int(r["ma_mean"]), int(r["sleep_pct"]), int(r["awake"], 16)
            if not 0 <= sleep <= 100 or n < 0 or int(r["mv"]) <= 0 or awake & 2:
                continue
            epd, avg = int(r["epd"]), int(r["avg_ma"])
            if epd < 0:
                continue
            g = groups[key]
            g[0] += span
            g[1] += n
            g[2] += ma * n
            g[3] += sleep * span
            g[4] |= awake
            g[5] += epd
            g[6] += avg * n
        except (ValueError, KeyError, TypeError):
            prev = None
    return groups


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", nargs="+", type=Path)
    parser.add_argument("--warmup", type=int, default=120)
    args = parser.parse_args()
    for path in args.logs:
        print(path.name)
        with path.open(encoding="utf-8-sig", newline="") as stream:
            groups = summarize(csv.DictReader(stream), args.warmup)
        if not groups:
            print("  Nessun intervallo valido a batteria")
        for key, (seconds, n, total, sleep, mask, epd, avg) in groups.items():
            print(" ".join(f"{k}={v}" for k, v in zip(FIELDS, key)))
            locks = ",".join(k for i, k in enumerate(LOCKS) if mask & (1 << i)) or "-"
            current = f"{total/n:.1f} mA, media BQ {avg/n:.1f} mA" if n else "corrente assente"
            print(f"  {seconds}s, {n} campioni, {current}, sleep {sleep/seconds:.1f}%, "
                  f"refresh {epd}, blocchi osservati {locks}")


if __name__ == "__main__":
    main()
