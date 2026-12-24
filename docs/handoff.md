# Session handoff

Last updated: 2026-12-24

## Release 1.12.2 published

[PSModern 1.12.2](https://github.com/carbiecarbie/psmodern/releases/tag/v1.12.2)
was published on 2026-12-24 from `3dc65b2a377e7aded0077719e122965f0fa687f4`
(tag `v1.12.2`), with the maintainer's authorization. It is the first release
since 1.11.0 and ships milestones 27 and 28, the side map fix and the PT-BR v2.7
update, both described below. 1.12.0 and 1.12.1 were packaged but never
published; do not move their tags.

- Tests: the complete suite passed 491/491 with no skip on the code of the
  release. After it only the version, its two test literals and documentation
  changed, so the release commit reused it and passed the build and the fast
  suite (208/208, no skip).
- [CI run 51537200621](https://github.com/carbiecarbie/psmodern/actions/runs/51537200621)
  passed on Windows and macOS, without ROMs.
- Windows: the extracted ZIP passed version, setup, US and BR startup, save
  creation and normal exit checks, with isolated profiles in an accented path
  and `PATH` limited to System32.
- Android: signed APK, `versionCode` 11202, same package name and certificate
  as 1.11.0. Not installed on a device.
- macOS: [Package macOS run 51540666777](https://github.com/carbiecarbie/psmodern/actions/runs/51540666777)
  passed on its third attempt, including the extracted app, its signature and
  both architectures. GitHub cancelled the first two after 15 minutes without
  a free macOS runner; rerunning the same run is enough when that happens.
- The three public downloads match the local SHA-256 values.

The maintainer had played the 1.12.1 Windows package (battle windows accepted)
and reported no play-test of the 1.12.2 build. A kit is in
`../teste-1.12.2/` (`Guia.md`). Packages, notes and logs are in
`../release-1.12.2/`.

Pull request 19 (Linux) reads `translation_source_url`, which this release
removes; it must use `download.url` instead. Its author was
[told on 2026-12-24](https://github.com/carbiecarbie/psmodern/pull/19#issuecomment-8033021188).
The file picker labels in its `platform_linux.cpp` still name only v2.6.1, while
the other platforms now say v2.6.1 / v2.7; raise that in the review.

## Side map keeps the picture in place

While testing the 1.12.1 package on 2026-12-24 the maintainer accepted the
battle windows and rejected one thing: with Automap on Side, opening the full
map centred the picture, and closing it left the picture centred for 20 frames
before it moved back. The view and the panel must keep their places, and the
maintainer asked for the same with Options.

A host menu no longer ends the tracked walk (`FrameDriver::track`), so
`side_map` keeps its value through the hold. The panel's hint reads Close while
the full map is open. The game's own field menu, dialogue and battles still
centre the picture. `rom_us/br_automap_session` cover every frame from opening
to walking again: 140 frames without the panel for the map and 141 for Options
before, 0 after.

Rendered frames are in `../side-map-evidence/`. The kit with only this fix is
`../teste-mapa-no-canto/`.

## Brazilian Portuguese update

The maintainer requested only the Brazilian revision in the
[SMS Power! update](https://www.smspower.org/Translations/PhantasyStar-SMS-PT-BR).
Tag [v2.7](https://github.com/maxim-zhao/psrp/tree/v2.7) points to
`27ff4fc0a6d3f65d841c2d28e961b8866ffb1700`. The launcher downloads it or
accepts its source ZIP. Only PT-BR is enabled from v2.7. The new manifest
(`src/app/translation_manifest.h`) pins two shared
and six Brazilian files. The standalone pack overrides only `sms-pt-br`
in memory, preserving older packs, other scripts, Tec Toy and existing saves.
There are 66 changed records out of 459. The extra item action from the ROM
patch and the European Portuguese script are outside scope.

Verification before joining the side map fix, on Windows, UCRT64:

- Configure with `PSMODERN_TRANSLATION_PT_BR_ZIP=../sms-pt-27/psrp-2.7.zip`
  alongside the v2.6.1 ZIP. Build passed. The first standalone probe reached
  the existing German switch check without German installed. The test now
  verifies refusal in that case and keeps the switch for full packs.
  All 11 focused tests passed (`pt27-target.log`), including both cartridges.
- `ctest --test-dir build-rel -LE '^playthrough$' -j 16 --output-on-failure --no-tests=error`
  passed 491/491 (0 failed, 0 skipped, 242.19 s). Waited for the PowerShell
  process to exit via the command session. See `build-rel/pt27-complete.log`
  and `build-rel/pt27-complete.exit` (0).
- The Windows downloader and importer installed the real ZIP in an isolated
  profile. Opened `../sms-pt-27/Previa/Jogar PT-BR.cmd` with US Rev-A and
  verified the Portuguese window title. Inspected the installer and revised
  dialogue rendered from that pack. The two-word continuation in Nero's
  opening speech also occurs in v2.6.1. No manual play or Android/macOS run.
  The preview executable SHA-256 is
  `aab82936288327a51674cfacbdf7ce748d5ab8776ffd286ad637777d782051b9`.

## Verify skill

`.claude/skills/verify/` plays the real game with scripted keys on an invisible
display (Wine and Xvfb in WSL) and records pictures, sound and saved state. On
2026-12-24 it showed the side map defect in the 1.12.1 package and its absence
in 1.12.2, and saved in game and loaded the result with Continue. It ran the
US and Brazilian ROMs. Not tried: a native Linux build and the
Japanese ROM. An invisible Windows desktop does not work: the game never gets
keyboard focus there. Evidence is in `../verify-evidence/`.

## Options opens on one press

Fixed on 2026-12-24, after the 1.12.2 release and not yet in a package. With a
full party standing in a town, about one Options press in five did nothing. The
frame often ends after the walking wait, and `FrameDriver::request_menu`
accepted it only inside two calls of the walking pass. It refused the frames
that ended between those calls (`00:0B17`, `00:0B1A`) or in the main loop on the
way back (`00:00BB`, `00:00E6`, `00:0B08`). It now accepts the whole pass
([rules](development.md)); the checks made when the menu opens are unchanged.

- Driver, 400 presses each on `link-05`: US 86 ignored before and 0 after,
  Brazilian 94 and 0.
- Real game under Wine, six runs of eight presses per build (five US, one
  Brazilian): 8 of 30 attempts to open ignored before, 0 of 24 after; none to
  close in either.
- Map and Options in a dungeon (`extra/dungeon-f21`): 400 presses each, none
  ignored before or after. The controller's Options button uses the same code
  and was not pressed in the game.
- `rom_us/br_options_press` fails on the old driver and passes now. It also
  walks into battles and other scenes: no press opens Options later.

The first automatic review (Astra, `high`) of that commit found no defect in it
but noticed that the test never stood on the world map. There the same defect
remained, with another cause: the request was accepted, and the tile animation
(`01:630A`) made the pass outlast the frame, where the request expired. A
request from a walking pass still going on now keeps one more frame.

- Driver, 300 presses standing on the world map (`link-08`): US 21 ignored
  before and 0 after, Brazilian 30 and 0.
- Real game under Wine, US, four runs of twelve presses per build: 2 of 26
  attempts to open ignored before, 0 of 24 after.
- The second review found two host defects in the first version of this fix,
  both corrected: F5 during the extra frame showed a false save failure, and
  the picture behind Options could be one frame old. These two were checked by
  reading, not reproduced.
- Complete suite, same command as above: 493/493 (0 failed, 0 skipped, 379.41 s).
  See `build-rel/options-world-complete.log` and `.exit`.

A press during a step or while the dungeon view turns is still refused, as
designed. Not checked: real Windows, a controller, Android and macOS. Evidence
is in `../options-press-evidence/` (the world map part in `astra/`).

## Milestone 28 closed

The maintainer accepted [milestone 28](milestone-28-plan.md) on 2026-12-21
after the play-test and authorized its commit and push to `main`: **Close
milestone 28 with whole Enhanced windows**. The complete suite (485) and the
playthrough group (378) passed on its final production build. No next milestone
was started.

[The roadmap](roadmap.md) records the next directions: Linux, modded Nintendo
Switch and mods. The order from 29 on, with Linux first, is a proposal. The
randomizer stays in its author's fork.

On 2026-12-24, with the maintainer's approval, both community pull requests
got a reply:

- Pull request 14 (randomizer): declined and closed. It stays in its author's
  fork.
- Pull request 19 (Linux): open. The reply says its review comes after the next
  release and asks for ROM test results and a default `appimagetool` SHA-256 in
  `tools/package-linux.sh`. CI run 49588023597 on `d0db8af6` was approved after
  reading its workflow and packaging changes, and passed on Linux, Windows and
  macOS without ROMs. The port was not built or tested here.

## Other pending items

Issues #20 and #21 await feedback on 1.11.0. No Quick or palette work is
approved. No psmodern-re changes were needed. The private citation checker
still has the previously recorded 13 entries in three unchanged files.
