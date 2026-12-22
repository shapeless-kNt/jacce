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


if __name__ == "__main__":
    test_log()
    test_malformed_sample()
    print("Energy log filtering and weighted averages passed")
