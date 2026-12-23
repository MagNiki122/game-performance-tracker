# F2: Game list

**Status:** Approved by the user, 2026-12-23

The user answered Q6 to Q14 and approved this spec on the condition that no questions were left open. None are. Any later change to the requirements sets the status back to Draft until the user approves it again.

## Goal

When the program starts, it loads the names of the games to look for from a text file you can edit. If the file has a problem, the program tells you what it is.

## Python reference

- It reads `games.json` from the code's own folder, not the folder it was started from (`src/gpl/detection.py:7-11`).
- It reads the file once, when the program starts (`src/gpl/detection.py:10-13`).
- The list has six entries, three of which aren't games: `notepad.exe`, `vscode.exe` and `spotify.exe` (`src/gpl/games.json:1`).
- A missing file, broken JSON or a missing `applications` entry stops it with an error trace (`src/gpl/detection.py:10-13`).
- An empty list makes it wait forever (`src/gpl/detection.py:24-30`).
- An entry that isn't text stops it with an error trace when it first looks for a game (`src/gpl/detection.py:16`).
- It doesn't check or tidy the names. An entry with an extra space, or without `.exe`, never matches a game and gives no warning. Duplicates have no effect (`src/gpl/detection.py:16-21`).
- It prints nothing about the list.

F2 deliberately differs in the file format, the entries, and what happens when something is wrong. See Decisions.

## Terms

- **Real list:** `cpp/games.txt`, tracked in Git.
- **Copied list:** the `games.txt` that the build puts next to `game-performance-tracker.exe`. This is the one the program reads.
- **Bad entry:** a line that can't be used as a game name (S7).
- **Usable name:** a name left after blank lines, comments, duplicates and bad entries are removed.
- **Stop:** the program shows a message and closes without waiting for input.

## Acceptance criteria

### The list and the build

- **S1:** `cpp/games.txt` is tracked in Git, is plain text with one name per line, and lists exactly three games: `marvelrivals.exe`, `marvel-Win64-Shipping.exe` and `marvel.exe`. It may also have comments.
- **S2:** After a successful Debug or Release build, the folder with that build's `.exe` has a `games.txt` identical, byte for byte, to `cpp/games.txt`.
- **S3:** If only `cpp/games.txt` has changed, running the documented build command again updates the copied list. If only the copied list has changed, the same command replaces it with the real one. Neither needs a code change or the prepare step.

### Loading

- **S4:** The program reads the `games.txt` in its own `.exe`'s folder. It gives the same result whichever folder it is started from, even if that folder has a different `games.txt`.
- **S5:** The first line printed is always `Game Performance Tracker`, as in F1. With at least one usable name, the program then prints `Games in list: ` and the number of usable names, then each name on its own line. Names are in file order, with upper and lower case as written in the file. Nothing else goes to normal output, and the program closes with exit code 0. For three names in the order given in S1, normal output is exactly:

  ```
  Game Performance Tracker
  Games in list: 3
  marvelrivals.exe
  marvel-Win64-Shipping.exe
  marvel.exe
  ```
- **S6:** The list is read once, at start. After the copied list is edited, the next start uses the new contents.
- **S7:** Each bad entry is skipped with one warning that gives its line number, its text and the reason. Line numbers start at 1 and count every line, including blank lines and comments. The other names still load. After S8 and S9 are applied, these are bad entries:
  - A line containing any of `\ / : * ? " < > |` or a control character. Windows file names can't contain them, so this also covers paths.
  - A name that doesn't end in `.exe`. Any mix of upper and lower case counts, so `Game.EXE` is accepted.
- **S8:** These are tidied up with no warning:
  - Spaces and tabs before and after a name are removed.
  - Blank lines, including lines with only spaces or tabs, are ignored.
  - If usable names are the same or differ only in upper and lower case, the first is kept and the rest are dropped.
