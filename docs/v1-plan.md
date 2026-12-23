# Version 1 plan

**Status:** Draft, waiting for the user's review. F1 is finished on the laptop (commit `27a094f`) and "not tested" on the desktop. The user approved the F2 spec on 2026-12-23.

## Goal

In the user's words: "V1 is done when I can start a game, have the tracker detect it, record CPU, RAM and GPU usage while I play, and see a summary after I close it. FPS, temperature and a dashboard come later."

## Features in build order

| ID | Feature | What it delivers | Depends on |
|---|---|---|---|
| F1 | C++ project skeleton | A minimal program that builds and runs from documented steps | None |
| F2 | Game list | The program loads the names of the games to look for | F1 |
| F3 | Game detection | The program waits until a listed game is running, then says which one | F2 |
| F4 | Game close detection | The program notices when the game has closed | F3 |
| F5 | CPU usage | CPU usage is sampled repeatedly while the game runs | F4 |
| F6 | RAM usage | Each sample also has RAM usage | F5 |
| F7 | GPU usage | Each sample also has GPU usage | F5 |
| F8 | Saved sessions | Samples are still there after the program closes. Depends on V-Q1 | F5, F6, F7 |
| F9 | Session summary | A summary appears after the game closes | F4 to F7, and F8 if it is included |
| F10 | Clean stop | Stopping the tracker early ends it in a predictable way. Depends on V-Q2 | F4, F8, F9 |

F6 and F7 don't depend on each other, so they can be swapped.

The F1 spec is `docs/specs/cpp-project-skeleton.md` and the F2 spec is `docs/specs/game-list.md`. Each later feature gets its own spec when its turn comes.

**AMD desktop GPU:** F7 needs it, and so do the GPU parts of F8 and F9. On the laptop these must be marked "not tested". Simulated data or the laptop's own GPU doesn't count.

## What the Python version does today

These come from reading the code, not running it. Statements about how `psutil` behaves come from general knowledge of the library. The related question is in brackets.

1. **GPU usage is never recorded.** `src/gpl/main.py:21` always stores "not available" with no value. The only GPU code is an experiment, `src/gpl/test_gpu.py`, which the main program doesn't use. [F7-Q1]
2. **There is no summary.** When the game closes, it prints "Application Closed" (`src/gpl/main.py:15`) and waits for the next game. [F9-Q1]
3. **Sessions can't be told apart.** Each row has a time such as `21:15:03`, with no date, game name or session (`src/gpl/main.py:17`, `src/gpl/database.py:14-24`). [F8-Q4]
4. **A session can start or continue without a game.** The list includes `notepad.exe` and `spotify.exe` (`src/gpl/games.json:1`), and a session continues while *any* listed program runs (`src/gpl/main.py:14`). With Spotify open, closing the game doesn't end the session. [F2-Q2, F4-Q1]
5. **VS Code isn't detected.** The list has `vscode.exe` (`src/gpl/games.json:1`), but VS Code's program is normally `Code.exe`. [F2-Q2]
6. **One game's process ID can't be found.** `src/gpl/detection.py:35-37` compares a lowercase process name with the list as written, so `marvel-Win64-Shipping.exe` never matches. Detection itself lowercases both (`src/gpl/detection.py:16-20`). [F3-Q1]
7. **The RAM figure in GB is the total installed, not the amount used** (`src/gpl/metrics.py:24`), so it is the same in every row. Disk GB is also the total (`src/gpl/metrics.py:16`). [F6-Q1, V-Q5]
8. **A true CPU reading of 0% is replaced** with a reading taken when the program started (`src/gpl/metrics.py:4-8`). [F5-Q3]
9. **The first CPU reading of a session covers the time before it.** It averages everything since the previous reading, including the wait for the game (`src/gpl/metrics.py:4-6`). [F5-Q4]
10. **Samples are slightly more than 1 second apart,** because it sleeps for 1 second after doing the work (`src/gpl/main.py:31`). [F5-Q5]
11. **Most errors end the program.** Only Ctrl+C is handled (`src/gpl/main.py:42`). A missing or invalid `games.json` (`src/gpl/detection.py:10-13`), a locked database (`src/gpl/database.py:36`) or a process with no readable name (`src/gpl/detection.py:19`) stops it with an error trace. [F2-Q3, F3-Q5, F8-Q6]
12. **Ctrl+C just before the first database connection opens causes a second error,** because `src/gpl/main.py:43` closes a connection that doesn't exist yet. Between sessions the old connection is replaced without being closed (`src/gpl/main.py:35`). Neither is a behavior to choose; the C++ version needs its own handling. [F10-Q1]

