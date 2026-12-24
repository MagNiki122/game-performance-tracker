"""Runs the project's automated tests against each deliberately broken copy, and an AddressSanitizer build.
Each broken copy must give a FAIL line and an exit code other than 0. About a minute. Run build.py first."""
import re, subprocess
from concurrent.futures import ThreadPoolExecutor
from common import *
from build import MUTANTS, dev_env

def run(name):
    d = TMP / "mutants" / name
    if not (d / "t.exe").exists():
        return name, None, ""
    try:
        r = subprocess.run([str(d / "t.exe")], cwd=d, env=env32 if name == "asan" else env, capture_output=True, timeout=90, creationflags=NO_WINDOW)
        return name, r.returncode, (r.stdout + r.stderr).decode("utf-8", "replace")
    except subprocess.TimeoutExpired:
        return name, "hung", ""

env, env32 = dev_env(), dev_env(32)  # env32 has the folder of the 32-bit AddressSanitizer DLL.
with ThreadPoolExecutor(8) as pool:
    for name, code, out in pool.map(run, MUTANTS):
        rule = MUTANTS[name][0]
        failed = re.findall(r"^FAIL  (.*?)\r?$", out, re.M)
        if code is None: print("NOT TESTED |", name, "| didn't build")
        elif name in ("control", "asan"): check(f"{name}: {rule}", code == 0 and not failed and "AddressSanitizer" not in out, f"exit {code}; {out.strip().splitlines()[-1]}; {failed}")
        else: check(f"caught: {rule}", code not in (0, "hung") and failed, f"exit {code}; {len(failed)} FAIL lines: {'; '.join(failed[:2])}")
finish()
