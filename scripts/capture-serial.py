#!/usr/bin/env python3

import argparse
import os
import sys
import time

import serial

def open_port(path, deadline, dtr=True):
    while time.time() < deadline:
        if os.path.exists(path):
            try:
                s = serial.Serial()
                s.port = path
                s.baudrate = 115200
                s.timeout = 0.2
                s.write_timeout = 2

                s.dtr = dtr
                s.rts = False
                s.open()
                return s
            except (serial.SerialException, OSError):
                pass
        time.sleep(0.05)
    sys.exit(f"port {path} did not appear")

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--port", default="/dev/ttyACM0")
    ap.add_argument("--seconds", type=float, default=20)
    ap.add_argument("--until", default="[test] ")
    ap.add_argument("--no-reset", action="store_true")
    ap.add_argument("--send", action="append", default=[], help="TEXT@SECONDS")
    a = ap.parse_args()

    start = time.time()
    if not a.no_reset:
        s = open_port(a.port, start + 10, dtr=False)
        s.rts = True
        time.sleep(0.1)
        s.rts = False
        s.close()
        time.sleep(0.3)
    s = open_port(a.port, time.time() + 10)
    opened = time.time()
    sends = []
    for item in a.send:
        text, _, sec = item.rpartition("@")
        sends.append((float(sec), text))
    buf = b""
    while time.time() - opened < a.seconds:
        for sec, text in list(sends):
            if time.time() - opened >= sec:
                sends.remove((sec, text))
                try:
                    s.write(text.encode() + b"\n")
                except (serial.SerialException, OSError) as e:
                    print(f"[capture] write {text!r} failed: {e}", flush=True)
        try:
            chunk = s.read(4096)
        except (serial.SerialException, OSError):
            s.close()
            s = open_port(a.port, time.time() + 10)
            continue
        if not chunk:
            continue
        buf += chunk
        while b"\n" in buf:
            line, buf = buf.split(b"\n", 1)
            text = line.decode(errors="replace").rstrip("\r")
            print(text, flush=True)
            if a.until and a.until in text and "done" in text:
                return
    if buf:
        print(buf.decode(errors="replace"), flush=True)

if __name__ == "__main__":
    main()
