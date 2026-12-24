"""F4 S1 to S6 and E1 to E5 on the real program with stand-ins, about a minute. All cases run at once.
Expected lines come from docs/specs/game-close-detection.md."""
import threading, time, traceback
from common import *

times = []
def T(v): times.append(v)

def sessions(cfg):
    a = App(f"sess{cfg}", exe=program(cfg)).run(); hi, lo = a.games
    t = now(); g = a.stand(hi); a.expect(f"S1 {cfg}: found", t, found(hi))
    for i, (name, offset) in enumerate([(lo, 0.1), (hi, 1.4), (hi, 2.7), (lo, 0.1), (lo, 2.0)]):
        a.after_check(offset); t = now(); stop(g)
        T(a.expect(f"S2 {cfg}: close {i + 1}, {offset} s after a check", t, CLOSED))
        check(f"S1 {cfg}: still running", a.p.poll() is None, "")
        t = now(); g = a.stand(name); a.expect(f"S3/S4 {cfg}: session {i + 2} starts", t, found(name))
    t = now(); time.sleep(6.5); a.expect(f"S1 {cfg}: nothing repeated while tracking", t, [])

def switch():
    a = App("switch", 3).run(); hi, mid, lo = a.games
    t = now(); l = a.stand(lo); a.expect("S5 setup: lowest found", t, found(lo))
    a.after_check(0.1); t = now(); m = a.stand(mid); T(a.expect("S5: switch to middle, just after a check", t, found(mid)))
    a.after_check(0.1); t = now(); h = a.stand(hi); T(a.expect("S5: switch to highest", t, found(hi)))
    t = now(); stop(m); a.expect("S6: closing an untracked lower game prints nothing", t, [], quiet=4)
    t = now(); m = a.stand(mid); a.expect("S6: starting a lower game prints nothing", t, [], quiet=6.5)
    a.after_check(0.1); t = now(); stop(h); T(a.expect("E2: next highest is tracked", t, CLOSED + found(mid)))
    t = now(); stop(l); stop(m); T(a.expect("S2: both others closed together", t, CLOSED))

def copies():
    a = App("Copies").run(); hi, _ = a.games
    t = now(); g = [a.stand(hi, "s1"), a.stand(hi, "s2"), a.stand(hi.upper(), "s3")]
    # Windows' order of copies decides which spelling is shown, so either is right.
    a.wait_lines(len(a.header) + 1, 6); time.sleep(.2); a.seen = len(a.lines); a.last = a.lines[-1][0]
    check("E1: three copies are found once", len(a.text()) == 1 and a.text()[0].lower() == ("Game Detected: " + hi).lower(), a.text())
    for i in range(2):
        t = now(); stop(g[i]); a.expect(f"E1: closing copy {i + 1} of 3 prints nothing", t, [], quiet=4.2)
    a.after_check(0.1); t = now(); stop(g[2]); T(a.expect("E1: closing the last copy", t, CLOSED))

def close_and_higher():
    a = App("e3").run(); hi, lo = a.games
    t = now(); l = a.stand(lo); a.expect("E3 setup", t, found(lo))
    a.after_check(); t = now(); stop(l); h = a.stand(hi); T(a.expect("E3: gone and higher in one check", t, CLOSED + found(hi)))
    a.after_check(); t = now(); stop(h); h = a.stand(hi); a.expect("E4: restart between two checks prints nothing", t, [], quiet=6.5)
    t = now(); stop(h); T(a.expect("E4: the continued session still closes", t, CLOSED))

def own_exit():
    a = App("exit").run(); hi, _ = a.games
    t = now(); g = a.stand(hi, seconds=8); a.expect("S2 setup", t, found(hi))
    g.wait(); T(a.expect("S2: the game ends by itself", now(), CLOSED))

def to_file():
    a = App("file"); hi, lo = a.games; path = a.dir / "out.txt"
    with open(path, "wb") as f:
        p = begin([str(a.exe)], stdout=f, creationflags=NO_WINDOW)
    def until(tail, t, name):
        want = "\r\n".join(a.header + tail) + "\r\n"
        while path.read_bytes().decode() != want and now() < t + 5: time.sleep(.005)
        d = now() - t; check(name, d < 4 and p.poll() is None, f"{d:.2f} s, file complete while the program runs")
    until([], now(), "S1 to a file: waiting line")
    t = now(); l = a.stand(lo); until(found(lo), t, "to a file: detection")
    t = now(); h = a.stand(hi); until(found(lo) + found(hi), t, "S5 to a file: switch")
    t = now(); stop(h); stop(l); until(found(lo) + found(hi) + CLOSED, t, "S2 to a file: close")

def failing(label, plan, close_at, back_at, expected, name):
    """A changed copy: Windows' list fails on demand (F3's 'forced'). One plan letter per check, S/F/N fail."""
    a = App(label, exe=TMP / "tools" / "forced.exe", env={"QA_PLAN": plan, "QA_LOG": str(TMP / f"{label}.log")})
    hi, _ = a.games; g = a.stand(hi); a.run()
    log = TMP / f"{label}.log"
    def checks(): return len(log.read_text().splitlines()) if log.exists() else 0
    def wait(n):
        while checks() < n: time.sleep(.01)
        time.sleep(.3)
    wait(close_at); stop(g)
    if back_at: wait(back_at); g = a.stand(hi)
    wait(len(plan) - 1); early = a.text(); wait(len(plan) + 1)
    want = [x.replace("$", hi) for x in expected]
    check(name, a.text() == want and early == want[:1] and len(a.err) == 1 and "couldn't provide" in a.err[0][1],
          f"plan {plan}; before the last planned check {early}; end {a.text()}; {len(a.err)} warning(s)")

def guard(f, *args):
    try: f(*args)
    except Exception: check(f"{f.__name__} finished", False, traceback.format_exc())

if __name__ == "__main__":
    start = now()
    jobs = [(sessions, "Release"), (sessions, "Debug"), (switch,), (copies,), (close_and_higher,), (own_exit,), (to_file,),
            (failing, "e5a", ".SFNS.", 1, 0, ["Game Detected: $"] + CLOSED, "E5 (simulated): failures aren't a close; a real close is seen at the next working check"),
            (failing, "e5b", "S.SFN.", 2, 4, ["Game Detected: $"], "E5 (simulated): one message for waiting and tracking; closed and back while failing continues")]
    threads = [threading.Thread(target=guard, args=j) for j in jobs]
    try:
        for th in threads: th.start(); time.sleep(.25)
        for th in threads: th.join()
        print(f"INFO | {len(times)} close and switch times: min {min(times):.2f}, max {max(times):.2f} s (limit 4)")
    finally:
        stop_all()
    finish(); print(f"{now() - start:.0f} s")
