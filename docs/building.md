# Building the C++ tracker

These steps start from a 64-bit Windows 11 PC with no developer tools.

## 1. Install the tools

1. **Git:** install it from <https://git-scm.com/download/win>. The default options are fine.
2. **Visual Studio 2022 Community:** download the installer from <https://aka.ms/vs/17/release/vs_community.exe> and run it. On the **Individual components** tab, select these three, then install:
   - MSVC v143 - VS 2022 C++ x64/x86 build tools (Latest)
   - Windows 11 SDK (10.0.26100.x), where the last number changes with Visual Studio updates
   - C++ CMake tools for Windows

If Visual Studio 2022 is already installed, open **Visual Studio Installer**, choose **Modify**, and add whichever of the three are missing.

## 2. Open the right terminal

Open **Developer PowerShell for VS 2022** from the Start menu. Use it for every command below.

The CMake installed above normally works only in a Visual Studio developer terminal. In an ordinary PowerShell window, the build stops with an error like this:

```
cmake : The term 'cmake' is not recognized as the name of a cmdlet, function, script file, or operable program.
```

If you see it, open Developer PowerShell instead. If you have also installed CMake separately, an ordinary window may work, but these steps weren't checked that way.

## 3. Check the tools

| Command | What it checks | Version these steps were checked with |
|---|---|---|
| `git --version` | Git | 2.44.0 |
| `cmake --version` | CMake | 3.31.6 (the project needs 3.21 or later) |
| `cl` | C++ compiler (MSVC) | 19.44.35224 |
| `$env:WindowsSDKVersion` | Windows SDK | `10.0.26100.0\` |

If a command isn't recognized, or the last one prints nothing, that tool is missing: go back to step 1.

Visual Studio itself was version 17.14.

## 4. Get the code

```powershell
git clone https://github.com/MagNiki122/game-performance-tracker.git
cd game-performance-tracker
git switch cpp-rewrite
```

The C++ version is on the `cpp-rewrite` branch. Run the remaining commands from this `game-performance-tracker` folder.

## 5. Build

Prepare the build. You need this the first time, and again if you delete `cpp/build`:

```powershell
cmake -S cpp -B cpp/build -G "Visual Studio 17 2022" -A x64
```

It worked if the last line starts with `-- Build files have been written to:`.

Then build Debug, Release or both. Debug is easier to investigate in a debugger; Release is optimized.

```powershell
cmake --build cpp/build --config Debug
cmake --build cpp/build --config Release
```

Each build worked if its output has a line naming the program it made, such as `game-performance-tracker.vcxproj -> ...\cpp\build\Debug\game-performance-tracker.exe`, and no `error` lines. You see that line even if the program was already up to date. `$LASTEXITCODE` is 0 after a build that worked, and another number after one that failed. This only counts if `cmake` ran: if you see "not recognized", nothing was built, and `$LASTEXITCODE` still has its value from an earlier command.

The build also copies the game list, `cpp/games.txt`, next to the program. If the list is missing or can't be copied, the build fails with an error naming the file.

After changing the code, run the build command again. If the tracker is still running, stop it with Ctrl+C first. Otherwise the build can't replace the file and fails with `LNK1168` or `LNK1104`.

## 6. Run

```powershell
.\cpp\build\Debug\game-performance-tracker.exe
.\cpp\build\Release\game-performance-tracker.exe
```

Each one prints the games in its list, then waits for one of them to start:

```
Game Performance Tracker
Games in list: 3
marvel-Win64-Shipping.exe
marvelrivals.exe
marvel.exe
Waiting For Game...
```

It checks every 3 seconds. A game that is already running counts too. When it finds one, it says which and keeps running:

```
Game Detected: marvel-Win64-Shipping.exe
```

While the game runs, it prints the whole PC's CPU and RAM usage every second:

```
21:15:03  CPU 23.4%  RAM 41.2% (13.1 GB)
21:15:04  CPU 25.1%  RAM 41.3% (13.1 GB)
```

- **The time** is when the reading was due, in your PC's time zone. The first line comes one second after the game is found.
- **Gaps:** if the PC is too busy to take a reading within half a second, that line is skipped, and the next CPU reading covers the gap. The time also jumps if the PC sleeps or its clock is changed.
- **`CPU not available`** means that there is no reading for that second. Windows couldn't provide it, or the PC has just woken from sleep. The tracker keeps trying every second.
- **The RAM figure in GB** is the amount in use, not the total installed. The percentage is of the RAM Windows can use, which can be slightly less than what is installed. RAM that Windows only uses to cache files counts as available. 1 GB here is 1024 × 1024 × 1024 bytes.
- **`RAM not available`** means that Windows couldn't provide the RAM reading for that second. The tracker keeps trying every second. CPU and RAM can fail separately.
- **Task Manager can show a different CPU number.** The tracker shows how much of the time the processor was busy. Task Manager also takes the processor's speed into account, and updates at different moments.
- **Task Manager can show a slightly different RAM number.** One possible reason is that it updates at different moments. How it counts RAM in use hasn't been checked.
- **On a PC with more than 64 logical processors,** the CPU readings may be wrong.

The readings aren't saved yet, so they are gone when the game closes or you stop the tracker. Because the tracker looks for games every 3 seconds, a few CPU lines can appear after the game has closed.

When you close the game, it says so and waits for the next one:

```
Application Closed
Waiting For Game...
```

If a game higher in your list starts while a lower one is tracked, the tracker switches to it and prints only a new `Game Detected:` line. It ignores games lower in the list.

If a game closes and starts again before the next check, the tracker can't see that. The session continues, and so do the CPU lines.

To stop the tracker, press Ctrl+C. It doesn't stop by itself, unless it can't use the game list.

Run it from a terminal. If you double-click it and it can't use the game list, its window closes too quickly to read the error.

The tracker doesn't need administrator rights. If it warns that Windows couldn't provide the list of running programs, it keeps trying by itself. If no game is found for a long time after that, restart it.

The program reads `games.txt` from the folder its `.exe` is in. If you move the `.exe`, move `games.txt` with it.

## 7. Change the game list

1. Edit `cpp/games.txt`.
2. Run the build command from step 5 again. It copies the list next to the program.
3. Start the program again. It reads the list only when it starts.

Each build updates only its own copy: building Debug doesn't change the list Release uses. Don't edit the copy next to the program, because the next build overwrites it.

Rules for the file:

- Order matters. If several listed games are running at a check, the one highest in the list is chosen. Put the real game above its launcher, so the tracker switches to the game when it starts. If the launcher stays open after the game closes, the tracker goes back to the launcher. Leave launchers out of the list if you don't want that.
- Put one name on each line, exactly as Task Manager's **Details** tab shows it, such as `marvel.exe`.
- Lines that start with `#` are notes and are ignored, even with spaces or tabs before the `#`. A `#` later in a line doesn't start a note.
- Blank lines, spaces and tabs around a name, and repeated names are fine. Names that differ only in upper and lower case count as repeats, and the first is kept.
- A name that doesn't end in `.exe` (in upper or lower case), or that contains `\ / : * ? " < > |` or a control character, is skipped with a warning that gives its line number.
- Save the file as UTF-8, which is Notepad's default. "UTF-8 with BOM" works too, and so do both Windows and Unix line endings.

