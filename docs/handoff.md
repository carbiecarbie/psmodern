# Session handoff

Last updated: 2026-12-24

## Release 1.12.2 (authorized, in progress)

On 2026-12-24 the maintainer decided that 1.12.2 ships the side map fix and the
PT-BR v2.7 update together, both described below, and authorized the commits,
the push to `main`, the tag, the three packages and the publication. The
maintainer reported no play-test of the joined build.

The complete suite passed 491/491 with no skip on the code of these commits.
After it only the version, its two test literals and documentation changed.
1.12.0 and 1.12.1 were packaged but never published; do not move their tags.

Pull request 19 (Linux) reads `translation_source_url`, which this release
removes; it must use `download.url` instead.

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

The packaged 1.12.1 below predates this change.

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

## Release 1.12.1 packaged, superseded by 1.12.2

At the maintainer's request (2026-12-21), 1.12.1 replaces the unpublished
1.12.0 and adds milestone 28. Release commit
7249bc4308de4ad80b1a82aae69602daccbbe46a (Prepare release 1.12.1) and annotated
tag `v1.12.1` were pushed. All three packages cite that commit. The latest
published release is still 1.11.0. Do not move `v1.12.1` or `v1.12.0` (at
`97d5e45`; its packages stay in `../release-1.12.0/`).

Review files, outside the repository in `../release-1.12.1/`:

- PSModern-1.12.1-android-arm.apk (22,506,434 bytes), SHA-256
  1d0bbcaf0bae84e8457cce8efa9e9557689aa75f018de5f18f02a143c4332645.
- PSModern-1.12.1-macos-universal.zip (5,604,973 bytes), SHA-256
  979d2265dfbffc12355fbe7280b6df646213b47787e5af653f7ebca3c5186e4f.
- PSModern-1.12.1-windows-x64.zip (5,698,559 bytes), SHA-256
  96f9ede67bb3b1d3f7335c31e576499bb4f8b5b6b0b4096dcfbb8cb32b484e70.
- release-notes.md, SHA256SUMS.txt, LEIA-ME-REVISAO.md and validation logs.

The notes keep the options format 8 downgrade warning (Side preference).

Verification:

- The final version build passed and the fast suite passed 208 of 208 with no
  skip (`build-rel/release-1.12.1-build.log`, `release-1.12.1-fast.log`). The
  complete suite (485) and the playthrough group (378) of milestone 28 are
  reused under `tools/AGENTS.md`: only the version, its two test literals and
  documentation changed after them.
- Windows: the official script passed. The extracted ZIP reported PSModern
  1.12.1 with only System32 on `PATH`.
- Android: the official signed script passed. `versionCode` 11201, same package
  name and certificate as the local official 1.11.0 APK.
- macOS: Package macOS run 50945409416 passed, including the extracted app,
  its signature and both architectures. The downloaded ZIP matches its checksum.
- CI run 50945404135 on the release commit passed on Windows and macOS, and so
  did run 50944280062 on milestone 28. Without ROMs, their ROM tests skip.

1.12.1 will not be published. A kit with the final Windows ZIP, two isolated saves
and a guide is in `../teste-final-1.12.1/` (`Guia.md`). The maintainer played
the Windows package on 2026-12-24: battle accepted, side map to be fixed (see
above). No physical Android or macOS test or device update was done.

## Other pending items

Issues #20 and #21 await feedback on 1.11.0. No Quick or palette work is
approved. No psmodern-re changes were needed. The private citation checker
still has the previously recorded 13 entries in three unchanged files.
