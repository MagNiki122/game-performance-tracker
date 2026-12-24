"""F6 on the real program with a stand-in game (S1, S4), then on the real tracker code with changed Windows calls
(S2 to S4 and E1 to E5, simulated failures). About 25 seconds."""
import threading, traceback
from f6 import *

def forced(label, name, seconds, verify, **env):
    log = TMP / f"{label}.log"; log.unlink(missing_ok=True)
    a = App(label, exe=TMP / "tools/forced6.exe", env={"QA_LOG": str(log), **env}); a.run(); wait = 3.5 if label == "order" else 0
    time.sleep(wait); g = a.stand(a.games[0]); time.sleep(seconds); alive = a.p.poll() is None; stop(a.p); stop(g); time.sleep(.1)
    ops = [l.split() for l in log.read_text().splitlines()]; ops = [(o[0], float(o[1]), float(o[2]), o[3] == "1", *map(int, o[4:])) for o in ops if len(o) in (4, 6)]
    lines = [x for x in a.text() if "  CPU " in x]; ms = [LINE.fullmatch(x) for x in lines]; ram = [o for o in ops if o[0] == "M"]
    same = all(ms) and len(ram) - len(ms) in (0, 1) and all(ram_ok(m, o[4] if o[3] else None, o[5]) for m, o in zip(ms, ram))
    check(f"S2, S3 {label}: each line's RAM is right for its one logged reading", same and lines, f"{len(lines)} lines, {len(ram)} RAM readings; {lines[-1:]}")
    ok, detail = verify([x[10:] for x in lines], ms, ops, a); check(name, ok and alive, detail)

def missing(cpu, ram):
    def f(t, ms, ops, a):
        got = [("." if m[2] else "F") + ("." if m[3] else "F") for m in ms if m][:len(cpu)]
        return len(ms) >= len(cpu) and got == [c + r for c, r in zip(cpu, ram)], t[:len(cpu)]
    return f

def order(t, ms, ops, a):
    after = all(ops[k - 1][0] == "R" and ops[k][1] - ops[k - 1][2] < .02 for k, o in enumerate(ops) if o[0] == "M")
    first = next(k for k, o in enumerate(ops) if o[0] == "R"); waited = sum(o[0] == "C" for o in ops[:first])
    s = [int(m[1][3:5]) * 60 + int(m[1][6:]) for m in ms]; gaps = [(y - x) % 3600 for x, y in zip(s, s[1:])]; reads = sum(o[0] == "R" for o in ops); rams = sum(o[0] == "M" for o in ops)
    none_waiting = all(o[0] == "C" for o in ops[:first]) and waited >= 2
    return after and none_waiting and max(gaps) == 2 and reads == rams + 1, f"{waited} checks before the game with no readings; {reads} CPU readings (1 is the start), {rams} RAM readings, {len(ms)} lines; seconds between lines {gaps}; most time from CPU to RAM {max(1e6 * (ops[k][1] - ops[k - 1][2]) for k, o in enumerate(ops) if o[0] == 'M'):.0f} us"

def slept(t, ms, ops, a):
    s = [int(m[1][:2]) * 3600 + int(m[1][3:5]) * 60 + int(m[1][6:]) for m in ms]; gaps = [(y - x) % 86400 for x, y in zip(s, s[1:])]
    return max(gaps) >= 60 and all(m[3] for m in ms) and len(ms) >= 6, f"seconds between lines {gaps}; {t}"

def real(cfg):
    a = App("real" + cfg, exe=program(cfg)).run(); time.sleep(3.6); quiet = a.text(); g = a.stand(a.games[0]); a.wait_lines(len(a.header) + 6, 12); lines = a.text(); stop(g); time.sleep(3.6)
    after = a.text(); after = after[after.index("Application Closed"):] if "Application Closed" in after else ["no close"]; stop(a.p)
    check(f"S1 real program, {cfg}: one line per sample in the spec's format", lines[:1] == found(a.games[0]) and len(lines) >= 6 and all(LINE.fullmatch(x) and "not" not in x for x in lines[1:]), lines[1:])
    check(f"S4 real program, {cfg}: no lines while waiting, before or after a game", quiet == [] and after == CLOSED, f"{quiet} {after}")

def guard(f, *args, **kw):
    try: f(*args, **kw)
    except Exception: check(f"{f.__name__} {args[:1]} finished", False, traceback.format_exc())

if __name__ == "__main__":
    jobs = [(real, ("Release",), {}), (real, ("Debug",), {}),
        (forced, ("order", "S4: RAM once per sample, right after CPU; none while waiting or for a skipped sample", 15, order), dict(QA_SLOW="1700")),
        (forced, ("e1", "E1 (simulated): only RAM fails, then it recovers", 11.5, missing(".......", ".FFF...")), dict(QA_RAM=".FFF")),
        (forced, ("e2", "E2 (simulated): only CPU fails", 11.5, missing(".FF....", ".......")), dict(QA_CPU="..FF")),
        (forced, ("e3", "E3 (simulated): both fail, then both recover", 11.5, missing(".FF....", ".FF....")), dict(QA_CPU="..FF", QA_RAM=".FF")),
        (forced, ("e4start", "E4 (simulated): failed starting measurement, RAM still shown", 11.5, missing("F......", ".......")), dict(QA_CPU="F")),
        (forced, ("e4sleep", "E4 (60.8 s sleep simulated): RAM shown on every line", 10, slept), dict(QA_JUMP="4.7 60.8")),
        (forced, ("e5", "E5 (simulated): no usable RAM, and more available than usable", 11.5, missing(".......", ".FFF...")), dict(QA_RAM=".ZMZ"))]
    threads = [threading.Thread(target=guard, args=(f, *x), kwargs=k) for f, x, k in jobs]
    try:
        for th in threads: th.start(); time.sleep(.15)
        for th in threads: th.join()
    finally: stop_all()
    finish()
