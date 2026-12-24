"""Shared helpers for the F4 checks. Run build.py first. Stand-ins are harmless programs, not games."""
import ctypes, os, shutil, subprocess, sys, threading, time
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
TMP = REPO / "tests" / "tmp"
STAND = TMP / "tools" / "stand-in.exe"
NO_WINDOW = subprocess.CREATE_NO_WINDOW
CLOSED = ["Application Closed", "Waiting For Game..."]
now = time.perf_counter
_started, _lock, results = [], threading.Lock(), []

def program(config="Release"):
    return TMP / "build" / config / "game-performance-tracker.exe"

def begin(*args, **kw):
    p = subprocess.Popen(*args, **kw)
    with _lock:
        _started.append(p)
    return p

def stop(p):
    if p.poll() is None:
        p.kill()
    p.wait()

def stop_all():
    for p in _started:
        stop(p)

def check(name, ok, detail):
    with _lock:
        results.append(bool(ok))
        print("PASS" if ok else "FAIL", "|", name, "|", detail, flush=True)

def finish():
    print(f"{results.count(True)} passed, {results.count(False)} failed")

class App:
    """One tracker in its own folder, with its own game names. Its lines are timed as they arrive."""
    def __init__(self, label, games=2, exe=None, listed=None, env=None):
        self.dir = TMP / "live" / f"{label}-{os.getpid()}"
        self.dir.mkdir(parents=True)
        self.games = listed or [f"qa-{label}-{i + 1}-{os.getpid()}.exe" for i in range(games)]
        (self.dir / "games.txt").write_text("\n".join(self.games) + "\n", encoding="utf-8")
        self.exe = self.dir / "game-performance-tracker.exe"
        shutil.copy(exe or program(), self.exe)
        self.env = {**os.environ, **(env or {})}
        self.lines, self.err = [], []
        self.header = ["Game Performance Tracker", f"Games in list: {len(self.games)}", *self.games, "Waiting For Game..."]

    def run(self):
        self.p = begin([str(self.exe)], stdout=subprocess.PIPE, stderr=subprocess.PIPE, creationflags=NO_WINDOW, env=self.env)
        for stream, to in ((self.p.stdout, self.lines), (self.p.stderr, self.err)):
            threading.Thread(target=self._read, args=(stream, to), daemon=True).start()
        self.wait_lines(len(self.header), 10)
        return self

    @staticmethod
    def _read(stream, to):
        for line in stream:
            to.append((now(), line.decode("utf-8").rstrip("\r\n")))

    def stand(self, name, sub="s", seconds=300):
        folder = self.dir / sub
        folder.mkdir(exist_ok=True)
        if not (folder / name).exists():
            shutil.copy(STAND, folder / name)
        return begin([str(folder / name), str(seconds)], creationflags=NO_WINDOW)

    def wait_lines(self, count, seconds):
        end = now() + seconds
        while len(self.lines) < count and now() < end:
            time.sleep(0.002)
        return len(self.lines) >= count

    def text(self):
        return [t for _, t in self.lines][len(self.header):]

    def expect(self, name, since, added, limit=4.0, quiet=0.3):
        """After an event at 'since', exactly these lines must be added in time, then nothing for 'quiet' s."""
        before = self.seen if hasattr(self, "seen") else len(self.header)
        self.wait_lines(before + len(added), limit + 2)
        time.sleep(quiet)
        got = self.lines[before:]
        took = got[len(added) - 1][0] - since if added and len(got) >= len(added) else 0.0
        ok = [t for _, t in got] == added and took < limit
        self.seen = len(self.lines)
        self.last = got[-1][0] if got else getattr(self, "last", 0)
        check(name, ok, f"{took:.2f} s; got {[t for _, t in got]}")
        return took

    def after_check(self, extra=0.15):
        """Waits until just after a check. Each reported line came from a check, and they are 3 s apart."""
        k = int((now() - self.last - extra) // 3) + 1
        time.sleep(max(0, self.last + 3.0 * k + 0.004 * k + extra - now()))

def found(name):
    return ["Game Detected: " + name]
