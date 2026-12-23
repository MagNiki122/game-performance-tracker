# F3: How to detect a running game

**Decision: design A**, chosen by the user on 2026-12-23. For Q8, the user chose to show the message once and keep trying.

The user also ruled out ever opening a handle to a game's process (`CLAUDE.md`), so the "F4 alternative" below can't be used.

Compares designs for Q7 in `docs/specs/game-detection.md`.

## What "notified by Windows" means without administrator rights

- **Real notification is ruled out.** Microsoft's example using `Win32_ProcessStartTrace` [must run as administrator](https://learn.microsoft.com/en-us/powershell/module/cimcmdlets/register-cimindicationevent?view=powershell-5.1). Windows event tracing is limited to [administrators, one special user group and some services](https://learn.microsoft.com/en-us/windows/win32/api/evntrace/nf-evntrace-starttracew).
- **Window notifications don't fit.** They report [new windows, not new programs](https://learn.microsoft.com/en-us/windows/win32/winauto/event-constants), so a game that is slow to open its window could miss the 4-second limit.
- **WMI is what remains.** WMI is Windows' built-in management service. It sends the tracker an event, but gets it by [checking repeatedly itself](https://learn.microsoft.com/en-us/windows/win32/wmisdk/within-clause).

So both designs below check repeatedly. The difference is who does the checking.

## Design A: the tracker checks every 3 seconds

**How it works:** the tracker asks Windows for a [snapshot of all processes](https://learn.microsoft.com/en-us/windows/win32/api/tlhelp32/nf-tlhelp32-createtoolhelp32snapshot), compares the names with the list, picks the highest match, or waits 3 seconds and repeats. This is Python's approach, plus list order.

**Ownership and threads:** one thread; one handle, closed after each check.

**Main drawback:** it wakes every 3 seconds even when nothing has changed.

## Design B: WMI checks and tells the tracker

**How it works:** the tracker connects to WMI, asks for "new process" events, then looks once for games already running, because events only cover new ones. After that it waits for events.

**Ownership and threads:** one thread is enough, but it owns a COM connection (Windows' system for talking to services) and several objects that must be released in order.

**Main drawback:** more code and more overhead than A, for the same kind of checking.

## Comparison

| | A: tracker checks | B: WMI checks |
|---|---|---|
| New game within 4 s | Yes: 3 s plus a brief check | Expected with a 3 s interval; depends on WMI being on time |
| Already running, list order | Same check covers both | Needs a separate first look |
| Runs under 3 s | Can be missed | Can be missed |
| Ctrl+C within 1 s | Yes: [Windows ends the program by default](https://learn.microsoft.com/en-us/windows/console/handlerroutine) | Same |
| Administrator rights | None documented for a process list | [Default access](https://learn.microsoft.com/en-us/windows/win32/wmisdk/access-to-wmi-namespaces) looks sufficient. Unverified for these events |
| Overhead | No figure found. [Less than WMI](https://learn.microsoft.com/en-us/archive/blogs/winsdk/accidental-denial-of-service-through-inefficient-program-design-part-1-watching-wmi-events-for-object-creation-e-g-win32_process), says a Microsoft blog | Same blog: 5.8–7.0% CPU, but for two users checking every 1 s on a server. No figure for our case |
| Noticing the close (F4) | Same check, run more often | A second event type, also found by checking |
| Process ID (F5, F7) | [Included](https://learn.microsoft.com/en-us/windows/win32/api/tlhelp32/ns-tlhelp32-processentry32w) | [Included](https://learn.microsoft.com/en-us/windows/win32/cimwin32prov/win32-process) |
| What can fail | The snapshot call | Connecting, subscribing, or WMI stopping midway |
| Code and learning | Small: a handle, a loop | Several times more (estimate): COM, WMI, its query language |
| Testing on the laptop | Stand-ins with listed names | The same, plus WMI failures, which are hard to cause |

## Points that apply to both

- **Overhead during play:** none in F3, because the tracker closes after detection. It matters from F4 on.
- **F4 alternative:** either design can instead ask Windows to signal when that one process ends. This [needs a handle to the game](https://learn.microsoft.com/en-us/windows/win32/procthread/process-security-and-access-rights), which its protection might refuse (unverified).
- **Anti-cheat:** in both, the tracker only reads names and never touches the game. What WMI itself does is unverified. Marvel Rivals' site [prohibits Process Hacker, Process Monitor, System Informer "etc."](https://www.marvelrivals.com/guide/20250226/41348_1214569.html) while playing. It doesn't mention trackers like this one. Whether either design could be flagged is unverified; only the publisher can confirm.
- **AMD desktop:** no GPU is needed, but detecting the real game stays "not tested" until you play it.

## Does Q8 change the comparison?

Not the ranking. "Stop with a message" is easy in both. "Keep trying" is almost free in A, because the next check is the retry. In B it means reconnecting and repeating the first look, so it widens A's lead.

## When each is the best choice

- **A:** you want the least code and the fewest things that can fail.
- **B:** you want to learn COM and WMI, or later need other information that WMI provides.

**Recommendation: A.** Without administrator rights, B still checks repeatedly, only less directly. The choice is yours.
