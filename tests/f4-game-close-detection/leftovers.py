"""Lists programs still running from tests/tmp (or test stand-ins), and with --stop ends only those in tests/tmp."""
import sys, psutil
from common import TMP
for p in psutil.process_iter(["pid", "name", "exe"]):
    exe = p.info["exe"] or ""
    if exe.lower().startswith(str(TMP).lower()):
        print(p.info["name"], p.pid, exe, flush=True)
        if "--stop" in sys.argv: p.kill(); p.wait(5)
    elif p.info["name"].lower().startswith(("qa-", "stand-in", "game-performance-tracker")):
        print("NOT FROM tests/tmp, left alone:", p.info["name"], p.pid, exe)
