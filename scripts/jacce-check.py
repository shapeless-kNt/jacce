#!/usr/bin/env python3
"""Read aggregate health over an already authorized serial connection."""
import argparse
import json
import time


KEYS = ("uptime_ms ram_free ram_block psram_free psram_block ui_free ui_block "
        "alloc_failures available observed modem_idle registered ims data ui_ok radio_build").split()
FLAGS = "list copy delete u22 mixed tone gsm lte cmux sim volume ims sms apn".split()


def decode(line, test):
    op = b"RSS" if test else b"STATUS"
    words = line.rstrip(b"\r\n").split(b" ")
    if words[:2] != [b"JACCE5", op]:
        return None
    fields = words[2:]
    if test and fields in ([b"-1"], [b"-2"], [b"-3"], [b"0"], [b"32"]):
        return int(fields[0])
    if test or len(fields) != 1+len(KEYS) or fields[0] != b"1":
        return None
    if not all(x.isdigit() and len(x)<=10 and int(x)<=0xffffffff for x in fields):
        return None
    values = dict(zip(KEYS, map(int, fields[1:])))
    if any(values[t+"_block"] > values[t+"_free"] for t in ("ram", "psram", "ui")):
        return None
    if any(values[k] > 1 for k in ("modem_idle", "registered", "ims", "data", "ui_ok")):
        return None
    for key in ("available", "observed"):
        mask=values[key]
        values[key]=[name for bit,name in enumerate(FLAGS) if mask & (1<<bit)]
    return values


def read(link,test=False):
    query = b"JACCE5 RSS\n" if test else b"JACCE5 STATUS\n"
    if link.write(query) != len(query):
        raise OSError("Invio incompleto")
    deadline=time.monotonic()+5
    partial=b""
    while time.monotonic()<deadline:
        partial+=link.read_until(b"\n",512-len(partial))
        if partial.endswith(b"\n"):
            result=decode(partial,test)
            partial=b""
            if result is not None:
                return result
        elif len(partial)>=512:
            partial=b""
    raise TimeoutError("Sonda non disponibile. Controlla porta e versione del dispositivo.")


def main():
    import serial
    from serial.tools import list_ports
    parser=argparse.ArgumentParser(description=__doc__,allow_abbrev=False)
    parser.add_argument("--port", required=True)
    parser.add_argument("--rss",type=int,default=0,help="prove RSS locali da 64 KiB (0-100)")
    parser.add_argument("--samples",type=int,default=1,help="letture di stato (1-300)")
    parser.add_argument("--interval",type=float,default=1.5,help="secondi tra le letture")
    args=parser.parse_args()
    if not (0<=args.rss<=100 and 1<=args.samples<=300 and 1.2<=args.interval<=60):
        parser.error("Conteggio o intervallo fuori limite")
    ports=[(p.vid,p.pid) for p in list_ports.comports() if p.device==args.port]
    if ports!=[(0x303a,0x1001)]:
        parser.error("Seleziona la seriale USB del MAX.")
    link=serial.Serial(None,115200,timeout=.25,write_timeout=1)
    link.rts=link.dtr=False
    link.port=args.port
    link.open()
    with link:
        previous=None
        for i in range(args.samples+int(bool(args.rss))):
            if i:
                time.sleep(args.interval)
            status=read(link)
            print(json.dumps(status),flush=True)
            now=status["uptime_ms"]
            if previous is not None and (now-previous)%2**32>120000:
                raise SystemExit("Riavvio o intervallo anomalo")
            previous=now
            if not status["ui_ok"]:
                raise SystemExit("Verifica della memoria grafica fallita")
            if i==0:
                for n in range(args.rss):
                    time.sleep(args.interval)
                    count=read(link,True)
                    print(json.dumps({"test":n+1,"rss_items":count}),flush=True)
                    if count!=32:
                        reason={-1:"Dispositivo occupato",-2:"Riserva RSS fallita",-3:"Timeout"}
                        raise SystemExit(reason.get(count,"Verifica RSS fallita"))
                if args.rss:
                    previous=None  # The fixture series can run longer than 120 s.


if __name__=="__main__":
    try:
        main()
    except OSError as exc:
        raise SystemExit(str(exc)) from None