- **S9:** A line whose first character is `#`, after leading spaces and tabs are removed, is a comment. It is ignored with no warning, whatever else it contains. A `#` later in a line doesn't start a comment, so `marvel.exe # main game` is a bad entry because it doesn't end in `.exe`.
- **S10:** UTF-8 text loads with or without a byte order mark, and with Windows (CRLF) or Unix (LF) line endings. The mark and line endings are never treated as part of a name. Text that isn't valid UTF-8 is covered by S12.

### Stopping

- **S11:** If the copied list is missing, the program stops with a message that says so and gives the full path where it looked.
- **S12:** If the copied list exists but is invalid, the program stops with a message that gives its full path and the reason. A file is invalid if it can't be opened or read, or if any part of it, even a comment, isn't valid UTF-8. No names from an invalid file are used. Files that Notepad saves as UTF-16 are invalid, and so are ANSI files with characters such as `é`.
- **S13:** If there are no usable names, the program stops with a message that says so and gives the file's full path. This covers an empty file, one with only blank lines or comments, and one where every entry is bad. If there are bad entries, their warnings from S7 come before the stop message.
- **S14:** Every stop has exit code 1. Warnings and stop messages go to error output, never normal output. On a stop, normal output has only the first line, `Game Performance Tracker`. The order is guaranteed only within each output, not between the two.

### Project

- **S15:** `docs/building.md` says:
  - to edit `cpp/games.txt`, then build again and restart the program;
  - that each build updates only its own copy, so a Debug build doesn't change the Release one;
  - that a build overwrites changes made to the copied list;
  - the rules for lines in the file (S7 to S10);
  - what the program now prints, and what to do about each stop message;
  - that the `.exe` needs `games.txt` beside it if it is moved;
  - the command that runs the automated tests (S17).
- **S16:** No third-party library is added.
- **S17:** A small set of automated tests stays in the project and is tracked in Git, without a test framework. After a build, one command documented in `docs/building.md` runs them all. It shows which tests passed and failed, and its exit code is 0 only if all passed. The tests cover the line rules (S7 to S9), encodings and line endings (S10), and the three kinds of stop (S11 to S13). They don't read or change the real `cpp/games.txt`.
- **S18:** The F1 criteria listed as still applying below pass with F2 in place.

## F1 criteria

F1's spec stays as approved. For the program with F2 in place:

- **Still apply:** S1, S4 to S12, S14 and S15, and E1 to E5, E7, E9 and E10. That includes Debug and Release, `/W4` with no warnings, C++20, building to another folder, and project paths with spaces. When output goes to another folder, the copied list goes there too.
- **Replaced:**
  - F1 S2 (prints only one line) by S5, S7 and S11 to S13.
  - F1 S3 (exit code 0) by S5 and S14.
  - F1 S13 (no automated tests) by S17.
  - F1 E6 (started from a different folder) by S4.

Where F1 S14 refers to F1 S2 and S3, use the F2 replacements.

## Edge cases

- **E1:** `cpp/games.txt` is missing at build time. The build fails with a non-zero exit code and an error naming the file. It doesn't report success with an old copy.
- **E2:** The copied list can't be replaced during a build, for example because another program has locked it. The build fails with a non-zero exit code.
- **E3:** The copied list is missing, but the folder the program is started from has a `games.txt`. The program stops as in S11.
- **E4:** `games.txt` is a folder, access to it is denied, or another program has locked it against reading. The program stops as in S12.
- **E5:** The file is 0 bytes, or has only a byte order mark, blank lines or comments. The program stops as in S13.
- **E6:** The last line has no line ending. Its name still loads.
- **E7:** The path of the `.exe`'s folder contains spaces or non-English characters, such as `é` or `日本`. The list loads, and the path is readable in any message shown in the documented terminal.
- **E8:** The full path of the copied list is longer than 260 characters. This is out of scope (Q14), so there is no expected result and nothing to test.
- **E9:** A name contains non-English characters or spaces inside it, such as `Pokémon Game.exe`. It is a usable name.
- **E10:** One line is bad and the rest are good. There is one warning, the rest load, and the exit code is 0.
- **E11:** The file is UTF-16 without a byte order mark. It can pass as valid UTF-8 with control characters in every line. The program still stops with exit code 1, either as in S12 or with warnings as in S13.
- **E12:** Known, accepted case: if a folder named `games.txt` is next to the `.exe`, the build puts the list inside it and still succeeds.
- **E13:** Known, accepted case: warnings show control characters as codes, such as `\x1B`, not as the raw characters.
- **E14:** Known, accepted case: if the file starts with two byte order marks, only the first is removed, so the second stays as an invisible part of the first name.

