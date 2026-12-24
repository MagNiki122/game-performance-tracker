# F6: RAM usage

**Status:** Approved by the user, 2026-12-24, including the 48 bytes in S6 and with a tighter S5.

## Goal

While a game is tracked, each CPU line also shows how much of the whole PC's RAM is in use.

## Python reference

- Shows the percentage in use, to 1 decimal. Its GB figure is the total, not the amount in use (`src/gpl/metrics.py:20-26`).
- Reads RAM right after CPU (`src/gpl/main.py:18-19`) and prints them on separate lines (`src/gpl/metrics.py:58-60`).
- In the installed `psutil`, "in use" is the total minus what is available.

## Acceptance criteria

- **S1:** Each sample prints one line, such as `21:15:03  CPU 23.4%  RAM 41.2% (13.1 GB)`.
- **S2:** In use is the RAM Windows can use minus the RAM it reports as available. The percentage is in use divided by usable RAM. GB is in use divided by 1024³. Both have 1 decimal.
- **S3:** The percentage and GB come from the same reading. For example, 16 GB usable with 10 GB available shows `RAM 37.5% (6.0 GB)`.
- **S4:** RAM is read once per sample, right after CPU. A skipped sample has no RAM reading, and there are none while waiting for a game.
- **S5:** Over 30 seconds of steady use, the average percentage is within 1 percentage point of Windows' own figure, and the average GB is within 1% of usable RAM. This is tighter than F5's limit because RAM is a steady level. Compare with usable RAM (`TotalVisibleMemorySize` in `Win32_OperatingSystem`) minus the `\Memory\Available Bytes` counter.
- **S6:** Each session keeps every sample's time, CPU, RAM percentage and RAM GB (or "missing"), in at most 48 bytes: about 0.17 MB an hour. This replaces the 32 bytes in F5's S8, which covered only time and CPU.
- **S7:** F5's S4 (skipped samples) and S11 (10 MB, 2% of one core) still hold with RAM readings added.
- **S8:** Automated tests with simulated readings cover S1 to S4, S6 and E1 to E5.
- **S9:** `docs/building.md` shows the new line and explains the GB figure, `RAM not available` and Task Manager differences.
- **S10:** Earlier criteria still pass, with the RAM part added to each CPU line. Existing tests that check the exact line are updated to expect it.

## Edge cases

- **E1:** Only RAM fails: `CPU 23.4%  RAM not available`. Both RAM values are missing, never 0, and the session continues. The next sample tries again.
- **E2:** Only CPU fails: `CPU not available  RAM 41.2% (13.1 GB)`.
- **E3:** Both fail: `CPU not available  RAM not available`.
- **E4:** CPU is missing after a failed starting measurement or a sleep (F5's E3 and E4): RAM is still shown, because it doesn't need an earlier reading.
- **E5:** Windows reports no usable RAM, or more available than usable: this counts as a failed reading.

## Hardware

No criterion needs the AMD desktop GPU. The desktop, a real game and a real sleep are "not tested" until tried.

## Out of scope

- The game's own RAM usage, the total installed, and the page file.
- GPU (F7), saving (F8) and the summary (F9).

## Details to check

- The GB accuracy in S5: 1% of usable RAM is about 0.16 GB on a 16 GB PC.
- The 48 bytes in S6. A 10-hour session's samples take about 1.7 MB, up from at most 1.2 MB.
- RAM that Windows uses to cache files counts as available, as in Python.
- Usable RAM can be slightly less than installed, because hardware can reserve some.
- Task Manager may differ slightly, because it updates at different moments. How it counts "In use" hasn't been checked.

## Open questions

None. The user's answers are in `docs/v1-plan.md`.