## Open questions

V-Q3 and all the F1 and F2 questions have been answered. Each of the others needs an answer before the feature named in its ID is specified, or at the point stated for the V questions.

### Whole version

- **V-Q1 (before F5): Does "record" mean saved to disk?**
  - Saved: you can look at sessions later, and F8 is needed.
  - Kept in memory until the summary: F8 is dropped from V1, and the data is lost when the program closes.
- **V-Q2 (before F8): Is a clean stop (F10) part of V1?** Your goal doesn't mention it; Python handles Ctrl+C (`src/gpl/main.py:42-44`).
  - Yes: stopping early is defined and tested.
  - No: V1 is smaller; what happens to a session in progress is not guaranteed.
- **V-Q3 (before F2): Can the program use third-party libraries?** Answered by the user: only when the user approves each one. None is approved for F2.
- **V-Q4 (before F3): How does the tracker run?**
  - You start it in a terminal, as with Python: simple; you have to remember to start it, and a window stays open.
  - In the background, started by you: no window in the way; it needs another way to show the summary and be stopped.
  - In the background, started with Windows: nothing to remember; also needs setup and a way to turn it off.
- **V-Q5 (before F5): Does V1 include disk space?** Python records how full `C:` is (`src/gpl/main.py:20`); your goal lists only CPU, RAM and GPU.
  - Yes: matches Python; needs one more small feature.
  - No: V1 is smaller, and that data is no longer recorded.
- **V-Q6 (before F3): May the tracker require administrator rights?**
  - No: starts without a prompt; some information may be unavailable.
  - Yes: more information is available; Windows asks for permission at each start.
- **V-Q7 (before F5): Is there a limit on how much the tracker may slow the PC while you play?**
  - A limit, such as a maximum CPU percentage and memory use: it can be tested; you need to choose the numbers.
  - No limit: nothing to measure; a slowdown wouldn't fail any test.

### F1: C++ project skeleton

The user approved the spec, `docs/specs/cpp-project-skeleton.md`, on 2026-12-23. No questions are open. The user's answers:

- **Q1 Compiler:** MSVC, from Visual Studio 2022.
- **Q2 Build system:** CMake.
- **Q3 C++ standard:** C++20.
- **Q4 Location of the C++ code:** a new top-level `cpp/` folder. The Python code stays as it is.
- **Q5 Program name:** `game-performance-tracker.exe`.
- **Q6 What it does:** prints exactly `Game Performance Tracker` and closes.
- **Q7 Builds:** Debug and Release, for 64-bit Windows 11 only.
- **Q8 Location of the build steps:** `docs/building.md`, linked from `README.md`.
- **Q9 Where the steps start:** a PC with no developer tools.
- **Q10 Where it must work:** it must build on both the laptop and the desktop. The desktop is "not tested" until the user runs it there.
- **Q11 Automated tests:** none yet.
- **Q12 Warnings:** none allowed in the finished feature, at `/W4`. They are shown but don't fail the build.
- **Q13 Sending output to another folder:** yes, the steps explain it.
- **Q14 Installing CMake:** only Visual Studio's component "C++ CMake tools for Windows". Permission covers that component on the laptop, and nothing else.
- **Q15 What CMake uses to run the build:** MSBuild, through CMake's Visual Studio 2022 generator.

### F2: Game list

The user approved the spec, `docs/specs/game-list.md`, on 2026-12-23. No questions are open. The spec calls these Q1 to Q14. The user's answers:

