# F5: CPU usage

**Status:** Approved by the user, 2026-12-24, including the details to check. S8, S10 and E4 were clarified after testing, with the user's approval, on the same day.

## Goal

While a game is tracked, the tracker reads the whole PC's CPU usage every second and shows it.

## Python reference

- Measures the share of time busy since the previous reading, even one from before the game; replaces 0% with its start-up reading (`src/gpl/metrics.py:4-9`).
- Pauses 1 second after each sample (`src/gpl/main.py:31`) and prints 8 lines (`src/gpl/metrics.py:56-64`).

## Acceptance criteria

- **S1:** Each sample prints one line, such as `21:15:03  CPU 23.4%`.
- **S2:** Sample N is due N seconds after `Game Detected: ` and its reading starts at most 0.5 seconds late. Delays don't add up.
- **S3:** A sample that would be later is skipped: no line, nothing kept, no catching up.
- **S4:** At most 6 of the 600 samples in a 10-minute session are skipped.
- **S5:** No reading covers time before its session's `Game Detected: `, including after a switch.
- **S6:** A 0% reading shows `CPU 0.0%`.
- **S7:** Over 30 seconds of steady load, the average is within 5 percentage points of Windows' `% Processor Time` counter.
- **S8:** Each session keeps every sample's time and CPU value (or "missing"), in at most 32 bytes: about 0.1 MB an hour. Memory reserved for later samples doesn't count towards the 32 bytes, but does count towards S11.
- **S9:** No CPU lines appear while waiting for a game.
- **S10:** Each game check starts 3 seconds after the last one ended, as today (a check that finds a game ends after the session's starting measurement), and F4's 4-second and 1-second (Ctrl+C) limits still hold.
- **S11:** The tracker uses at most 10 MB of private memory, including the samples of a 10-hour session. It uses at most 2% of one core, averaged over 10 minutes. Check this again when RAM (F6) and GPU (F7) readings are added.
- **S12:** Automated tests with simulated readings cover S1 to S3, S5, S6, S8, S9 and E1 to E5.
- **S13:** `docs/building.md` covers the CPU line, gaps, missing readings and Task Manager differences.
- **S14:** Earlier criteria still pass, with CPU lines now between F4's messages.

## Edge cases

- **E1:** A reading fails: the line shows `CPU not available`, the value is missing, and the session continues. Repeated failures show the same line each time.
- **E2:** After a failed or skipped reading, the next covers the time since the last good one.
- **E3:** The starting measurement fails: samples are missing until two measurements have worked.
- **E4:** The PC sleeps: the session continues if the game still runs. Measuring starts afresh on waking, so no reading covers the sleep (unlike E2). Samples keep their original schedule from S2. Sleeps shorter than 1 second may not be noticed, so a reading can cover one. If the PC falls asleep during a reading, the sample after it can be missing too.
- **E5:** Windows can't provide the running programs: CPU samples continue.

## Design

One loop, chosen by the user on 2026-12-24: `docs/designs/cpu-sampling.md`.

## Hardware

No criterion needs the AMD desktop GPU. The desktop, a real game and a real sleep are "not tested" until tried.

## Out of scope

- Disk space: not in version 1 (V-Q5).
- Saving (F8), the summary (F9) and a clean stop (F10).
- PCs with more than 64 logical processors: readings may be wrong.

## Details to check

- RAM and GPU will join the line: `21:15:03  CPU 23.4%  RAM 41.2%  GPU 97.0%`.
- The time is local and is when the sample was due, so a jump means a skip, a sleep or a clock change.
- The limits in S2 (0.5 seconds), S4 (6 skips) and S8 (32 bytes).
- Session length has no limit. Samples are discarded when the session ends, until F8.
- E2, E3, and restarting after sleep (E4). F10-Q5 may later change what sleep does to a session.

## Open questions

None. The sleep test showed that Windows' clocks reveal a sleep on this laptop, which E4 relies on (`docs/designs/cpu-sampling.md`).

The user's other answers are in `docs/v1-plan.md`.
