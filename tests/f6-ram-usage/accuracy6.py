"""S5: the Release program with a stand-in game, against usable RAM (Win32_OperatingSystem) minus the
\\Memory\\Available Bytes counter over the same 30 seconds. Then again while another program holds 1 GB, and after it
is released. About 2 minutes. Run nothing else meanwhile."""
import ctypes
from ctypes import wintypes
from f6 import *
pdh = ctypes.WinDLL("pdh")

class Available:
    def __init__(self):
        self.q, self.c = wintypes.HANDLE(), wintypes.HANDLE(); pdh.PdhOpenQueryW(None, 0, ctypes.byref(self.q))
        assert pdh.PdhAddEnglishCounterW(self.q, r"\Memory\Available Bytes", 0, ctypes.byref(self.c)) == 0
    def read(self):
        class Value(ctypes.Structure): _fields_ = [("status", wintypes.DWORD), ("value", ctypes.c_double)]
        v = Value(); assert pdh.PdhCollectQueryData(self.q) == 0; assert pdh.PdhGetFormattedCounterValue(self.c, 0x200, None, ctypes.byref(v)) == 0; return v.value

def mean(x): return sum(x) / len(x)

def period(name, a, usable, counter):
    """30 lines, and the counter 10 times a second from the first of them to the last."""
    first = len(a.lines); a.wait_lines(first + 1, 3); theirs = []; start = now()
    while len(a.lines) < first + 30 and now() < start + 40: theirs.append(counter.read()); time.sleep(.1)
    ms = [LINE.fullmatch(x) for _, x in a.lines[first:first + 30]]
    assert all(m and m[3] for m in ms) and len(ms) == 30, "missing or bad lines"
    pct, gb = mean([float(m[3]) for m in ms]), mean([float(m[4]) for m in ms]); used = usable - mean(theirs)
    wpct, wgb = 100 * used / usable, used / GB; limit = usable / GB / 100
    steady = (max(theirs) - min(theirs)) / GB
    check(f"S5 {name}", abs(pct - wpct) <= 1 and abs(gb - wgb) <= limit, f"tracker {pct:.3f}% and {gb:.3f} GB; Windows {wpct:.3f}% and {wgb:.3f} GB ({len(theirs)} readings, varied by {steady:.2f} GB); differences {pct - wpct:+.3f} points and {gb - wgb:+.3f} GB (limit {limit:.3f}); lines {min(float(m[3]) for m in ms)} to {max(float(m[3]) for m in ms)}%")
    return gb, wgb

if __name__ == "__main__":
    counter = Available()
    usable = 1024 * int(subprocess.run(["powershell", "-NoProfile", "-Command", "(Get-CimInstance Win32_OperatingSystem).TotalVisibleMemorySize"], capture_output=True, text=True, check=True).stdout)
    print(f"Windows' figures: usable {usable} bytes ({usable / GB:.3f} GB), available {counter.read():.0f} bytes")
    a = App("accuracy"); g = a.stand(a.games[0]); a.run(); a.wait_lines(len(a.header) + 3, 10)
    try:
        before = period("steady use", a, usable, counter)
        if counter.read() < 2.5 * GB: print("NOT TESTED | 1 GB more in use: less than 2.5 GB free")
        else:
            eater = begin([str(TMP / "tools/eat.exe"), "1024", "120"], stdout=subprocess.PIPE, creationflags=NO_WINDOW); assert eater.stdout.readline().strip() == b"ready"; time.sleep(3)
            during = period("with 1 GB more in use", a, usable, counter); stop(eater); time.sleep(3)
            after = period("after releasing it", a, usable, counter)
            check("extra: the figures follow the 1 GB", abs((during[0] - before[0]) - (during[1] - before[1])) < .1 and during[1] - before[1] > .5, f"tracker {during[0] - before[0]:+.2f} then {after[0] - during[0]:+.2f} GB; Windows {during[1] - before[1]:+.2f} then {after[1] - during[1]:+.2f} GB")
    finally: stop_all()
    finish()