- **F2-Q1 Format and place:** plain text, one name per line, next to the program. The user added that the real file is `games.txt` in `cpp/`, tracked in Git; the build copies it next to the `.exe`; and the program finds it using the `.exe`'s own folder, never the folder it was started from.
- **F2-Q2 Entries:** games only: `marvelrivals.exe`, `marvel-Win64-Shipping.exe` and `marvel.exe`, without Notepad, VS Code and Spotify.
- **F2-Q3 Missing or invalid file:** stop with a clear message.
- **F2-Q4 Empty list or bad entries:** stop with a message if the list is empty; warn about bad entries and skip them.
- **F2-Q5 Changes while the tracker runs:** they don't apply until a restart.
- **F2-Q6 Other games:** none for now.
- **F2-Q7 Output after loading:** the number of games, then each name on its own line in file order.
- **F2-Q8 Reporting problems:** exit code 1 for every stop. Warnings and stop messages go to error output.
- **F2-Q9 Names that don't end in `.exe`:** bad entries, so warn and skip.
- **F2-Q10 Blank lines, spaces and duplicates:** tidied up silently. The first of any duplicates is kept.
- **F2-Q11 Comments:** yes, lines that start with `#`.
- **F2-Q12 File that isn't UTF-8:** the whole file is invalid, so stop with a clear message.
- **F2-Q13 Automated tests:** a small set that stays in the project, without a framework, run with one command.
- **F2-Q14 Paths longer than 260 characters:** out of scope.

### F3: Game detection

- **F3-Q1: How should names be compared?** See finding 6.
  - Ignore upper and lower case everywhere: every entry can match.
  - Keep both Python behaviors: `marvel-Win64-Shipping.exe` is detected, but its process ID isn't found, so GPU use for that game alone wouldn't work.
- **F3-Q2: Which game is tracked if several listed programs are running?** Python takes the first one Windows lists, which you can't control (`src/gpl/detection.py:18-21`).
  - The first one found: matches Python.
  - The one highest in your list: you control it through the order.
  - The one in the foreground: follows what you're using; may change as you switch windows.
  - All of them, as separate sessions: nothing is missed; more complex.
- **F3-Q3: Should a game that was already running when the tracker starts be tracked?** Python does.
  - Yes: you can start the tracker late; the session misses the beginning.
  - No: every session is complete; a game already running is ignored.
- **F3-Q4: How often should it look for a game?** Python looks every 3 seconds (`src/gpl/detection.py:28`).
  - Every 3 seconds: matches Python.
  - Another interval: shorter detects sooner and does more work; longer is the reverse.
- **F3-Q5: What if a process's name can't be read?** Python would stop with an error.
  - Skip it: tracking continues; if it was the game, you wouldn't know why it wasn't detected.
  - Skip it and show a message: you can see the cause; there may be many messages.
- **F3-Q6: What name should be shown?**
  - The program's file name, such as `marvel-Win64-Shipping.exe`: matches Python; nothing to set up.
  - A friendly name, such as "Marvel Rivals": easier to read; you add it to the list for each game.
- **F3-Q7: How should running programs be found?**
  - Take a list of running processes at each check: works like Python; very short runs can be missed.
  - Have Windows notify the tracker when a process starts: faster; more complex, and some methods need administrator rights (V-Q6).

### F4: Game close detection

- **F4-Q1: When does a session end?** See finding 4.
  - When the detected process ends: exact; a launcher that starts the real game and closes would end the session.
  - When no process with that name is left: handles several copies; has the same launcher problem if the names differ.
  - When no listed program is running: matches Python; another listed app keeps the session open.
- **F4-Q2: What happens after a session?**
  - Wait for the next game: matches Python; one start covers many sessions.
  - Close the tracker: you start it again for each game.
- **F4-Q3: If the game restarts soon after closing, is that a new session?**
  - Always new: matches Python if a check happens while it is closed; a crash or launcher splits one play session in two.
  - Same session within a set time: keeps it together; the summary is delayed by that time, which you choose.
- **F4-Q4: How quickly must closing be noticed?**
  - Within about 1 second: matches Python, which checks before each sample (`src/gpl/main.py:14`).
  - Another limit that you choose.

### F5: CPU usage

- **F5-Q1: Whose CPU usage?**
  - The whole PC: matches Python (`src/gpl/metrics.py:6`); includes other programs.
  - The game only: shows the game's share; may be unavailable for some protected games.
  - Both: the most information; more to record and show.
- **F5-Q2: Which measure of CPU usage?**
  - Share of time the CPU was busy: matches Python; can differ from Task Manager.
  - The measure Task Manager uses, which also accounts for clock speed: easier to compare by eye; differs from Python and can go above 100% before it is capped.
- **F5-Q3: What should a 0% reading become?** See finding 8.
  - Stay 0%: records what was measured.
  - Be replaced with the start-up reading: matches Python; can show a value from much earlier.
