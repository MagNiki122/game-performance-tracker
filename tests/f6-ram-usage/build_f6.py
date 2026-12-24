"""Builds the F6 QA helpers in tests/tmp: stand-in, forced6, eat, F5's memory probe, an AddressSanitizer build (32-bit)
and copies with one deliberate mistake each. First build the project with docs/building.md into tests/tmp/build."""
import shutil, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "f4-game-close-detection"))
from build import dev_env, REPO, TMP
HERE, TOOLS, MUT = Path(__file__).resolve().parent, TMP / "tools", TMP / "f6-mutants"
SRC, TEST = REPO / "cpp" / "src", REPO / "cpp" / "tests"
APP = ["clocks", "cpu_usage", "game_detection", "game_list", "ram_usage", "session", "text", "tracker"]
R, S, H = "ram_usage.cpp", "session.cpp", "session.h"
PCT, GBS = "100.0 * inUse / static_cast<double>(ram.usable)", "inUse / (1024.0 * 1024.0 * 1024.0)"
GUARD = "if (ram.usable == 0 || ram.available > ram.usable)"
READ = "if (const std::optional<RamBytes> ram = platform_.readRam())"
KEEP = "samples_.push_back(sample);"
SHOW = "sample.ram ? std::format"
MUTANTS = {  # name: (rule, [(file, old text, new text)])
    "control": ("nothing broken", []),
    "gb-total": ("S2: GB is the total, like Python", [(R, GBS, "static_cast<double>(ram.usable) / (1024.0 * 1024.0 * 1024.0)")]),
    "gb-available": ("S2: GB is what is available", [(R, GBS, "static_cast<double>(ram.available) / (1024.0 * 1024.0 * 1024.0)")]),
    "gb-1000": ("S2: 1000^3", [(R, GBS, "inUse / 1e9")]),
    "pct-available": ("S2: percentage available", [(R, PCT, "100.0 * static_cast<double>(ram.available) / static_cast<double>(ram.usable)")]),
    "pct-of-available": ("S2: divided by available RAM", [(R, PCT, "100.0 * inUse / static_cast<double>(ram.available)")]),
    "missing-zero": ("E1: a failure becomes 0", [(S, "measure(now), std::nullopt}", "measure(now), RamUsage{0, 0}}")]),
    "kept-zero": ("E1, S6: shows not available but keeps 0", [(S, KEEP, "samples_.push_back(sample); if (!sample.ram) samples_.back().ram = RamUsage{0, 0};")]),
    "zero-missing": ("S2: 0% counts as missing", [(S, SHOW, "sample.ram && sample.ram->percent > 0 ? std::format")]),
    "ram-first": ("S4: RAM is read before CPU", [(S, "    Sample sample{dueTime(now)", "    const std::optional<RamBytes> early = platform_.readRam();\n    Sample sample{dueTime(now)"), (S, READ, "if (const std::optional<RamBytes> ram = early)")]),
    "twice": ("S3, S4: RAM is read twice", [(S, READ, "platform_.readRam();\n    " + READ)]),
    "at-start": ("S4: RAM is also read when a session starts", [(S, "    measure(now); // The", "    platform_.readRam();\n    measure(now); // The")]),
    "on-skip": ("S4: RAM is read for a skipped sample", [(S, "        ++nextOffset_;\n\n", "    {\n        ++nextOffset_;\n        platform_.readRam();\n    }\n\n")]),
    "stale": ("S4: the first reading is shown again", [(S, "sample.ram = ramUsage(*ram);", "sample.ram = !samples_.empty() && samples_[0].ram ? samples_[0].ram : ramUsage(*ram);")]),
    "needs-cpu": ("E2, E4: RAM isn't read when CPU is missing", [(S, READ, "if (const std::optional<RamBytes> ram = sample.cpu ? platform_.readRam() : std::optional<RamBytes>{})")]),
    "hidden": ("E2, E4: RAM is kept but not shown when CPU is missing", [(S, SHOW, "sample.ram && sample.cpu ? std::format")]),
    "cpu-hidden": ("E1: CPU isn't shown when RAM is missing", [(S, "sample.cpu ? std::format", "sample.cpu && sample.ram ? std::format")]),
    "no-retry": ("E1: never tries again after a failure", [(S, READ, "if (const std::optional<RamBytes> ram = !samples_.empty() && !samples_.back().ram ? std::optional<RamBytes>{} : platform_.readRam())")]),
    "no-line": ("E1: a failure prints no line", [(S, '    const std::string cpu =', "    if (!sample.ram) return;\n    const std::string cpu =")]),
    "e5-none": ("E5: both checks removed", [(R, GUARD, "if (false)")]),
    "e5-usable": ("E5: no check for no usable RAM", [(R, GUARD, "if (ram.available > ram.usable)")]),
    "e5-more": ("E5: no check for more available than usable", [(R, GUARD, "if (ram.usable == 0)")]),
    "decimals": ("S1: GB with 2 decimals", [(S, "({:.1f} GB)", "({:.2f} GB)")]),
    "not-kept": ("S6: RAM is shown but not kept", [(S, KEEP, "samples_.push_back(sample); samples_.back().ram.reset();")]),
    "size-assert": ("S6: a larger sample, compile-time check kept (must not compile)", [(H, "// Nothing if the reading is missing.", "\n    double extra = 0;")]),
    "size": ("S6: a larger sample, compile-time check removed", [(H, "// Nothing if the reading is missing.", "\n    double extra = 0;"), (H, "static_assert(sizeof(Sample) <= 48);", "")]),
}
CC = "cl /nologo /std:c++20 /EHsc /W4 "

