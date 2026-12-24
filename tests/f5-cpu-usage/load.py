"""F5 S7: 30 seconds of steady load at several levels, the tracker's average against Windows' own counter
\\Processor(_Total)\\% Processor Time, read over the same 30 seconds. Also S2 and the 4-second close at full load.
About 2.5 minutes; run nothing else meanwhile. Run build_f5.py first."""
from f5 import *
pdh = ctypes.WinDLL("pdh")

class Counter:
    def __init__(self):
        self.q, self.c = wintypes.HANDLE(), wintypes.HANDLE(); pdh.PdhOpenQueryW(None, 0, ctypes.byref(self.q))
        assert pdh.PdhAddEnglishCounterW(self.q, r"\Processor(_Total)\% Processor Time", 0, ctypes.byref(self.c)) == 0; self.read()
    def read(self):
        """The counter's average since the last read."""
        class Value(ctypes.Structure): _fields_ = [("status", wintypes.DWORD), ("value", ctypes.c_double)]
        v = Value(); assert pdh.PdhCollectQueryData(self.q) == 0; pdh.PdhGetFormattedCounterValue(self.c, 0x200, None, ctypes.byref(v)); return v.value

def level(name, threads, percent):
    a = App("load" + name); g = a.stand(a.games[0]); load = begin([str(TMP / "tools" / "burn.exe"), str(threads), str(percent), "60"], creationflags=NO_WINDOW) if threads else None
    log = TMP / f"load{name}.log"; b = App("logged" + name, exe=TMP / "tools" / "forced.exe", env={"QA_LOG": str(log)}); h = b.stand(b.games[0])
    a.run(); b.run(); a.wait_lines(len(a.header) + 1, 10); time.sleep(4)
    def newest(): return len(a.lines)
    n = newest()
    while newest() == n: time.sleep(.001)
    whole, second = Counter(), Counter(); first = len(a.lines); each = []  # Both start right after a line.
    while len(a.lines) < first + 30:
        k = len(a.lines)
        while len(a.lines) == k: time.sleep(.001)
        each.append(second.read())
    pdh30 = whole.read(); lines = [x for _, x in a.lines[first:first + 30]]; ours = [float(x[14:-1]) for x in lines]
    t = now(); stop(g); end = now() + 6
    while "Application Closed" not in a.text() and now() < end: time.sleep(.002)
    close = next((x[0] for x in a.lines if x[1] == "Application Closed"), t + 99) - t
    for p in (load, h, b.p, a.p): p and stop(p)
    mean = sum(ours) / 30; spread = max(ours) - min(ours)
    ops = [l.split() for l in log.read_text().splitlines() if l.count(" ") == 3]; reads = [float(o[1]) for o in ops if o[0] == "R"]; lateness = [r - reads[0] - n for n, r in enumerate(reads)]  # By position, so a skip shows as over 0.5 s
    check(f"S7: {name} load", abs(mean - pdh30) <= 5, f"tracker {mean:.2f}%, Windows' counter {pdh30:.2f}%, difference {mean - pdh30:+.2f} points; tracker's lines {min(ours)} to {max(ours)}; largest difference in one second {max(abs(x - y) for x, y in zip(ours, each)):.1f}")
    check(f"S2 at {name} load: readings start in time", max(lateness) <= .5, f"{len(reads)} readings, at most {1000 * max(lateness):.0f} ms late; slowest reading {1000 * max(float(o[2]) - float(o[1]) for o in ops if o[0] == 'R'):.0f} ms, slowest check {1000 * max(float(o[2]) - float(o[1]) for o in ops if o[0] == 'C'):.0f} ms")
    check(f"S10 at {name} load: close seen within 4 s", close < 4, f"{close:.2f} s")

if __name__ == "__main__":
    cores = psutil.cpu_count()
    try:
        for name, threads, percent in (("no added", 0, 0), ("medium", cores // 2, 100), ("pulsed", cores, 40), ("full", cores, 100)): level(name.replace(" ", "-"), threads, percent)
    finally: stop_all()
    finish()