- **F5-Q4: What should the first reading cover?** See finding 9.
  - Everything since the previous reading: matches Python; includes time before the game.
  - Only time since the game was detected: the first value arrives one interval later.
- **F5-Q5: How often should it sample?** See finding 10.
  - A 1-second pause after each sample: matches Python; the gap grows with the work done.
  - Every 1 second by the clock: even spacing; needs a rule for late samples.
  - Another interval: shorter gives more detail, more data and more work.
- **F5-Q6: Should readings be shown live?** Python prints 8 lines per sample (`src/gpl/metrics.py:56-64`).
  - Yes, like Python; or yes, in a shorter form: you can see it working.
  - No: only the summary is shown; harder to tell that it is recording.
- **F5-Q7: What happens if a reading fails?** This also applies to F6. Python would stop.
  - Record that value as missing and carry on: the session continues with a gap.
  - End the session with an error: no gaps; the rest is lost.
- **F5-Q8: How close must readings be to an independent tool to pass?** This also applies to F6 and F7. QA needs a tolerance.
  - A tight tolerance, such as 2 percentage points: catches small errors; normal timing differences may fail it.
  - A loose tolerance, such as 10 percentage points: rarely fails by chance; can miss real errors.
  - Another number.

### F6: RAM usage

- **F6-Q1: What should the GB figure be?** See finding 7.
  - Total installed: matches Python; never changes.
  - Amount in use: changes as you play; differs from Python.
  - Both.
- **F6-Q2: Whose RAM usage?** The whole PC (matches Python), the game only, or both? The effects are the same as in F5-Q1.
- **F6-Q3: Which unit?** Python divides by 1024³, rounds to 1 decimal and labels it "gb" (`src/gpl/metrics.py:24`, `src/gpl/metrics.py:60`).
  - The same, labeled GB: matches Python and Windows.
  - The same number, labeled GiB: technically exact; less familiar.

### F7: GPU usage

- **F7-Q1: Whose GPU usage?** The Python experiment has both, and the main program has neither (finding 1).
  - The whole GPU: like `src/gpl/test_gpu.py:16-22`; includes other programs.
  - The game only: like `src/gpl/test_gpu.py:43-69`; needs the game's process ID.
  - Both.
- **F7-Q2: Which GPU work counts?** Windows reports each GPU engine (such as 3D or video) separately for each process. The experiment takes the single highest 3D value (`src/gpl/test_gpu.py:21-22`, `src/gpl/test_gpu.py:59-69`).
  - The highest 3D value: matches the experiment; for the whole GPU it can be too low when several programs share it.
  - The 3D values added together: counts all 3D work; needs a rule for totals above 100%.
  - The busiest engine of any type: also counts video and compute work; may not reflect the game.
- **F7-Q3: Which GPUs must V1 support?**
  - Only the AMD desktop GPU: smallest scope; the laptop shows "not available".
  - Any GPU that Windows reports: the laptop shows values too, but they still don't count as testing the AMD GPU.
- **F7-Q4: If a PC has more than one GPU, which is measured?**
  - The one the game is using: most relevant; has to be worked out and may change.
  - One you choose in a setting: predictable; you have to set it.
  - All, separately: complete; more to record and show.
- **F7-Q5: What happens when there is no GPU reading?** Python stores an empty value and prints "None%" (`src/gpl/metrics.py:63`).
  - Carry on and show "not available": CPU and RAM are still recorded.
  - Tell you at the start and don't record: you never get a session without GPU data, but lose CPU and RAM too.
- **F7-Q6: Where should the GPU reading come from?**
  - Windows performance counters: used by the experiment; not tied to one GPU maker.
  - AMD's own library: made for AMD GPUs and can also give temperature later; doesn't cover other makers, and adds a dependency (V-Q3).
- **F7-Q7: When is F7 finished?**
  - After it passes on the AMD desktop: nothing untested is committed; work waits until you can use that PC.
  - After the laptop checks, with GPU marked "not tested": later features can start; problems may surface late.
- **F7-Q8: Do you want a throwaway GPU test in `experiments/` on the desktop before the F7 spec?**
  - Yes: the spec can use what it shows; an extra step.
  - No: quicker to start; surprises would show up during the feature.

### F8: Saved sessions

