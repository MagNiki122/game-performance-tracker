# F1: C++ project skeleton

**Status:** Approved by the user, 2026-12-23

The user approved this spec along with the answers to Q14 and Q15. No open questions remain. Any later change to the requirements sets the status back to Draft until the user approves it again.

## Goal

A minimal C++ program that you can build and run on Windows by following written steps. It does nothing with games or sensors yet; it is the base the later features are added to.

## Python reference

None for the build: this is new. For context, the Python version has no build or run steps.

- `README.md:1-10` lists project phases but not how to run anything.
- `requirements.txt` is empty, although the code imports `psutil` (`src/gpl/detection.py:1`, `src/gpl/metrics.py:1`) and `wmi` (`src/gpl/test_gpu.py:2`).
- `src/gpl/main.py:33` starts work as soon as the file is run. There are no command-line options.

## Prerequisites

Checked on the laptop on 2026-12-23:

| Tool | On the laptop |
|---|---|
| Visual Studio Community 2022 | Installed, version 17.14.37027.9 |
| C++ x64/x86 build tools | Installed: MSVC toolset 14.44, compiler 19.44.35224. A small C++20 test program compiled at `/W4` with no warnings and ran. |
| Windows SDK | Installed, version 10.0.26100.0 |
| CMake | Missing when checked. Installed later the same day as the Visual Studio component, version 3.31.6. |

The full "Desktop development with C++" workload is not installed, only its compiler component.

**F1 can't be built without CMake.** On 2026-12-23 the user gave permission to install one component on the laptop: "C++ CMake tools for Windows" (`Microsoft.VisualStudio.Component.VC.CMake.Project`). The permission doesn't cover anything else, or the desktop. `cmake` from this component is normally available only in a Visual Studio developer terminal, so that is the documented terminal.

The desktop's tools and Windows version haven't been checked.

## Acceptance criteria

- **S1:** From a fresh clone, on a PC with the documented tools installed, following the build steps in `docs/building.md` exactly as written uses CMake and MSVC to produce `game-performance-tracker.exe` without errors.
- **S2:** Running the program with the documented run step prints one line, exactly `Game Performance Tracker`, and nothing else. The program then closes without waiting for input.
- **S3:** The program's exit code is 0.
- **S4:** `docs/building.md` starts from a PC with no developer tools. It says how to install each tool, which version the steps were checked with, the lowest CMake version the project accepts, and which terminal to use. CMake is installed as the Visual Studio component "C++ CMake tools for Windows", and the terminal is a Visual Studio developer terminal. `README.md` links to this file.
- **S5:** `docs/building.md` says what a successful build looks like, where the built program is, and what running it should show.
- **S6:** After a build and a run, `git status --short` lists no files that it didn't list before.
- **S7:** Building a second time with no changes succeeds.
- **S8:** After changing the text the program prints and following the build steps again, the program prints the new text.
- **S9:** The documented steps cover both Debug and Release. Each builds, produces a 64-bit program, and meets S2 and S3 on 64-bit Windows 11.
- **S10:** Every C++ file is compiled at warning level `/W4`. A complete rebuild shows no compiler warnings in Debug or Release. If a warning is added on purpose, the build shows it and still succeeds.
- **S11:** All C++ source and CMake files are in a new top-level `cpp/` folder, and nothing in `src/gpl/` has changed.
- **S12:** Every C++ file is compiled as C++20.
- **S13:** No automated tests or test framework are added.
- **S14:** S1 to S3 and S9 pass on both the laptop and the desktop. The desktop result is "not tested" until the user runs the steps there.
- **S15:** `docs/building.md` explains how to send all build output to a folder of your choice. Following that with `tests/tmp/` puts every generated file there and none elsewhere in the repo.

## Edge cases

- **E1:** A required tool is missing, as CMake was when the laptop was checked. The steps say how to check for each tool. Following the build steps anyway ends in an error, not a reported success.
- **E2:** The build is run from a terminal other than a Visual Studio developer terminal, such as an ordinary PowerShell window. If that doesn't work, `docs/building.md` says so and describes the error to expect.
- **E3:** The source has a compile error. The build fails with a non-zero exit code and shows the file and line.
- **E4:** The project folder's path contains a space. The documented steps still work.
- **E5:** The program's file is in use when it is rebuilt, for example because it is paused in a debugger. If the file can't be replaced, the build reports a failure, not success.
- **E6:** The program is started from a different folder. It behaves the same as in S2 and S3.
- **E7:** The build output is deleted. Following the steps again rebuilds the program.
- **E8:** Removed. It covered stopping the program while it waits, and the program doesn't wait (Q6).
- **E9:** The program is started by double-clicking it. Its window may close too quickly to read. This is expected, and `docs/building.md` says to run it from a terminal.
- **E10:** The desktop turns out not to run 64-bit Windows 11. S14 can't be met there, so work on that part stops and the user is asked what to do.

Games exiting, access denied, failed Windows calls and missing sensors don't apply: this feature reads nothing from the system.

## Hardware

No criterion needs the AMD desktop GPU. S14 needs the desktop PC itself, and its desktop part is "not tested" until the user runs it there. A laptop result doesn't count for it.

## Out of scope

- Game list, game detection, CPU, RAM and GPU readings, saving and the summary. These are F2 to F10 in `docs/v1-plan.md`.
- FPS, temperature and a dashboard, which come after V1.
- Automated tests and a test framework (Q11).
- Windows 10, 32-bit Windows and Windows on Arm (Q7).
- Compilers other than MSVC (Q1).
- Copying the built program to a PC without developer tools. Each PC builds its own (Q10).
- Command-line options and settings.
- An installer, and automatic builds on GitHub. Neither has been asked for.
- Third-party libraries for the application. That is V-Q3 in the plan.

## Decisions

The user wrote their own answers to Q2 and Q10, and accepted the suggested answers to the rest, including Q14 and Q15.

- **Q1 Compiler:** MSVC, from Visual Studio 2022.
- **Q2 Build system:** CMake.
- **Q3 C++ standard:** C++20.
- **Q4 Location of the C++ code:** a new top-level `cpp/` folder. The Python code stays as it is.
- **Q5 Program name:** `game-performance-tracker.exe`.
- **Q6 What it does:** prints exactly `Game Performance Tracker` and closes.
- **Q7 Builds:** Debug and Release, for 64-bit Windows 11 only.
- **Q8 Location of the build steps:** `docs/building.md`, linked from `README.md`.
- **Q9 Where the steps start:** a PC with no developer tools.
- **Q10 Where it must work:** it must build on both the laptop and the desktop. The desktop is marked "not tested" until the user runs it there.
- **Q11 Automated tests:** none yet.
- **Q12 Warnings:** none allowed in the finished feature, at `/W4`. They are shown but don't fail the build.
- **Q13 Sending output to another folder:** yes, the steps explain it. The QA agent needs `tests/tmp/` (`.claude/agents/qa.md:42`).
- **Q14 Installing CMake:** only Visual Studio's component "C++ CMake tools for Windows". The user gave permission to install that component on the laptop, and nothing else.
- **Q15 What CMake uses to run the build:** MSBuild, through CMake's Visual Studio 2022 generator.

## Open questions

None. Q1 to Q15 are all answered above.
