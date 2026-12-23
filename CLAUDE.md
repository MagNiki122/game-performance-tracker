# Game Performance Tracker

We are rewriting this Python tracker in C++ for Windows. The Python code in `src/gpl/` is the reference for how it should behave.

## Rules

- **Build one small feature at a time, from an approved spec.** Specs are in `docs/specs/`. Only I can approve one. If there is no approved spec, don't write the code.
- **Throwaway experiments are allowed without a spec, but only in `experiments/`.** Never copy experiment code into the app.
- **After each feature, explain it to me and ask me 3 questions** about how it works. Don't commit until I've answered them and approved the commit.
- **Never change code after a review without my approval.** Show me the findings and wait for me to say which to fix.
- **Start every qa or reviewer report to me with one short table** of the problems and your recommendation for each.
- **After small fixes, retest only what changed, plus the automated tests.** Do a full qa run once per feature.
- **The tracker must never open a handle to a game's process, inject into it or read its memory,** because of anti-cheat. If a feature seems to need that, stop and ask me.
- **Every C++ file must directly include the header for everything it uses.** Don't rely on another header to bring it in.
- **Mark anything that needs the AMD desktop GPU as "not tested" on the laptop.** Simulated data or a different GPU doesn't count as testing it.
