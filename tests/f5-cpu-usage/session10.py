"""F5 S2, S4, S6 and S11: one genuine 10-minute session of the Release program, tracking a stand-in. 10.3 minutes.
Run nothing heavy meanwhile. Writes tests/tmp/session10.json and prints the results. Run build_f5.py first."""
import json
from f5 import *

if __name__ == "__main__":
    a = App("ten"); g = a.stand(a.games[0], seconds=700); a.run(); a.wait_lines(len(a.header) + 1, 6)
    start = a.lines[-1][0]; wall = time.time(); p = psutil.Process(a.p.pid)
    cpu0, cyc0, t0 = sum(p.cpu_times()[:2]), cycles(a.p.pid), now(); use = []
    try:
        while now() < start + 600.8:
            time.sleep(max(0, min(10, start + 600.8 - now())))
            m = p.memory_info(); use.append((round(now() - start, 1), p.num_handles(), p.num_threads(), m.private // 1024, sum(p.cpu_times()[:2]), psutil.cpu_percent()))
        cpu1, cyc1, t1 = sum(p.cpu_times()[:2]), cycles(a.p.pid), now(); peak = p.memory_info().peak_pagefile // 1024
    finally: stop_all()
    lines = [(t, x) for t, x in a.lines[len(a.header) + 1:]]
    bad = [x for _, x in lines if not CPU.fullmatch(x)]
    got = {}
    for t, x in lines: got[round(t - start - 0.05)] = (t - start, x)  # Lines come 0 to 0.5 s after they are due.
    skipped = [n for n in range(1, 601) if n not in got]
    late = sorted((got[n][0] - n, n) for n in got if n <= 600)
    stamps = [x[:8] for n, (_, x) in sorted(got.items())]
    secs = [int(s[:2]) * 3600 + int(s[3:5]) * 60 + int(s[6:]) for s in stamps]; first = secs[0] - 1
    jumps = [stamps[i] for i, (n, _) in enumerate(sorted(got.items())) if (secs[i] - first) != n]
    values = [float(x[14:-1]) for _, (_, x) in sorted(got.items()) if x.endswith("%")]
    span = t1 - t0
    r = dict(started=time.strftime("%H:%M:%S", time.localtime(wall)), skipped=skipped, unexpected=bad, not_available=sum("not" in x for _, x in lines),
             late_ms=[round(1000 * late[i][0]) for i in (0, len(late) // 2, int(len(late) * .99), -1)], latest_sample=late[-1][1], time_not_matching=jumps,
             average_cpu=round(sum(values) / len(values), 1), zeros=values.count(0.0), own_cpu_percent=round(100 * (cpu1 - cpu0) / span, 3),
             own_cycles_percent=round(100 * (cyc1 - cyc0) / tsc() / span, 3), measured_seconds=round(span, 1), peak_private_kb=peak, use=use[::6] + use[-1:])
    (TMP / "session10.json").write_text(json.dumps(dict(r, use=use, lines=[(round(t - start, 3), x) for t, x in lines])))
    for k, v in r.items(): print(k, v)
    check("S4: at most 6 of 600 samples skipped", len(skipped) <= 6 and not bad, f"{len(skipped)} skipped")
    check("S2: every line within 0.5 s of when it was due (seen from outside, so including printing)", late[-1][0] <= .5 and late[0][0] >= 0, f"{r['late_ms']} ms: lowest, median, 99%, highest")
    check("S11: at most 2% of one core over 10 minutes", max(r["own_cpu_percent"], r["own_cycles_percent"]) <= 2, f"{r['own_cpu_percent']}% by CPU time, {r['own_cycles_percent']}% by cycles")
    check("S11: private memory of this session under 10 MB", peak < 10240, f"highest {peak} KB")
    check("handles stay level", use[-1][1] <= use[0][1], f"{use[0][1]} to {use[-1][1]}")
