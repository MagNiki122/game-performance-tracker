"""Shared by the F5 checks: F4's helpers plus the CPU line's format and a counter for the tracker's own CPU cycles."""
import ctypes, re, sys, time
from ctypes import wintypes
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "f4-game-close-detection"))
from common import *
import psutil
CPU = re.compile(r"\d\d:\d\d:\d\d  CPU (?:(?:\d|[1-9]\d|100)\.\d%|not available)")
_k = ctypes.WinDLL("kernel32", use_last_error=True)
_k.OpenProcess.restype = _k.GetCurrentThread.restype = wintypes.HANDLE

def cycles(pid):
    """Exact CPU use of a process this test started. Windows' CPU time is counted in steps of 15.6 ms."""
    h = wintypes.HANDLE(_k.OpenProcess(0x1000, False, pid)); n = ctypes.c_ulonglong()
    assert _k.QueryProcessCycleTime(h, ctypes.byref(n)); _k.CloseHandle(h)
    return n.value

def tsc():
    """How many cycles a second that counter counts, from a busy second on this thread."""
    h, a, b, best = wintypes.HANDLE(_k.GetCurrentThread()), ctypes.c_ulonglong(), ctypes.c_ulonglong(), 0
    for _ in range(5):
        _k.QueryThreadCycleTime(h, ctypes.byref(a)); t = now()
        while now() < t + .2: pass
        _k.QueryThreadCycleTime(h, ctypes.byref(b)); best = max(best, (b.value - a.value) / (now() - t))
    return best