Needed only if V-Q1 is "saved".

- **F8-Q1: How should data be stored?**
  - A SQLite database: matches Python; can be searched; needs the SQLite library (V-Q3).
  - CSV files: open in Excel, no library; harder to search. An earlier Python version used CSV and removed it (commit `dd30b20`).
- **F8-Q2: Where should it be stored?**
  - Next to the program: matches Python (`src/gpl/main.py:9-10`); may be read-only in some folders.
  - In your Windows user data folder: always writable; harder to find.
  - In a folder you choose in a setting.
- **F8-Q3: What happens to data in an existing Python `session.db`?**
  - Leave it and start a new file: nothing is at risk; old data stays separate.
  - Copy it into the new storage: everything in one place; old rows have no date or game name.
  - Keep adding to the same file: limits changes to how data is stored.
- **F8-Q4: What should be saved to identify a session?** See finding 3.
  - The same as Python: sessions still can't be told apart.
  - Game name, session number, and full date and time: sessions can be listed and compared. Local time is easy to read but jumps when the clocks change; UTC doesn't jump but must be converted for display.
- **F8-Q5: How often should data be written?**
  - After every sample: matches Python (`src/gpl/database.py:36`); a crash loses at most the current sample; writes to disk constantly.
  - In groups: fewer writes; a crash loses the latest group.
  - When the game closes: no writes during play; a crash loses the session.
- **F8-Q6: What happens if saving fails, for example because the file is locked or the disk is full?** Python stops.
  - Stop with a message: you know at once; the rest of the session is lost.
  - Keep recording in memory and retry: may save everything; you need to be told if it never works.
  - Warn and carry on without saving: you still get a summary; that data isn't kept.
- **F8-Q7: How long is data kept?**
  - Forever: matches Python; the file keeps growing.
  - For a set time or number of sessions: limits the size; older sessions are deleted.
- **F8-Q8: Should there be an empty place for temperature now?** Python has one (`src/gpl/database.py:23`).
  - Yes: no storage change for it later; unused in V1.
  - No: only V1 data; storage has to change when temperature is added.

### F9: Session summary

Python has no summary, so there is nothing to match.

- **F9-Q1: What should it show?** Pick any: game name, start and end time, length, number of samples, and the average, highest and lowest for CPU, RAM and GPU. More gives a fuller picture; less is quicker to read.
- **F9-Q2: Where should it appear?**
  - In the terminal: simple; gone when the window closes, and needs a terminal (V-Q4).
  - In a text file: can be read later; you have to open it.
  - In a window or notification: noticeable without a terminal; more to build.
- **F9-Q3: What happens after a very short session with no samples, or just one?**
  - Show a summary that says there isn't enough data: you know it was noticed.
  - Show nothing: less clutter; you can't tell whether it was detected.
- **F9-Q4: How should missing readings be handled?**
  - Use the readings there are and show how many were missing: you still get a figure and can judge it.
  - Show "not available" if any are missing: no partial figures; one gap hides the result.
- **F9-Q5: Can you view summaries of earlier sessions in V1?**
  - No, only the one that just ended: smaller V1.
  - Yes: needs saved data (V-Q1), a way to choose a session, and a separate feature.

### F10: Clean stop

Needed only if V-Q2 is "yes".

- **F10-Q1: What happens if you stop the tracker while a game is running?** Python prints "Ending Program" with no summary (`src/gpl/main.py:42-44`).
  - The same as Python: stops at once; no summary.
  - End the session and show the summary: you get a result for the time recorded.
- **F10-Q2: Which ways of stopping must be handled?**
  - Ctrl+C only: matches Python.
  - Also closing the window, signing out and shutting down: covers more; Windows allows only a short time to finish.
- **F10-Q3: What happens to a session cut off by a crash or power loss?**
  - Leave it as it is: simple; it may look like a normal, shorter session.
  - Mark it as incomplete at the next start: you can tell; one more check at start-up.
- **F10-Q4: What happens if a second copy of the tracker is started?**
  - Both run: matches Python; the same game is recorded twice.
  - The second one says so and closes: no duplicates.
- **F10-Q5: What happens if the PC sleeps during a session?**
  - Continue the session with a gap: matches Python if the game is still running; the length includes the sleep unless it is removed.
  - End the session and start a new one: no gap; one play session becomes two.