If the program can't use the list, it shows one of these errors with the file's full path, and exits with code 1:

| Error | What to do |
|---|---|
| `The game list is missing` | Build again, or put `games.txt` next to the `.exe` |
| `The game list can't be used because it isn't saved as UTF-8 text` | In Notepad, use **Save as** and set **Encoding** to UTF-8 |
| `The game list can't be used because` followed by another reason | Fix the reason given, such as closing the program that has locked the file |
| `The game list has no usable names` | Add at least one name, and fix any lines the warnings mention |

Fix the list in `cpp/games.txt`, then build again.

One other error is very unlikely: `Windows didn't say which folder the program is in`. Start the program again. If the error comes back, move the program and `games.txt` to another folder.

## 8. Run the automated tests

After a build, run the command for the version you built.

Debug:

```powershell
.\cpp\build\Debug\tracker-tests.exe
```

Release:

```powershell
.\cpp\build\Release\tracker-tests.exe
```

It lists each test as `PASS` or `FAIL`, then the totals. `$LASTEXITCODE` is 0 only if every test passed. The tests take about 20 seconds. They use temporary files, never `cpp/games.txt`, and start harmless stand-in programs instead of real games.

## Start again from a clean build

Everything the build makes is in `cpp/build`, which Git ignores. To start again, delete that folder and repeat step 5:

```powershell
Remove-Item -Recurse -Force cpp/build
```

## Build in another folder

To send all build output somewhere else, use that folder in place of `cpp/build` in every command. For example, with `tests/tmp/build`:

```powershell
cmake -S cpp -B tests/tmp/build -G "Visual Studio 17 2022" -A x64
cmake --build tests/tmp/build --config Debug
cmake --build tests/tmp/build --config Release
.\tests\tmp\build\Debug\game-performance-tracker.exe
.\tests\tmp\build\Release\game-performance-tracker.exe
.\tests\tmp\build\Debug\tracker-tests.exe
```

Git ignores `cpp/build` and `tests/tmp`. If you choose another folder inside the project, Git lists the build output as new files.
