"""S7: one real 10-minute session of the Release program with a stand-in game: skipped samples, memory and CPU use.
Then (simulated clock, real readings) 10 hours of samples through the same code. 10.5 minutes. Run nothing heavy meanwhile."""
import json
import psutil
from f6 import *

def real():
    a = App("ten"); a.stand(a.games[0], seconds=700); a.run(); a.wait_lines(len(a.header) + 1, 6)
    start = a.lines[-1][0]; p = psutil.Process(a.p.pid); cpu0, t0 = sum(p.cpu_times()[:2]), now(); use = []
    while now() < start + 600.8:
        time.sleep(max(0, min(10, start + 600.8 - now()))); m = p.memory_info(); use.append((round(now() - start), p.num_handles(), p.num_threads(), m.private // 1024, psutil.cpu_percent()))
    cpu1, t1 = sum(p.cpu_times()[:2]), now(); peak = p.memory_info().peak_pagefile // 1024
    rest = a.lines[len(a.header) + 1:]; ms = [(t - start, LINE.fullmatch(x)) for t, x in rest]; bad = [x for _, x in rest if not LINE.fullmatch(x)]
    got = {}
    for t, m in ms: got.setdefault(int(t + .001), []).append((t, m))  # The line for sample N comes 0 to 0.5 s after N s.
    skipped = [n for n in range(1, 601) if n not in got]; late = [v[0][0] - n for n, v in got.items() if n <= 600]
    missing = [sum(1 for _, m in ms if m and m[k] is None) for k in (2, 3)]; own = 100 * (cpu1 - cpu0) / (t1 - t0)
    (TMP / "ten.json").write_text(json.dumps(dict(use=use, lines=[(round(t - start, 3), x) for t, x in rest])))
    print("time s, handles, threads, private KB, whole PC's CPU %:", use[::10] + use[-1:])
    check("S7 (F5 S4), real 10 minutes: at most 6 of 600 samples skipped", len(skipped) <= 6 and not bad and all(len(v) == 1 for v in got.values()), f"{len(skipped)} skipped {skipped}, {len(got)} lines; bad {bad}; missing CPU, RAM {missing}; lines {1000 * min(late):.0f} to {1000 * max(late):.0f} ms after due")
    check("S7 (F5 S11), real 10 minutes: private memory at most 10 MB", peak <= 10240, f"highest {peak} KB, last {use[-1][3]} KB")
    check("S7 (F5 S11), real 10 minutes: at most 2% of one core", own <= 2, f"{own:.3f}% ({cpu1 - cpu0:.3f} s in {t1 - t0:.1f} s)")
    check("extra: handles and threads stay level", use[-1][1] <= use[0][1] and use[-1][2] <= use[0][2], f"handles {use[0][1]} to {use[-1][1]}, threads {use[0][2]} to {use[-1][2]}")

def simulated(waiting):
    out = TMP / f"ten-hours{waiting}.txt"; r = subprocess.run([str(TMP / "tools/probe5.exe"), "memory", str(out)] + (["waiting"] if waiting else []), capture_output=True, text=True, timeout=300)
    last = r.stdout.strip().splitlines()[-1]; lines = [x for x in out.read_text().splitlines() if "  CPU " in x]; peak = float(re.search(r"highest ([\d.]+) MB; highest alloc", last)[1])
    if waiting: print("control without a session:", last); return
    print("\n".join(r.stdout.strip().splitlines()[:-1]))
    check("S7 (F5 S11), 10 hours simulated: private memory at most 10 MB", peak <= 10 and len(lines) == 36000 and all(LINE.fullmatch(x) for x in lines), f"{len(lines)} lines; {last}")

if __name__ == "__main__":
    try:
        simulated(""); simulated("waiting")
        if "quick" not in sys.argv: real()
    finally: stop_all()
    finish()
