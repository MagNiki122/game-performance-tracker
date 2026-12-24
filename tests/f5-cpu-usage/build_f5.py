"""Builds what the F5 checks need, all in tests/tmp: the helper programs, an AddressSanitizer build (32-bit, the only
one installed), and copies of the tracker with one deliberate mistake each. The project itself is built with the steps
in docs/building.md into tests/tmp/build first. Run: python build_f5.py"""
import shutil, subprocess, sys, time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "f4-game-close-detection"))
from build import dev_env, REPO, TMP
HERE = Path(__file__).resolve().parent
TOOLS, MUT = TMP / "tools", TMP / "f5-mutants"
S, G, C, T = "session.cpp", "game_detection.cpp", "clocks.cpp", "tracker.cpp"
MUTANTS = {  # name: (rule, file, old text, new text)
    "control": ("nothing broken", S, "", ""),
    "late-499": ("S2: limit 499 ms", S, "maxLateness = 500ms", "maxLateness = 499ms"),
    "late-501": ("S3: limit 501 ms", S, "maxLateness = 500ms", "maxLateness = 501ms"),
    "catch-up": ("S3: late samples are caught up", S, "now.steady - nextDue() > maxLateness", "false"),
    "drift": ("S2: delays add up, like Python", S, "    ++nextOffset_;\n    samples_", "    ++nextOffset_; start_ = now.steady - (nextOffset_ - 1s);\n    samples_"),
    "zero-hidden": ("S6: 0% shown as not available", S, "sample.cpu ? std::format", "sample.cpu && *sample.cpu > 0 ? std::format"),
    "decimals": ("S1: two decimals", S, "{:.1f}%", "{:.2f}%"),
    "utc": ("S1: UTC instead of local time", C, "std::format(\"{:02}:{:02}:{:02}\", local.wHour, local.wMinute, local.wSecond)", "std::format(\"{:02}:{:02}:{:02}\", utc.wHour, utc.wMinute, utc.wSecond)"),
    "taken-time": ("S1: shows when the sample was taken, not due", S, "const Sample sample{dueTime(now), measure(now)};", "const Sample sample{now.wall, measure(now)};"),
    "unflushed": ("S1: the line isn't shown at once", S, "usage << '\\n' << std::flush", "usage << '\\n'"),
    "switch-keeps": ("S5: a switch keeps the old session", G, "session.emplace(platform);", "if (!session) session.emplace(platform);"),
    "before-print": ("S5: measuring starts before the message", G, "out << \"Game Detected: \" << *highest << '\\n' << std::flush;", "session.emplace(platform); out << \"Game Detected: \" << *highest << '\\n' << std::flush; if (false)"),
    "close-keeps": ("S9: samples go on after a close", G, "session.reset();", ""),
    "missing-dropped": ("S8: a missing sample isn't kept", S, "samples_.push_back(sample);", "if (sample.cpu) samples_.push_back(sample);"),
    "fail-quiet": ("E1: a failed reading prints nothing", S, "    const std::string usage", "    if (!sample.cpu) return;\n    const std::string usage"),
    "fail-restarts": ("E2: a failure forgets the last good reading", S, "    if (!times)\n        return std::nullopt;", "    if (!times)\n    {\n        last_.reset();\n        return std::nullopt;\n    }"),
    "skip-restarts": ("E2: a skip forgets the last good reading", S, "        ++nextOffset_;\n\n", "    {\n        ++nextOffset_;\n        last_.reset();\n    }\n\n"),
    "start-zero": ("E3: a failed start counts from when the PC started", S, "    measure(now); // The", "    if (!measure(now)) if (!last_) last_ = Measurement{CpuTimes{0, 0}, timeAsleep(now)}; // The"),
    "sleep-covered": ("E4: sleep isn't noticed", S, "return last_ && timeAsleep(now) - last_->asleep >= shortestSleep;", "return false && now.steady == start_;"),
    "sleep-reschedules": ("E4: a new schedule after sleep", S, "            measure(now);\n        return;", "        {\n            measure(now);\n            start_ = now.steady - (nextOffset_ - 1s);\n        }\n        return;"),
    "sleep-late": ("E4: doesn't restart until the next sample", S, "        if (sleptSinceMeasurement(now))\n            measure(now);\n", ""),
    "list-fail-stops": ("E5: a failed list ends the samples", G, "        else if (!warned)", "        else if (session.reset(); !warned)"),
    "check-fixed": ("S10: 3 s from the start of a check", G, "            checkGames();\n            nextCheck = platform.readClocks().steady + pause;", "            nextCheck = platform.readClocks().steady + pause;\n            checkGames();"),
    "fast": ("not a mistake: checks every 1 ms, for soak.py", T, "seconds(3)", "milliseconds(1)"),
    "every-4s": ("S10: checks every 4 s", T, "seconds(3)", "seconds(4)"),
}
CC = "cl /nologo /std:c++20 /EHsc /W4 "
APP = ["clocks", "cpu_usage", "game_detection", "game_list", "session", "text", "tracker"]

