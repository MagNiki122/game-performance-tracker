# F3: Game detection

**Status:** Approved by the user, 2026-12-23, including the details to check.

## Goal

The program waits until a game on your list is running, then says which one.

## Python reference

- Prints `Waiting For Game...`, looks at once, then again after each 3-second pause (`src/gpl/detection.py:24-30`).
- Ignores case, and picks the first match in Windows' order, not the list's (`src/gpl/detection.py:15-22`).
- Prints `Game Detected: ` and the file name, then starts recording (`src/gpl/main.py:38-40`).
- A process with no readable name stops it with an error (`src/gpl/detection.py:19`).

## Acceptance criteria

- **S1:** After F2's output, the program prints `Waiting For Game...` and keeps running. This replaces closing at that point (F2 S5).
- **S2:** When it finds a listed game, it prints `Game Detected: ` and the file name, such as `marvel-Win64-Shipping.exe`, then closes with exit code 0.
- **S3:** A game that starts during the wait and keeps running is reported within 4 seconds of starting.
- **S4:** A game that was already running is reported within 4 seconds of the waiting line.
- **S5:** If several listed games were already running, the one highest in the list is reported.
- **S6:** The whole file name must match, ignoring upper and lower case as in F2 S8.
- **S7:** It works from an ordinary terminal, with no administrator prompt.
- **S8:** After F2 warnings, it still waits. After an F2 stop, it never prints the waiting line.
- **S9:** Ctrl+C during the wait ends the program within 1 second.
- **S10:** Automated tests cover S1 to S6 and S8, following F2 S17, with their own lists and harmless stand-in programs.
- **S11:** `docs/building.md` covers the new output, Ctrl+C, list order, closing the tracker before building, and the tests.
- **S12:** All other F2 criteria still pass.

## Edge cases

- **E1:** A listed launcher starts before the real game: the launcher may be reported, and the program closes without waiting for the real game.
- **E2:** Several copies of one game are running: it is reported once.
- **E3:** A game runs for less than 3 seconds: it may be missed. If so, the wait continues.
- **E4:** A process's name can't be read: it is skipped silently, even if it is the game.
- **E5:** Windows can't provide the running programs: the program shows one message on error output, once per run, and keeps trying every 3 seconds.

## Hardware

No criterion needs the AMD desktop GPU. Stand-ins count as simulated: detecting the real game is "not tested" until the user plays it. The desktop is "not tested" until the user runs it there.

## Out of scope

- Noticing that the game closed (F4), and recording.
- A full clean stop (F10).

## Details to check

- The two new lines use Python's exact wording.
- The program closes after reporting a game, until F4 changes that.
- The 4-second limit is your 3 seconds plus 1 second of margin.
- The name is shown with the upper and lower case Windows reports, not the list's.
- Only the name is checked, so any program with a listed name counts as the game.
- Ctrl+C shows no closing message, and its exit code isn't fixed.
- After Ctrl+C, the terminal may keep the tracker's UTF-8 text setting until it is closed.

## Open questions

None. Answered by the user (F3-Q1 to F3-Q8 in `docs/v1-plan.md`):

- **Q1 Comparing names:** ignore upper and lower case.
- **Q2 Several games running:** the one highest in the list.
- **Q3 Already running:** track it.
- **Q4 How often to look:** every 3 seconds.
- **Q5 Unreadable names:** skip silently.
- **Q6 Name shown:** the program's file name.
- **Q7 How games are detected:** design A in `docs/designs/game-detection.md`: the tracker checks the list of running programs itself. It never opens a handle to the game (`CLAUDE.md`).
- **Q8 Windows can't provide the running programs:** show the message once and keep trying.