def run(cmd, cwd, env):
    r = subprocess.run(["cmd", "/c", cmd], cwd=cwd, env=env, capture_output=True, text=True, errors="replace")
    return r.returncode, r.stdout + r.stderr

def notes(text): return [l for l in text.splitlines() if "warning" in l.lower() or "error" in l.lower()]

def mutant(name):
    changes = MUTANTS[name][1]; d = MUT / name; shutil.copytree(SRC, d); files = {f for f, *_ in changes}
    for file, old, new in changes:
        code = (d / file).read_text(encoding="utf-8")
        assert code.count(old) == 1, f"{name}: text to change found {code.count(old)} times"
        (d / file).write_text(code.replace(old, new), encoding="utf-8")
    if H in files:  # A header changed, so everything must be compiled again.
        parts = " ".join(a + ".cpp" for a in APP) + f" /I . {TEST}\\*.cpp"
    else:
        parts = " ".join(files) + " " + " ".join(f"..\\base\\{o}.obj" for o in APP if o + ".cpp" not in files) + " ..\\base\\*_tests.obj ..\\base\\tests_main.obj"
    return name, *run(f"{CC} /Od /MD {parts} /Fe:t.exe advapi32.lib", d, env)

if __name__ == "__main__":
    for d in (TOOLS, MUT): shutil.rmtree(d, ignore_errors=True); d.mkdir(parents=True)
    env, env32 = dev_env(), dev_env(32)
    app = " ".join(str(SRC / (a + ".cpp")) for a in APP); tests = f"{TEST}\\*.cpp"
    def tool(name, files, e=env, flags="/O2 /MD", out=None):
        d = TOOLS / ("obj-" + name); d.mkdir(); return name, f"{CC} {flags} /I {SRC} {files} /Fe:{TOOLS / (name + '.exe')} advapi32.lib", d, e
    (MUT / "base").mkdir()
    jobs = [tool("stand-in", REPO / "tests/f3-game-detection/stand-in.cpp"), tool("eat", HERE / "eat.cpp"), tool("forced6", f"{app} {HERE / 'forced6.cpp'}"),
            tool("probe5", f"{app} {REPO / 'tests/f5-cpu-usage/probe.cpp'}"), tool("asan-tests", f"{app} {tests}", env32, "/MD /Zi /Od /fsanitize=address"),
            tool("asan-forced6", f"{app} {HERE / 'forced6.cpp'}", env32, "/MD /Zi /Od /fsanitize=address"),
            ("base objects", f"{CC} /Od /MD /c /I {SRC} {app} {tests}", MUT / "base", env)]
    with ThreadPoolExecutor(4) as pool:
        for (name, *_), (code, text) in zip(jobs, pool.map(lambda j: run(*j[1:]), jobs)): print("built" if code == 0 else "BUILD FAILED", "|", name, notes(text), text if code else "", flush=True)
        for name, code, text in pool.map(mutant, MUTANTS): print("built" if code == 0 else "BUILD FAILED", "|", name, notes(text), flush=True)