Games exiting, missing sensors and shutdown partway through don't apply: the program reads one file and closes.

## Testing

- Tests never edit the real `cpp/games.txt`. Program tests change the copied list in a build under `tests/tmp/`. Build tests (S3, E1, E2) use a copy of `cpp/` under `tests/tmp/`.
- After testing, `git status --short` shows no change to `cpp/games.txt`.

## Hardware

No criterion needs the AMD desktop GPU. Results on the desktop PC are "not tested" until the user runs it there, as in F1 S14.

## Out of scope

- Looking for running games, including how names are compared with running programs. That is F3.
- Friendly game names (F3-Q6).
- Picking up changes while the program is running (Q5).
- Editing the list from inside the program, or choosing another file with an option or setting.
- Reading or changing the Python version's `games.json`.
- Paths longer than 260 characters (Q14).

## Decisions

The user accepted the suggested answers to V-Q3 and Q1 to Q5, and added the last two points. Q1 to Q5 are F2-Q1 to F2-Q5 in `docs/v1-plan.md`.

- **V-Q3 Third-party libraries:** only when the user approves each one. None is approved for F2.
- **Q1 Format and place:** plain text, one name per line, next to the program.
- **Q2 Entries:** games only. The three Marvel entries stay; Notepad, VS Code and Spotify go.
- **Q3 Missing or invalid file:** stop with a clear message.
- **Q4 Empty list or bad entries:** stop with a message if the list is empty; warn about bad entries and skip them.
- **Q5 Changes while running:** they don't apply until a restart.
- **Added by the user:** the real list is `games.txt` in `cpp/`, tracked in Git, and the build copies it next to the `.exe`.
- **Added by the user:** the program finds the list using the `.exe`'s own folder, never the folder it was started from.

The user answered Q6 and accepted the suggested answers to Q7 to Q14:

- **Q6 Other games:** none for now.
- **Q7 Output after loading:** the number of games, then each name on its own line in file order.
- **Q8 Reporting problems:** exit code 1 for every stop. Warnings and stop messages go to error output.
- **Q9 Names that don't end in `.exe`:** bad entries, so warn and skip.
- **Q10 Blank lines, spaces and tabs around a name, and duplicates:** tidied up silently. The first of any duplicates is kept.
- **Q11 Comments:** yes, lines that start with `#`.
- **Q12 File that isn't UTF-8:** the whole file is invalid, so stop with a clear message.
- **Q13 Automated tests:** a small set that stays in the project, without a framework, run with one command.
- **Q14 Paths longer than 260 characters:** out of scope.

### Details the user accepted

These follow from the answers to Q1 to Q5 or from F1. The user read and accepted them on 2026-12-23:

- `Game Performance Tracker` stays as the first line, even before a stop message (S5).
- Warnings give the line number, text and reason (S7), and stop messages give the full path (S11 to S13).
- A line with characters that Windows file names can't contain is a bad entry (S7).
- If every entry is bad, that counts as an empty list, so the program stops (S13).
- The build fails if it can't copy the list (E1, E2).
- Paths and names with non-English characters work (E7, E9).

## Open questions

None. Q1 to Q14 are all answered above.
