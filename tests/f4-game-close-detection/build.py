"""Builds what the F4 checks need, all in tests/tmp: the program with the guide's steps, the F3 tools,
and copies of the code with one deliberate mistake each (or AddressSanitizer). Run this first."""
import os, shutil, subprocess, sys, time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
TMP = REPO / "tests" / "tmp"
VS = r"C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
G, T = "src/game_detection.cpp", "src/tracker.cpp"
CLOSED = r'out << "Application Closed\nWaiting For Game...\n" << std::flush;'
GONE = "if (tracked && !findProgram(*tracked, *programs))"
FOUND = r"""out << "Game Detected: " << *highest << '\n' << std::flush;"""
HIGHEST = "highest = findHighestGame(games, *programs);"
MUTANTS = {  # name: (rule, file, old text, new text)
    "control": ("nothing broken", G, "", ""),
    "failed-is-close": ("E5: a failed list counts as closing", G, "else if (!warned)", f"if (!programs && tracked) {{ {CLOSED} tracked.reset(); }}\nif (!programs && !warned)"),
    "failed-forgets": ("E5: a failed list silently forgets the game", G, "else if (!warned)", "if (!programs) tracked.reset();\nif (!programs && !warned)"),
    "warn-again": ("E5: the message repeats", G, "warned = true;", ""),
    "warn-reset": ("E5: the message repeats after a working check", G, GONE, "warned = false;\n" + GONE),
    "to-lower": ("S6: switches to a lower game", G, HIGHEST, "highest = tracked && findProgram(games.back(), *programs) ? findProgram(games.back(), *programs) : findHighestGame(games, *programs);"),
    "never-switch": ("S5: never switches, like Python", G, "(!tracked || !sameIgnoringCase(*highest, *tracked))", "!tracked"),
    "switch-is-close": ("S5: a switch prints the closing lines", G, FOUND, f"if (tracked) {CLOSED} {FOUND}"),
    "close-is-switch": ("E3: a close is reported as a switch", G, GONE, "if (tracked && !findProgram(*tracked, *programs) && !findHighestGame(games, *programs))"),
    "lower-late": ("E2: the lower game is found a check late", G, "tracked.reset();", "tracked.reset(); std::this_thread::sleep_for(pause); continue;"),
    "exit-on-close": ("S3: the program ends after a close", G, "tracked.reset();", "std::exit(0);"),
    "any-copy": ("E1: closing one copy counts", G, GONE, "std::size_t copies = 0; const std::string counted = tracked ? *tracked : findHighestGame(games, *programs).value_or(\"\"); for (const auto& p : *programs) if (sameIgnoringCase(p, counted)) ++copies;\nstatic std::size_t before = 0; const bool fewer = tracked && copies < before; before = copies;\nif (tracked && (fewer || !findProgram(*tracked, *programs)))"),
    "case-switch": ("S1: letter case of another copy counts as a switch", G, "!sameIgnoringCase(*highest, *tracked)", "*highest != *tracked"),
    "close-unflushed": ("S2: closing lines not shown at once", G, CLOSED, CLOSED.replace(" << std::flush", "")),
    "found-unflushed": ("S5: detection not shown at once", G, FOUND, FOUND.replace(" << std::flush", "")),
    "no-waiting": ("S2: no waiting line after a close", G, r"Application Closed\nWaiting For Game...\n", r"Application Closed\n"),
    "wording": ("S2: other wording", G, "Application Closed", "Application closed"),
    "every-4s": ("S1, S2: checks every 4 seconds", T, "seconds(3)", "seconds(4)"),
    "asan": ("AddressSanitizer, nothing broken", G, "", ""),
}

def dev_env(bits=64):
    out = subprocess.run(f'cmd /s /c ""{VS.replace("64", str(bits))}" >nul && set"', capture_output=True, text=True, check=True).stdout
    return dict(line.split("=", 1) for line in out.splitlines() if "=" in line)

def build_mutant(name, env):
    rule, file, old, new = MUTANTS[name]
    d = TMP / "mutants" / name
    for part in ("src", "tests"):
        shutil.copytree(REPO / "cpp" / part, d / part)
    if old:
        code = (d / file).read_text(encoding="utf-8")
        assert code.count(old) == 1, f"{name}: text to change found {code.count(old)} times"
        (d / file).write_text(code.replace(old, new), encoding="utf-8")
    flags = "/MD /Zi /Od /fsanitize=address" if name == "asan" else "/MDd"
    cmd = f"cl /nologo /std:c++20 /EHsc /W4 {flags} /I src tests\\*.cpp src\\game_detection.cpp src\\game_list.cpp src\\text.cpp src\\tracker.cpp /Fe:t.exe advapi32.lib"
    r = subprocess.run(["cmd", "/c", cmd], cwd=d, env=env, capture_output=True, text=True)
    (d / "build.log").write_text(r.stdout + r.stderr)
    return name, r.returncode, [l for l in r.stdout.splitlines() if "warning" in l or "error" in l]

if __name__ == "__main__":
    start = time.time()
    shutil.rmtree(TMP, ignore_errors=True)
    TMP.mkdir()
    env, env32 = dev_env(), dev_env(32)  # Only the 32-bit AddressSanitizer files are installed.
    log = open(TMP / "cmake.log", "w+")
    for cmd in (f'cmake -S cpp -B tests/tmp/build -G "Visual Studio 17 2022" -A x64',
                "cmake --build tests/tmp/build --config Debug", "cmake --build tests/tmp/build --config Release"):
        code = subprocess.run(cmd, shell=True, cwd=REPO, env=env, stdout=log, stderr=subprocess.STDOUT).returncode
        print("PASS" if code == 0 else "FAIL", "|", cmd, "| exit", code)
    log.flush(); log.seek(0); text = log.read()
    print("INFO | compiler warnings in the project build:", [l for l in text.splitlines() if "warning" in l.lower()])
    print("INFO |", [l.strip() for l in text.splitlines() if "compiler identification" in l])
    prepare = REPO / "tests" / "f3-game-detection" / "prepare.ps1"
    tools = subprocess.Popen(["powershell", "-NoProfile", "-ExecutionPolicy", "RemoteSigned", "-File", str(prepare)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    with ThreadPoolExecutor(5) as pool:
        for name, code, notes in pool.map(lambda n: build_mutant(n, env32 if n == "asan" else env), MUTANTS):
            print("built" if code == 0 else "BUILD FAILED", "|", name, notes)
    print(tools.communicate()[0])
    print(f"{time.time() - start:.0f} s")
