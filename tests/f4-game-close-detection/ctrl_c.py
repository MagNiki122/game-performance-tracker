"""F4 S7: a real Ctrl+C while a stand-in is tracked. Each case has its own hidden console. About 25 s."""
import ctypes, json
from ctypes import wintypes
from common import *
k32 = ctypes.WinDLL("kernel32", use_last_error=True)

def screen():
    # Python can't open the console for reading its screen, so Windows is asked directly.
    k32.CreateFileW.restype = wintypes.HANDLE
    h = k32.CreateFileW("CONOUT$", 0xC0000000, 3, None, 3, 0, None)
    buf = ctypes.create_unicode_buffer(120 * 40); n = wintypes.DWORD(); info = (ctypes.c_short * 11)()
    k32.GetConsoleScreenBufferInfo(wintypes.HANDLE(h), info); width = info[0]
    k32.ReadConsoleOutputCharacterW(wintypes.HANDLE(h), buf, width * 20, wintypes._COORD(0, 0), ctypes.byref(n))
    k32.CloseHandle(wintypes.HANDLE(h))
    text = buf[:n.value]
    return [text[i:i + width].rstrip() for i in range(0, len(text), width) if text[i:i + width].strip()]

def inner(label, cfg, state, delay, result):
    a = App(label, exe=program(cfg)); hi, lo = a.games; want = a.header[:]
    k32.SetConsoleCtrlHandler(None, False)  # Being ignored is inherited, so turn it off first.
    con = open("CONOUT$", "w")
    if state == "ignores": shutil.copy(STAND, a.exe); want = []  # Control: a stand-in that ignores Ctrl+C.
    a.p = begin([str(a.exe)] + (["20", "--ignore"] if state == "ignores" else []), stdout=con, stderr=con)
    k32.SetConsoleCtrlHandler(None, True)
    def until(lines):
        want.extend(lines); end = now() + 6
        while screen() != want and now() < end: time.sleep(.01)
    until([])
    if state not in ("waiting", "ignores"): g = a.stand(lo); until(found(lo))
    if state == "switched": h = a.stand(hi); until(found(hi))
    if state == "closed": stop(g); until(CLOSED)
    time.sleep(delay); shown = screen(); alive = a.p.poll() is None
    t = now(); k32.GenerateConsoleCtrlEvent(0, 0)
    try: code = a.p.wait(3); took = now() - t
    except subprocess.TimeoutExpired: code, took = None, 99
    after = screen(); stop_all()
    Path(result).write_text(json.dumps({"took": took, "code": code, "alive": alive, "shown": shown == want, "after": after == want, "screen": after}))

if __name__ == "__main__":
    if len(sys.argv) > 1:
        try: inner(sys.argv[1], sys.argv[2], sys.argv[3], float(sys.argv[4]), sys.argv[5])
        finally: stop_all()  # Also if this helper fails, so that nothing is left running.
        sys.exit()
    cases = [("Release", "tracking", d) for d in (0.05, 0.7, 1.5, 2.2, 2.9, 3.05, 7.5)] + [("Debug", "tracking", 0.05), ("Debug", "tracking", 1.5), ("Debug", "tracking", 2.95),
             ("Release", "switched", 1.0), ("Release", "closed", 1.0), ("Release", "waiting", 1.0)]
    cases.append(("Release", "ignores", 1.0))
    ps = []
    for i, (cfg, state, d) in enumerate(cases):
        r = TMP / f"ctrlc{i}.json"; r.unlink(missing_ok=True)
        ps.append((begin([sys.executable, __file__, f"cc{i}", cfg, state, str(d), str(r)], creationflags=NO_WINDOW), r)); time.sleep(.2)
    try:
        for (p, r), (cfg, state, d) in zip(ps, cases):
            p.wait(60); v = json.loads(r.read_text()) if r.exists() else {}
            if state == "ignores": check("control: a program that ignores Ctrl+C is seen to survive it", v.get("took") == 99, ""); continue
            check(f"S7 {cfg}, {state}, {d} s later", bool(v) and v["alive"] and v["shown"] and v["after"] and v["took"] < 1,
                  f"{v.get('took', -1):.3f} s, exit code {(v.get('code') or 0) & 0xFFFFFFFF:08X}, console text right before/after: {v.get('shown')}/{v.get('after')}" + ("" if v.get("after") else f" {v.get('screen')}"))
    finally: stop_all()
    finish()
