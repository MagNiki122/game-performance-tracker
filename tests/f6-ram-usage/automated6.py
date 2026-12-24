"""S8 and S10: the project's automated tests (Debug, Release, AddressSanitizer), then against each broken copy, which
must fail. Also random simulated sessions checked against S2, S3, S4, S6, E1 to E3 and E5. Run build_f6.py first."""
from concurrent.futures import ThreadPoolExecutor
from f6 import *
from build_f6 import MUTANTS, MUT, TOOLS, dev_env
env, env32 = dev_env(), dev_env(32)

def run(job):
    name, cmd, e = job
    try: r = subprocess.run([str(x) for x in cmd], env=e, capture_output=True, timeout=200, creationflags=NO_WINDOW)
    except subprocess.TimeoutExpired: return name, "hung", ""
    return name, r.returncode, (r.stdout + r.stderr).decode("utf-8", "replace").replace("\r", "")

def random_session(name, code, out, count):
    lines = out.splitlines(); wrong, seen, kinds, i = [], [], dict(good=0, failed=0, nonsense=0, both=0), 0
    while i < len(lines) and lines[i].startswith("IN "):
        cpu, ram, usable, available, reads = map(int, lines[i].split()[1:]); m = LINE.fullmatch(lines[i + 1])
        ok = m and reads == 1 and ram_ok(m, usable if ram else None, available) and (cpu or m[2] is None)
        nonsense = usable == 0 or available > usable; kinds["failed" if not ram else "nonsense" if nonsense else "good"] += 1; kinds["both"] += not cpu and not ram
        if not ok: wrong.append(lines[i:i + 2])
        seen.append((m, None if not ram or nonsense else (usable - available, usable))); i += 2
    kept = [[float(x) for x in l.split()[1:]] for l in lines if l.startswith("KEPT ")]; bad = 0
    for n, ((m, want), (at, c, pct, gb)) in enumerate(zip(seen, kept)):
        good = (pct, gb) == (-1, -1) if want is None else abs(pct - 100 * want[0] / want[1]) < 1e-9 and abs(gb - want[0] / GB) < 1e-9
        bad += not (m and good and at == kept[0][0] + n and (c == -1) == (m[2] is None) and (c == -1 or abs(c - float(m[2])) <= .0501))
    size = int(lines[-1].split()[1]) if lines and lines[-1].startswith("SIZE") else 999
    check(f"{name}: S2, S3, S4, E1 to E3, E5 lines", code == 0 and not wrong and len(seen) == count, f"{len(seen)} samples, {kinds}; wrong {wrong[:3]}")
    check(f"{name}: S6 every sample's time, CPU and both RAM values kept, missing never 0", len(kept) == count and not bad and size <= 48, f"{len(kept)} kept, {bad} wrong, {size} bytes each ({'32' if 'Addr' in name else '64'}-bit)")

if __name__ == "__main__":
    good = [("automated tests, Debug", [TMP / "build/Debug/tracker-tests.exe"], env), ("automated tests, Release", [TMP / "build/Release/tracker-tests.exe"], env), ("automated tests, AddressSanitizer", [TOOLS / "asan-tests.exe"], env32)]
    with ThreadPoolExecutor(6) as pool:
        for name, code, out in pool.map(run, good):
            check(name, code == 0 and "AddressSanitizer" not in out and not re.search(r"^FAIL", out, re.M), f"exit {code}; {out.strip().splitlines()[-1:]}" + (out[-1500:] if code else ""))
        for name, code, out in pool.map(run, [("random session", [TOOLS / "forced6.exe", "fuzz", 60000, 1], env), ("random session, AddressSanitizer", [TOOLS / "asan-forced6.exe", "fuzz", 60000, 2], env32)]): random_session(name, code, out, 60000)
        jobs = [(m, [MUT / m / "t.exe"], env) for m in MUTANTS if (MUT / m / "t.exe").exists()]
        check("caught: size-assert, by the compiler", not (MUT / "size-assert/t.exe").exists(), "did not compile")
        for name, code, out in pool.map(run, jobs):
            failed = re.findall(r"^FAIL  (.*)$", out, re.M); rule = MUTANTS[name][0]
            if name == "control": check(rule, code == 0 and not failed, f"exit {code}")
            else: check(f"caught: {name}, {rule}", code != 0 and code != "hung" and bool(failed), f"exit {code}; {len(failed)} FAIL: {'; '.join(failed[:3])}")
    finish()
