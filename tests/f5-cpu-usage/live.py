"""F5 on the real program with stand-ins (Release), about a minute: S1, S2, S5, S6 (format), S9, S10 and S14, then the
forced copy (real tracker code, changed Windows calls) for E1 to E5 and S10's check times. Run build_f5.py first."""
import threading, traceback
from f5 import *

def split(a): return [(t, x) for t, x in a.lines[len(a.header):] if not CPU.fullmatch(x)], [(t, x) for t, x in a.lines[len(a.header):] if CPU.fullmatch(x)]
def until(a, count, limit=8):
    """Waits for this many messages other than CPU lines."""
    end = now() + limit
    while len(split(a)[0]) < count and now() < end: time.sleep(.002)
    return len(split(a)[0]) >= count
def local(t): return time.localtime(time.time() - (now() - t))

def sessions(cfg, i):
    """Finds, closes and switches with CPU lines in between."""
    a = App(f"live{cfg}{i}", exe=program(cfg)); hi, lo = a.games; a.run(); time.sleep(4 + .3 * i)
    check(f"S9 {cfg}: no CPU lines while waiting", a.text() == [], "4 s")
    g = a.stand(lo); until(a, 1); time.sleep(3.1 + .45 * i); t = now(); h = a.stand(hi); until(a, 2); switch = split(a)[0][-1][0] - t
    time.sleep(2 + .45 * i); t = now(); stop(h); until(a, 5); close = split(a)[0][2][0] - t
    time.sleep(2.2); t = now(); stop(g); until(a, 7); close2 = split(a)[0][5][0] - t; time.sleep(3.3)
    said, cpu = split(a); want = found(lo) + found(hi) + CLOSED + found(lo) + CLOSED
    check(f"S14, S10 {cfg}: messages with CPU lines between", [x for _, x in said] == want, [x for _, x in said])
    check(f"S10 {cfg}: switch and closes within 4 s", max(switch, close, close2) < 4, f"{switch:.2f}, {close:.2f}, {close2:.2f} s")
    marks = [t for t, _ in said]; late, order = [], True
    for k, (start, end) in enumerate(((0, 1), (1, 2), (4, 5))):
        inside = [t for t, _ in cpu if marks[start] < t < (marks[end])]
        late += [t - marks[start] - n for n, t in enumerate(inside, 1)]
    check(f"S2, S5 {cfg}: sample N comes N s after its session's message", all(0 <= x <= .5 for x in late) and len(late) >= 6, f"{len(late)} samples, {1000 * min(late):.0f} to {1000 * max(late):.0f} ms late")
    after = [x for t, x in cpu if t > marks[5] or marks[2] < t < marks[4]]
    check(f"S9 {cfg}: no CPU lines after a close", after == [], after)
    bad = [x for t, x in cpu if x[:8] not in (time.strftime("%H:%M:%S", local(t)), time.strftime("%H:%M:%S", local(t - .5)))]
    check(f"S1 {cfg}: the time shown is the local time", not bad and cpu, f"{len(cpu)} lines, such as {cpu[0][1]!r}; wrong {bad}")

def to_file():
    a = App("file"); path = a.dir / "out.txt"; g = a.stand(a.games[0])
    with open(path, "wb") as f: p = begin([str(a.exe)], stdout=f, creationflags=NO_WINDOW)
    time.sleep(5.4); mid = path.read_bytes().decode().splitlines(); alive = p.poll() is None; stop(p); time.sleep(.1)
    check("S1: in a file, lines appear at once and survive a forced stop", alive and mid == path.read_bytes().decode().splitlines() and len(mid) >= len(a.header) + 1 + 4, mid[len(a.header):])

def forced(label, name, verify, seconds, **env):
    log = TMP / f"{label}.log"; log.unlink(missing_ok=True)
    a = App(label, exe=TMP / "tools" / "forced.exe", env={"QA_LOG": str(log), **env}); g = a.stand(a.games[0]); a.run(); time.sleep(seconds); stop(a.p)
    ops = [(k, float(s), float(e), ok == "1") for k, s, e, ok in (l.split() for l in log.read_text().splitlines() if l.count(" ") == 3)]
    ok, detail = verify(a, [x[8:] if CPU.fullmatch(x) else x for x in a.text()], ops); check(name, ok, detail)

MISS = "  CPU not available"
def value(x): return x.startswith("  CPU ") and x.endswith("%")
def e1(a, t, ops): return (t[0].startswith("Game") and [x == MISS for x in t[1:7]] == [False, True, True, True, False, False] and all(value(x) for x in t[5:]), t)
def e3(a, t, ops): return ([x == MISS for x in t[1:6]] == [True, True, True, False, False] and all(value(x) for x in t[4:]), t)
def e4(a, t, ops):
    stamps = [x[:8] for x in a.text()[1:]]; s = [int(x[:2]) * 3600 + int(x[3:5]) * 60 + int(x[6:]) for x in stamps]; gaps = [b - c for b, c in zip(s[1:], s)]
    covered = [x for x in t[1:] if value(x) and float(x[6:-1]) > 90]
    return (max(gaps) >= 60 and sum(g > 1 for g in gaps) == 1 and not covered and sum(x == MISS for x in t) <= 1 and "Application Closed" not in t, f"gaps {gaps}; {t}")
def e5(a, t, ops): return (all(value(x) for x in t[1:]) and len(t) >= 10 and len(a.err) == 1, f"{len(t) - 1} samples while checks failed, {len(a.err)} warning; {t[-2:]}")
def s10(a, t, ops):
    reads = [o for o in ops if o[0] == "R"]; checks = [o for o in ops if o[0] == "C"]; start = reads[0][1]
    late = [r[1] - start - n for n, r in enumerate(reads)]; pause = [b[1] - c[2] for b, c in zip(checks[1:], checks)]
    return (max(late) <= .5 and min(late) >= -.001 and min(pause) >= 2.999 and max(pause) < 3.2, f"reading start {1000 * min(late):.1f} to {1000 * max(late):.1f} ms late; check pauses {[round(p, 3) for p in pause]}")

def guard(f, *args, **kw):
    try: f(*args, **kw)
    except Exception: check(f"{f.__name__} finished", False, traceback.format_exc())

if __name__ == "__main__":
    jobs = [(sessions, (c, i), {}) for c, i in (("Release", 0), ("Release", 1), ("Release", 2), ("Debug", 1))] + [(to_file, (), {}),
        (forced, ("e1", "E1, E2 (failures simulated): each failure shows a line, then it recovers", e1, 8.3), dict(QA_CPU="..FFF")),
        (forced, ("e3", "E3 (failures simulated): missing until two measurements worked", e3, 7.3), dict(QA_CPU="FFF")),
        (forced, ("e4", "E4 (sleep of 60 s simulated): session and schedule continue, no reading covers it", e4, 10), dict(QA_JUMP="4.4 60")),
        (forced, ("e4b", "E4 (sleep of 60.8 s simulated)", e4, 10), dict(QA_JUMP="4.7 60.8")),
        (forced, ("e5", "E5 (failures simulated): samples continue without the program list", e5, 14.3), dict(QA_LIST=".FFFFFFFF")),
        (forced, ("s10", "S2, S10 (logging copy): when readings and checks really start", s10, 24), {})]
    threads = [threading.Thread(target=guard, args=(f, *x), kwargs=k) for f, x, k in jobs]
    try:
        for th in threads: th.start(); time.sleep(.2)
        for th in threads: th.join()
    finally: stop_all()
    finish()
