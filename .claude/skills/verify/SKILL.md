---
name: verify
description: Checks a PSModern change by playing the real game - builds it, drives the actual program from a save with keys on an invisible screen, looks at every picture, checks sound and saved state, compares with the previous version and reports in plain words. Use before committing a change to game code, when a task claims to be done, or when asked whether something works, looks right or matches the original.
---

# Verify PSModern

Answer one question: **does the change work in the real game?** Passing tests
are not that answer. Do the noticing yourself: never ask the maintainer to look
for something you can find in a picture, a sound level, a log or a save.

This does not replace the complete suite ([tools/AGENTS.md](../../../tools/AGENTS.md)),
the lockstep runs or the maintainer's acceptance. Say which is still pending.
Documentation-only changes need no verification.

## 1. Say what must be true

Read the task or plan and the whole diff, uncommitted files included. Write a
short list of what a player would see, hear or find saved, each line specific
enough to be wrong: "closing the map leaves the dungeon where it was", not "the
map works". Include:

- the changed behavior, in the US version and, when text or data is involved,
  the Brazilian one;
- one way it can go wrong: cancel, a refusal, no meseta, a closed door;
- one neighbor that shares the changed code and must **not** have changed;
- every setting that reaches it: wide modes, Automap, Game windows, language;
- save and Continue when it touches anything that persists.

Scale it to the change: a one-line fix may need one route.

## 2. Build and run the cheap checks

Build `build-rel`, then run the affected tests and `ctest -L fast`
([development](../../../docs/development.md)). Fix failures before playing.
Without a ROM only the start screen runs (`--launcher`): report the rest as
**not verified**. Never fill the gap by reasoning from code.

## 3. Play it

[play.py](play.py) runs the real program on an invisible display with a private
player folder and copies of saves, so it never touches the maintainer's screen,
saves or settings. `--help` lists every step.

```sh
python .claude/skills/verify/play.py --start extra/town-04 -c "load; hold Left 1; key x"
```

- **Where to start.** `--start` takes a `.sav` file or the name of a playthrough
  link (`link-01` to the last) or extra (`extra/town-04`, `extra/dungeon-f21`)
  from `PSMODERN_REFERENCE_DIR`; the names are the folders under
  `recordings/us/playthrough`. Each is the save at the **end** of that
  recording, so look at the first picture to learn where it is. `--profile`
  copies a whole `PSModern` folder, which is how options and translations come
  along; to check Continue or a saved setting, pass the last run's
  `appdata/PSModern` to a second run. `--title` starts a new game.
- **Keys** are the [default controls](../../../docs/player-controls.md#default-controls):
  in the game `x` confirms and opens the field menu and `z` cancels; inside
  Options it is the reverse. `m` is the map, `Escape` the Options. To save in game: `key x; wait 1; key Down 4`, then `key x; wait 1`
  four times. A save that changed is listed with its party, meseta and place.
- An Options or map press can be refused for a frame while walking: before
  blaming the change, press again and check the handoff's known defects.
- **Random encounters** interrupt routes: pass `--flags="--encounter-rate 0"`
  unless they are what changed.
- **Transitions** need `watch`: a jump of 20 frames is invisible to `key`,
  which takes its picture after everything has settled.
- **Wide modes and the side map** need `fullscreen` before anything else.
- **Two versions.** For a visual change, or to see that nothing else changed,
  play the same steps on the previous revision and use `--compare`. `--build`
  takes another worktree's `build-rel` or an extracted release package. This is
  the strongest check: it shows the old defect beside the fix. Animation and
  timing make small differences: it tells you where to look, not who is right.
- Independent routes can run at the same time.

It needs `wine xvfb xdotool python3-pil`, on Windows inside the default WSL
distribution; the script moves itself there. Evidence goes to `verify-evidence`
beside the checkout. Pictures and sound contain original game material: keep
them out of the checkout and out of Git.

**What it cannot show.** The Windows program runs under Wine with software
drawing. Real Windows behavior (graphics driver, file dialogs, file replacement
under a crash, controllers), Android and macOS are not covered. Frame pacing
and audio gaps seen here belong to the virtual machine.

## 4. Look at the evidence

Open `sheet.png`, then open at full size every picture a claim depends on. For
each, write what is actually there **before** deciding whether it is right.
Look for:

- text cut off, overlapping, untranslated or in the wrong place;
- wrong or missing tiles, sprites, colors or cursor;
- leftovers of the previous screen, a window that did not close, or a picture
  that moved when it should have stayed;
- `NO VISIBLE CHANGE` after an input that should do something;
- `silent` where the original plays music or an effect. `sound.wav` shows that
  something played and when, not that it sounds right;
- any line under `LOG LINES TO EXPLAIN`.

A finished run means only that the game did not crash, hang or show a message
box. Then compare with the original: the reference emulator
([reference driver](../../../docs/development.md#reference-driver)) and
[how it works](../../../docs/how-it-works/README.md). Check
[original quirks](../../../docs/original-quirks.md) before calling something a
bug: it may be kept on purpose. With no evidence of how the original behaves,
say so.

## 5. When something is wrong

Repeat it once to be sure, keeping the shortest steps that show it. If the
change under verification caused it, fix it within the task's scope, then
repeat the failed route and the neighbor. If it was already there, report it
and leave it alone.

## 6. Report

Write to the maintainer in Portuguese, for someone who has not read the code.
Lead with the verdict:

- **Works**: every claim was played and seen.
- **Broken**: what happens, what should happen, and the steps to see it.
- **Partly verified**: what works, what was not checked, and what is missing.

Then one line per claim: what you did, what you saw, pass or fail. Show the one
to three pictures that prove the main result, or the defect. Name what was not
checked and why, including pending suites.

End with what needs a human, only for what
[Play-tests](../../../AGENTS.md#milestone-workflow) reserves for one: how it
sounds, how input feels, a real device. Give each as one action and its expected
result, prepared as in [docs/playtests.md](../../../docs/playtests.md). If
nothing does, say that nothing is needed.

Never write "should work", never count a picture you did not open, and never
report a test result as if you had played it.
