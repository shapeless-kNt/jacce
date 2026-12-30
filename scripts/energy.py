"""Summarize battery-only intervals from jacceOS log.csv or energy.csv."""
import argparse
import csv
from collections import defaultdict
from pathlib import Path

FIELDS = "profile standby modem data wifi lora ble gnss hub rrc front kbd_light silence cpu_mhz sd rails".split()
LOCKS = "boot usb modem gnss panel light audio wifi game ble alert utility ssh irc irc2".split()


def fields(by_dtr):
    return FIELDS + (["modem_sleep"] if by_dtr else [])


def summarize(rows, warmup=120, by_dtr=False):
    # The gauge average is a single snapshot at the row boundary, even
    # when the row represents several instantaneous current measurements.
    groups = defaultdict(lambda: [0, 0, 0, 0, 0, 0, 0, 0])
    dimensions = fields(by_dtr)
    prev = None
    for r in rows:
        try:
            now = int(r["up_s"])
            span = now - prev if prev is not None else 0
            start = prev
            prev = now
            if r["why"] == "b" or not 0 < span <= 90 or start < warmup or int(r["usb"]):
                continue
            if r["why"] not in ("s", "t") or None in r:
                continue
            key = tuple(r.get(k, "?") for k in dimensions)
            if any(v is None or v == "" for v in key):
                continue
            if "profile" in r and int(r["profile"]) not in range(3):
                continue
            if any(k in r and int(r[k]) not in (0, 1)
                   for k in ("modem_sleep", "standby", "sd", "ble", "lora", "gnss", "hub", "rrc", "kbd_light", "silence")):
                continue
            if "rails" in r and not 0 <= int(str(r["rails"]), 16) <= 65535:
                continue
            n, ma, sleep, awake = int(r["n"]), int(r["ma_mean"]), int(r["sleep_pct"]), int(r["awake"], 16)
            if (not 0 <= sleep <= 100 or not 0 <= n <= 65535 or not 0 < int(r["mv"]) < 6000
                    or not 0 <= awake <= 65535 or awake & 2):
                continue
            epd, avg = int(r["epd"]), int(r["avg_ma"])
            if (epd < 0 or not -32768 <= avg <= 32767 or not -32768 <= ma <= 0
                    or (n and int(r.get("ma_max", ma)) > 0)):
                continue
            g = groups[key]
            g[0] += span
            g[1] += n
            g[2] += ma * n
            g[3] += sleep * span
            g[4] |= awake
            g[5] += epd
            if n:
                g[6] += avg
                g[7] += 1
        except (ValueError, KeyError, TypeError):
            prev = None
    return groups


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", nargs="+", type=Path)
    parser.add_argument("--warmup", type=int, default=120)
    parser.add_argument("--by-dtr", action="store_true",
                        help="Separa gli intervalli per consenso alla sospensione del modem")
    args = parser.parse_args()
    for path in args.logs:
        print(path.name)
        with path.open(encoding="utf-8-sig", newline="") as stream:
            groups = summarize(csv.DictReader(stream), args.warmup, args.by_dtr)
        if not groups:
            print("  Nessun intervallo valido a batteria")
        for key, (seconds, n, total, sleep, mask, epd, avg, snapshots) in groups.items():
            print(" ".join(f"{k}={v}" for k, v in zip(fields(args.by_dtr), key)))
            locks = ",".join(k for i, k in enumerate(LOCKS) if mask & (1 << i)) or "-"
            current = f"{total/n:.1f} mA, media BQ a fine riga {avg/snapshots:.1f} mA" if n else "corrente assente"
            if mask >> len(LOCKS):
                locks += f" + 0x{mask & ~((1 << len(LOCKS))-1):x}"
            print(f"  {seconds}s, {n} campioni, {current}, sleep {sleep/seconds:.1f}%, "
                  f"refresh {epd}, blocchi osservati {locks}")


if __name__ == "__main__":
    main()
