"""Runs the project's automated tests: Debug, Release, AddressSanitizer, and against each broken copy, which must fail.
Also QA's random simulated sessions (probe.cpp), normally and under AddressSanitizer. About a minute. Run build_f5.py first."""
import re, subprocess
from concurrent.futures import ThreadPoolExecutor
from f5 import *
from build_f5 import MUTANTS, MUT, TOOLS, dev_env

env, env32 = dev_env(), dev_env(32)
def run(job):
    name, cmd, e = job
    try:
        r = subprocess.run([str(x) for x in cmd], env=e, capture_output=True, timeout=200, creationflags=NO_WINDOW)
        return name, r.returncode, (r.stdout + r.stderr).decode("utf-8", "replace")
    except subprocess.TimeoutExpired: return name, "hung", "no output"

good = [("automated tests, Debug", [TMP / "build/Debug/tracker-tests.exe"], env), ("automated tests, Release", [TMP / "build/Release/tracker-tests.exe"], env),
        ("automated tests, AddressSanitizer", [TOOLS / "asan/tests.exe"], env32), ("random sessions", [TOOLS / "probe.exe", "fuzz", "3000"], env),
        ("random sessions, AddressSanitizer", [TOOLS / "asan/probe.exe", "fuzz", "120"], env32)]
if __name__ == "__main__":
    with ThreadPoolExecutor(8) as pool:
        for name, code, out in pool.map(run, good):
            check(name, code == 0 and "AddressSanitizer" not in out and not re.search(r"^FAIL", out, re.M), f"exit {code}; " + ("" if code == 0 else out[-1500:]) + out.strip().splitlines()[-1])
        for name, code, out in pool.map(run, [(m, [MUT / m / "t.exe"], env) for m in MUTANTS if m != 'fast']):
            failed = re.findall(r"^FAIL  (.*?)\r?$", out, re.M); rule = MUTANTS[name][0]
            if name == "control": check(rule, code == 0 and not failed, f"exit {code}")
            else: check(f"caught: {name}, {rule}", code not in (0, "hung") and failed, f"exit {code}; {len(failed)} FAIL lines: {'; '.join(failed[:2])}")
    finish()
