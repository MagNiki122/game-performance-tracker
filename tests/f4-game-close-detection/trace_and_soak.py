"""F4 S8: every process-related call the tracker makes through a find, switch, close and fall back (F3's api-trace).
Also handles and memory while tracking, and many sessions in a row on 'fast', a copy that checks every 1 ms. About a minute."""
import threading
from common import *
import psutil

def trace(cfg):
    a = App(f"trace{cfg}", exe=program(cfg)); hi, lo = a.games; log = a.dir / "calls.txt"; real = a.exe
    a.exe = None; a.p = begin([str(TMP / "tools" / "api-trace.exe"), str(log), "32", str(real)], stdout=subprocess.PIPE, creationflags=NO_WINDOW)
    threading.Thread(target=a._read, args=(a.p.stdout, a.lines), daemon=True).start(); a.wait_lines(len(a.header), 10)
    for change, lines in ((lambda: a.stand(lo), found(lo)), (lambda: a.stand(hi), found(hi)), (lambda: stop(g[1]), CLOSED + found(lo)), (lambda: stop(g[0]), CLOSED)):
        t = now(); r = change(); g = (g if 'g' in locals() else []) + ([r] if r else []); a.expect(f"traced {cfg}: {lines}", t, lines)
    a.p.wait(45); calls = [l for l in log.read_text().splitlines() if l.startswith("CALL")]
    other = [l for l in calls if "CreateToolhelp32Snapshot" not in l]
    check(f"S8 {cfg}: no call opens, reads or changes a process", len(calls) >= 8 and not other, f"{len(calls)} snapshots, other watched calls: {other}")

def control():
    g = begin([str(STAND), "30"], creationflags=NO_WINDOW); log = TMP / "control.txt"
    subprocess.run([str(TMP / "tools" / "api-trace.exe"), str(log), "20", str(STAND), "--open", str(g.pid)], creationflags=NO_WINDOW)
    text = log.read_text(); check("control: the tracer sees a program that opens another", "NtOpenProcess" in text and f"pid={g.pid}" in text, ""); stop(g)

def soak(label, exe, limit_kb, seconds=50):
    a = App(label, exe=exe); g = a.stand(a.games[0]); a.run(); a.wait_lines(len(a.header) + 1, 6)
    p = psutil.Process(a.p.pid); time.sleep(6); s = []
    for _ in range(seconds): s.append((p.num_handles(), p.memory_info().private // 1024)); time.sleep(1)
    half = len(s) // 2; m = [sum(x[1] for x in part) / len(part) for part in (s[:half], s[half:])]
    check(f"level while tracking, {label}", s[-1][0] <= s[0][0] and m[1] - m[0] < limit_kb and a.text() == found(a.games[0]),
          f"handles {s[0][0]} to {s[-1][0]}, private memory {s[0][1]} to {s[-1][1]} KB, halves {m[0]:.0f} and {m[1]:.0f} KB, CPU {sum(p.cpu_times()[:2]):.2f} s")
    stop(a.p); stop(g)

def many():
    a = App("many", exe=TMP / "tools" / "fast.exe").run(); n = 100; p = psutil.Process(a.p.pid); h = []
    for i in range(n):
        name = a.games[i % 2]; g = a.stand(name); a.wait_lines(len(a.header) + 3 * i + 1, 5); stop(g); a.wait_lines(len(a.header) + 3 * i + 3, 5); h.append((p.num_handles(), p.memory_info().private // 1024))
    want = [x for i in range(n) for x in found(a.games[i % 2]) + CLOSED]
    check(f"S3: {n} sessions in a row (changed copy, 1 ms checks)", a.text() == want and h[-1][0] <= h[10][0], f"{len(a.text())} lines of {len(want)}; handles {h[10][0]} to {h[-1][0]}; private memory {h[10][1]} to {h[-1][1]} KB")
    stop(a.p)

if __name__ == "__main__":
    jobs = [threading.Thread(target=f, args=x) for f, x in ((trace, ("Release",)), (trace, ("Debug",)), (control, ()), (many, ()),
            (soak, ("real", program(), 100)), (soak, ("fast", TMP / "tools" / "fast.exe", 200)))]
    try:
        for j in jobs: j.start(); time.sleep(.3)
        for j in jobs: j.join()
    finally: stop_all()
    finish()
