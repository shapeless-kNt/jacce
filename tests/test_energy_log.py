"""Battery log tests use synthetic samples only."""
import runpy
from pathlib import Path

summarize = runpy.run_path(str(Path(__file__).resolve().parents[1] / "scripts/energy.py"))["summarize"]


def row(t, n=6, ma=-40, **kw):
    return dict(up_s=t, why="t", usb=0, n=n, ma_mean=ma, mv=3900, avg_ma=-41,
                sleep_pct=80, awake="00", epd=0, **kw)


def test_log():
    data = [row(0), row(60), row(120), row(180), row(240, 2, -80),
            dict(row(300), usb=1), dict(row(360), awake="02"),
            row(800), row(2), row(62), row(122), row(182, standby=1)]
    groups = summarize(data)
    assert len(groups) == 2
    old, new = groups.values()
    assert old[:4] == [120, 8, -400, 9600] and new[:3] == [60, 6, -240]
    assert not summarize([row(0), row(120), row(180, 0, 0, standby=1) | {"mv": 0}])


def test_malformed_sample():
    invalid = dict(row(180), avg_ma="bad")
    assert not summarize([row(120), invalid])
    groups = summarize([row(120, profile=1), row(180, profile=1),
                        row(240, profile=2), row(300, profile=2)])
    assert [g[0] for g in groups.values()] == [60, 120]


def test_power_domains_and_dtr():
    for profile in range(3):
        base = dict(profile=profile, standby=1, modem=3, data=0, wifi=0,
                    cpu_mhz=40, rails="02b2", sd=1, modem_sleep=1)
        data = [row(120, **base), row(180, 6, -8, **base),
                dict(row(190, 1, -28, **base), modem_sleep=0, avg_ma=-21, why="s")]
        groups = summarize(data)
        assert len(groups) == 1
        g = next(iter(groups.values()))
        assert g[:3] == [70, 7, -76] and g[6:] == [-62, 2]
        detail = summarize(data, by_dtr=True)
        assert [k[-1] for k in detail] == [1, 0]
        assert [v[:3] for v in detail.values()] == [[60, 6, -48], [10, 1, -28]]
        for k, v in (("cpu_mhz",80), ("rails","0292"), ("sd",0), ("modem",0), ("standby",0)):
            assert len(summarize(data + [row(250, **(base | {k:v}))])) == 2
        for k, v in (("profile",3), ("modem_sleep",2), ("rails","-1"), ("sd",None),
                     ("ma_max",1), ("ma_mean",20), ("mv",65535), ("why","bad"), ("awake","10000")):
            assert not summarize([data[0], data[1] | {k:v}])
        assert not summarize([data[0], data[1] | {None:["extra column"]}])
    old = summarize([row(120), row(180)], by_dtr=True)
    assert next(iter(old))[-1] == "?"


if __name__ == "__main__":
    test_log()
    test_malformed_sample()
    test_power_domains_and_dtr()
    print("Energy log filtering and weighted averages passed")
