"""F5 S10, S14 and leaks: closes just after a check (the slowest case), every process-related call while sampling
(F3's api-trace; F4 S8 must still hold), and 100 sessions in a row on a copy that checks every 1 ms. About 1.5 minutes."""
import threading
from f5 import *
from build_f5 import MUT

def messages(a): return [(t, x) for t, x in a.lines[len(a.header):] if not CPU.fullmatch(x)]
def until(a, count, limit=8):
    end = now() + limit
    while len(messages(a)) < count and now() < end: time.sleep(.002)

def slowest(i):
    a = App(f"worst{i}").run(); took = []
    for k in range(5):
        g = a.stand(a.games[k % 2]); until(a, 3 * k + 1); t0 = messages(a)[-1][0]
        time.sleep(max(0, t0 + 6.06 + .02 * i - now()))  # Two checks later, just after the second one.
        t = now(); stop(g); until(a, 3 * k + 3); took.append(messages(a)[3 * k + 1][0] - t); time.sleep(.2)
    check(f"S10: closing just after a check, run {i}", max(took) < 4, f"{', '.join(f'{x:.2f}' for x in took)} s")

def trace():
    a = App("trace"); hi, lo = a.games; log = a.dir / "calls.txt"
    a.p = begin([str(TMP / "tools/api-trace.exe"), str(log), "24", str(a.exe)], stdout=subprocess.PIPE, creationflags=NO_WINDOW)
    threading.Thread(target=a._read, args=(a.p.stdout, a.lines), daemon=True).start(); g = a.stand(hi); until(a, 1); time.sleep(8); stop(g); a.p.wait(40)
    calls = [l for l in log.read_text().splitlines() if l.startswith("CALL")]; other = [l for l in calls if "CreateToolhelp32Snapshot" not in l]
    cpu = sum(bool(CPU.fullmatch(x)) for x in a.text())
    check("S14 (F4 S8): no call opens, reads or changes a process while sampling", len(calls) >= 6 and cpu >= 7 and not other, f"{cpu} CPU lines, {len(calls)} snapshots, other watched calls: {other}")

def control():
    g = begin([str(STAND), "30"], creationflags=NO_WINDOW); log = TMP / "control.txt"
    subprocess.run([str(TMP / "tools/api-trace.exe"), str(log), "20", str(STAND), "--open", str(g.pid)], creationflags=NO_WINDOW); text = log.read_text(); stop(g)
    check("control: the tracer sees a program that opens another", "NtOpenProcess" in text and f"pid={g.pid}" in text, "")

def many():
    a = App("many", exe=MUT / "fast/t.exe").run(); p = psutil.Process(a.p.pid); use = []
    for i in range(100):
        g = a.stand(a.games[i % 2]); until(a, 3 * i + 1); time.sleep(1.1 if i % 10 == 0 else 0); stop(g); until(a, 3 * i + 3); use.append((p.num_handles(), p.memory_info().private // 1024))
    want = [x for i in range(100) for x in found(a.games[i % 2]) + CLOSED]
    check("100 sessions in a row (changed copy, 1 ms checks): right messages, handles and memory level", [x for _, x in messages(a)] == want and use[-1][0] <= use[10][0] and use[-1][1] - use[10][1] < 200,
          f"handles {use[10][0]} to {use[-1][0]}, private memory {use[10][1]} to {use[-1][1]} KB")

if __name__ == "__main__":
    jobs = [threading.Thread(target=f, args=x) for f, x in [(slowest, (i,)) for i in range(4)] + [(trace, ()), (control, ()), (many, ())]]
    try:
        for j in jobs: j.start(); time.sleep(.3)
        for j in jobs: j.join()
    finally: stop_all()
    finish()
