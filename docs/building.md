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

After changing the code, run the build command again. If the program is still running, for example paused in a debugger, close it first. Otherwise the build can't replace the file and fails with `LNK1168` or `LNK1104`.

## 6. Run

```powershell
.\cpp\build\Debug\game-performance-tracker.exe
.\cpp\build\Release\game-performance-tracker.exe
```

Each one prints this line and closes:

```
Game Performance Tracker
```

Run it from a terminal. If you double-click it, its window may close too quickly to read.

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
```

Git ignores `cpp/build` and `tests/tmp`. If you choose another folder inside the project, Git lists the build output as new files.
