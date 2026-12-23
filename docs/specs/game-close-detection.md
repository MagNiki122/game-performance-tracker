# F4: Game close detection

**Status:** Approved by the user, 2026-12-23, including the details to check.

## Goal

The tracker notices when the game it found has closed, then waits for the next one.

## Python reference

- Looks about every second; when no listed program is running, prints `Application Closed` and waits again (`src/gpl/main.py:14-16`, `src/gpl/main.py:34-37`).
- Any listed program keeps the session open, and it never switches (`src/gpl/main.py:14`).

## Acceptance criteria

- **S1:** After `Game Detected: ` and the name, the program keeps running and checks every 3 seconds.
- **S2:** Within 4 seconds of the tracked game closing, it prints `Application Closed`, then `Waiting For Game...`.
- **S3:** It then finds the next game as in F3, for any number of sessions.
- **S4:** If a check sees the game closed and it then restarts, that is a new session: S2's lines, then `Game Detected: ` again.
- **S5:** If a game higher in the list starts, it prints only `Game Detected: ` and the new name within 4 seconds, and tracks that game.
- **S6:** If a game lower in the list starts, nothing is printed and the tracked game stays the same.
- **S7:** Ctrl+C while a game is tracked ends the program within 1 second.
- **S8:** The program never opens a handle to a game's process (checked by code review).
- **S9:** Automated tests cover S1 to S6 and E1 to E5, using stand-ins or simulated lists.
- **S10:** `docs/building.md` covers the new output, switching, launchers and stopping.
- **S11:** Earlier criteria still pass, except those replaced below.

**Replaced:** closing after detection, with exit code 0 (F3 S2, F3 E1, F2 E10). Now only Ctrl+C or an F2 stop ends the program.

## Edge cases

- **E1:** Several copies are running: the game has closed only when the last one closes.
- **E2:** The tracked game closes while a lower one is running: S2's lines, then `Game Detected: ` and the lower name. A launcher left open is therefore tracked after the game.
- **E3:** One check finds the tracked game gone and a higher one running: this is a close, then a new session, not a switch.
- **E4:** The game closes and restarts between two checks: this can't be seen, because only names are compared. The session continues.
- **E5:** Windows can't provide the list: this never counts as closing. F3 E5's message still appears only once per run.

## Hardware

No criterion needs the AMD desktop GPU. Stand-ins count as simulated. Detecting and closing a real game are "not tested" until the user has checked Marvel Rivals' rules and tried it.

## Out of scope

Recording (F5 on), the summary (F9), and a full clean stop (F10).

## Details to check

- The closing line uses Python's wording, without the game's name.
- A switch has no message of its own, and has the same 4-second limit as closing.
- E2 and E3 follow from Q1, Q2 and F3-Q3.

## Open questions

None. Answered by the user:

- **Q1 Closed means:** no program with that name is running.
- **Q2 Afterwards:** wait for the next game.
- **Q3 Restart soon after:** a new session.
- **Q4 Speed:** within 4 seconds, using F3's 3-second check.
- **Q5 A higher game starts:** switch to it.
- **Q6 A switch (S5):** a new session. F4 looks the same either way; it matters once recording starts.