def run(cmd, cwd, env):
    r = subprocess.run(["cmd", "/c", cmd], cwd=cwd, env=env, capture_output=True, text=True, errors="replace")
    return r.returncode, r.stdout + r.stderr

def notes(text): return [l for l in text.splitlines() if "warning" in l.lower() or "error" in l.lower()]

def mutant(name):
    rule, file, old, new = MUTANTS[name]; d = MUT / name; shutil.copytree(REPO / "cpp" / "src", d)
    code = (d / file).read_text(encoding="utf-8")
    assert not old or code.count(old) == 1, f"{name}: text to change found {code.count(old)} times"
    if old: (d / file).write_text(code.replace(old, new), encoding="utf-8")
    objs = " ".join(f"..\\base\\{o}.obj" for o in APP if o + ".cpp" != file)
    tests = "main.cpp" if name == "fast" else "..\\base\\*_tests.obj ..\\base\\tests_main.obj"
    return name, *run(f"{CC} /Od /MD {file} {objs} {tests} /Fe:t.exe advapi32.lib", d, env)

if __name__ == "__main__":
    start = time.time()
    for d in (TOOLS, MUT): shutil.rmtree(d, ignore_errors=True); d.mkdir(parents=True)
    env, env32 = dev_env(), dev_env(32)
    src = REPO / "cpp" / "src"; test = REPO / "cpp" / "tests"
    app = " ".join(f'{src / (a + ".cpp")}' for a in APP); f3 = REPO / "tests" / "f3-game-detection"
    (MUT / "base").mkdir(); (TOOLS / "asan").mkdir()
    jobs = [("stand-in", f'{CC} /O2 /MD {f3 / "stand-in.cpp"} /Fe:stand-in.exe /Fo:si.obj', TOOLS, env),
            ("api-trace", f'{CC} /O2 /MD /D_CRT_SECURE_NO_WARNINGS {f3 / "api-trace.cpp"} /Fe:api-trace.exe /Fo:at.obj user32.lib', TOOLS, env),
            ("burn", f'{CC} /O2 /MD {HERE / "burn.cpp"} /Fe:burn.exe /Fo:burn.obj', TOOLS, env),
            ("app objects", f'{CC} /O2 /MD /c /I {src} {app} {HERE / "forced.cpp"} {HERE / "probe.cpp"}', TOOLS, env),
            ("test objects", f'{CC} /Od /MD /c /I {src} {app} {test}\\*.cpp', MUT / "base", env),
            ("asan tests and probe", f'{CC} /MD /Zi /Od /fsanitize=address /I {src} {app} {test}\\*.cpp /Fe:tests.exe advapi32.lib && '
                          f'{CC} /MD /Zi /Od /fsanitize=address /I {src} {app} {HERE / "probe.cpp"} /Fe:probe.exe', TOOLS / "asan", env32)]
    with ThreadPoolExecutor(3) as pool:
        for (name, *_), (code, text) in zip(jobs, pool.map(lambda j: run(*j[1:]), jobs)):
            print("built" if code == 0 else "BUILD FAILED", "|", name, notes(text), text if code else "", flush=True)
        objs = " ".join(a + ".obj" for a in APP)
        for name in ("forced", "probe"): print(name, run(f"link /nologo {name}.obj {objs} /OUT:{name}.exe", TOOLS, env))
        for name, code, text in pool.map(mutant, MUTANTS): print("built" if code == 0 else "BUILD FAILED", "|", name, notes(text), flush=True)
    print(f"{time.time() - start:.0f} s")
