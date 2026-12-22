# Session handoff

Last updated: 2026-12-21

## Milestone 28 closed

The maintainer accepted [milestone 28](milestone-28-plan.md) on 2026-12-21
after the play-test and authorized its commit and push to `main`: **Close
milestone 28 with whole Enhanced windows**. The complete suite (485) and the
playthrough group (378) passed on its final production build. No next milestone
was started.

[The roadmap](roadmap.md) records the next directions: Linux, modded Nintendo
Switch and mods. The order from 29 on, with Linux first, is a proposal. The
randomizer stays in its author's fork.

Pull requests 14 (randomizer) and 19 (Linux) are open and have no reply from
the maintainer. Their CI runs await approval. Both merge into `8ac2d10`
without conflicts; neither was built or tested here. No message was posted.

## Release 1.12.1 packaged for review, not published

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

Pending from the maintainer: the review of the final packages, then a separate
authorization to publish. The final packages were not play-tested, and no
physical Android or macOS test or device update was done.

## Other pending items

Issues #20 and #21 await feedback on 1.11.0. No Quick or palette work is
approved. No psmodern-re changes were needed. The private citation checker
still has the previously recorded 13 entries in three unchanged files.
