"""F5 S10: a real Ctrl+C while CPU lines are printing in a console. Each case has its own hidden console. About 20 s."""
import importlib.util, json
from f5 import *
spec = importlib.util.spec_from_file_location("f4_ctrl_c", Path(__file__).resolve().parents[1] / "f4-game-close-detection" / "ctrl_c.py")
f4 = importlib.util.module_from_spec(spec); spec.loader.exec_module(f4); k32, screen = f4.k32, f4.screen

def inner(label, cfg, delay, result):
    a = App(label, exe=program(cfg)); g = a.stand(a.games[0]); want = a.header + found(a.games[0])
    k32.SetConsoleCtrlHandler(None, False)  # Being ignored is inherited, so turn it off first.
    con = open("CONOUT$", "w"); a.p = begin([str(a.exe)], stdout=con, stderr=con); k32.SetConsoleCtrlHandler(None, True)
    end = now() + 12
    while len(screen()) < len(want) + 3 and now() < end: time.sleep(.005)
    time.sleep(delay); alive = a.p.poll() is None; before = screen(); t = now(); k32.GenerateConsoleCtrlEvent(0, 0)
    try: code = a.p.wait(3); took = now() - t
    except subprocess.TimeoutExpired: code, took = None, 99
    after = screen(); stop_all(); cpu = after[len(want):]
    ok = alive and before[:len(want)] == want and len(cpu) >= 3 and all(CPU.fullmatch(x) for x in cpu) and len(after) - len(before) <= 1
    Path(result).write_text(json.dumps(dict(took=took, code=code, ok=ok, last=after[-2:])))

if __name__ == "__main__":
    if len(sys.argv) > 1:
        try: inner(sys.argv[1], sys.argv[2], float(sys.argv[3]), sys.argv[4])
        finally: stop_all()
        sys.exit()
    ps = []
    for i, (cfg, d) in enumerate([("Release", x) for x in (0, .2, .45, .7, .9, .99, 1.5, 2.95)] + [("Debug", x) for x in (0, .5, .97)]):
        r = TMP / f"f5cc{i}.json"; r.unlink(missing_ok=True)
        ps.append((begin([sys.executable, __file__, f"f5cc{i}", cfg, str(d), str(r)], creationflags=NO_WINDOW), r, cfg, d)); time.sleep(.2)
    try:
        for p, r, cfg, d in ps:
            p.wait(60); v = json.loads(r.read_text()) if r.exists() else {}
            check(f"S10: Ctrl+C, {cfg}, {d} s after the third CPU line", v.get("ok") and v["took"] < 1, f"{v.get('took', -1):.3f} s, exit code {(v.get('code') or 0) & 0xFFFFFFFF:08X}, last lines {v.get('last')}")
    finally: stop_all()
    finish()
