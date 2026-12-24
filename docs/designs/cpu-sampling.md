# F5: One loop or separate threads for sampling

**Decision: A, one loop.** Chosen by the user on 2026-12-24.

For `docs/specs/cpu-usage.md`. The tracker's own use will have a limit. That doesn't change the ranking, because both designs do almost the same work.

## The same in both

- **CPU reading:** [`GetSystemTimes`](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getsystemtimes) gives idle, kernel and user time. Kernel time already includes idle time, so the total is kernel plus user, and busy is the total minus idle. Each reading compares two calls. It takes no process handle, and its page lists no special rights. Above 64 logical processors it covers only one processor group.
- **Schedule:** due times count from `Game Detected: `, so delays don't add up. A sample over 0.5 seconds late is skipped.
- **Clock:** `steady_clock` ignores clock changes. Its Windows counter [keeps counting during sleep](https://learn.microsoft.com/en-us/windows/win32/sysinfo/acquiring-high-resolution-time-stamps), so samples missed while asleep are skipped.
- **Sleep:** comparing it with a [clock that stops during sleep](https://learn.microsoft.com/en-us/windows/win32/api/realtimeapiset/nf-realtimeapiset-queryunbiasedinterrupttime) shows that the PC slept, so measuring can start afresh.
- **Ctrl+C:** Windows [ends the program from its own thread](https://learn.microsoft.com/en-us/windows/console/handlerroutine). F10 may change this.

## Design A: one loop

One thread sleeps until the next sample or game check is due, does it, and repeats. If both are due, the sample goes first.

**Main drawback:** a slow step delays everything after it. Over 0.5 seconds can skip a sample. A reading and a check that together take over 1 second can break F4's 4-second limit.

## Design B: separate threads

One thread samples and the other checks for games. They share the current session, its samples and the output, so a lock must protect them. Without it, the program has a [data race](https://en.cppreference.com/w/cpp/language/multithread), which makes its behavior undefined.

A session can end or switch during a reading. The sampler must confirm, under the lock, that the session is the same before printing. Otherwise a CPU line could follow `Application Closed`.

**Main drawback:** more ways to go wrong, including timing bugs that tests can miss.

## Comparison

| | A: one loop | B: separate threads |
|---|---|---|
| Slow game check | Can skip a sample | Doesn't delay samples |
| Slow GPU reading (F7) | Delays CPU, RAM and checks | Still delays CPU and RAM, but not checks |
| Stopping cleanly (F10) | One wait to interrupt | Signal both threads, then wait for them |
| Testing | Simulated clock and readings; exact and instant | The same per thread, but overlaps need real threads |
| New ideas | Due times, a replaceable clock | Those, plus threads, locks and stop signals |
| New code (estimate) | 100–150 lines | 200–250 lines |
| Own CPU use | Today's checks plus one reading a second | The same, plus a little locking |
| Own memory use | Today's, plus samples | The same, plus a second thread's [stack](https://learn.microsoft.com/en-us/windows/win32/procthread/thread-stack-size) (1 MB reserved by default; much less normally used) |

## The tracker's own limit (Q9)

- **CPU:** at most 2% of one core, averaged over 10 minutes, accepted by the user on 2026-12-24. The experiment below measured under 0.6%. Check it again at F7, because GPU readings may cost more.
- **Memory:** 10 MB of private memory for a 10-hour session, accepted by the user. QA measured F4 at about 0.75 MB, and 10 hours of samples add about 1.2 MB. The rest is room for growth.

## Measured on the laptop, 2026-12-24

`experiments/sampling-timing/` ran one loop for 10 minutes idle and 10 at full load, on battery, printing to a file.

| | Idle | Full load |
|---|---|---|
| Whole PC busy | 12.4% | 99.8% |
| Skipped samples | 0 of 600 | 0 of 600 |
| Latest a sample started | 116 ms | 53 ms |
| CPU reading: average / slowest | 2 / 113 ms | 95 / 338 ms |
| Game check: average / slowest | 22 / 253 ms | 20 / 332 ms |
| Own CPU use, of one core | 0.56% | 0.58% |
| Private memory | under 1 MB | under 1 MB |

- One loop is fast enough: the slowest reading and check together would take 0.67 seconds.
- Under load, a reading mostly waits. The program used at most about 6 ms of CPU time per reading.
- **Sleep test:** the user put the laptop to sleep for about 2 minutes (not timed exactly), and `timing.exe sleep 90` reported 142.0 seconds. The clocks do show a sleep.
- **Not tested:** plugged in, printing to a terminal, the desktop, and the tracker itself during a real sleep.
- **Before F7:** time GPU readings on the AMD desktop. Until then: "not tested".

## When each is the best choice

- **A:** a snapshot and a CPU reading together stay well under 0.5 seconds, even at full load.
- **B:** snapshots are often slower than that, or you want to learn threads now.

**Recommendation: A.** It is simpler, and B wouldn't protect CPU samples from a slow GPU reading anyway. If F7 needs that, the GPU reading alone can move to its own thread and pass back its latest value. That stays a small change if readings are kept separate from the loop.
