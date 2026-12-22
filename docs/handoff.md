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

## Release 1.12.1 in preparation, not published

On 2026-12-21 the maintainer asked for 1.12.1 with milestone 28, to replace the
unpublished 1.12.0 (tag `v1.12.0` at `97d5e45`, packages in
`../release-1.12.0/`; do not move the tag). The latest published release is
1.11.0. The release commit is the one that holds this note; only the CMake
version and the matching literals in two tests changed since milestone 28.

- Validation: the milestone's complete suite (485) and playthrough group (378)
  are reused under `tools/AGENTS.md`. The final version build and the fast
  suite passed (`build-rel/release-1.12.1-build.log`, `release-1.12.1-fast.log`).
- Packages, public notes and the review guide go to `../release-1.12.1/`, by
  the steps in [development](development.md#release-packaging). The Windows and
  Android scripts need the release commit; the **Package macOS** workflow needs
  the pushed tag `v1.12.1`.
- The notes must keep the options format 8 downgrade warning (Side preference).
- Pending from the maintainer: the review of the final packages, then a
  separate authorization to publish. No physical Android or macOS test was done.

## Other pending items

Issues #20 and #21 await feedback on 1.11.0. No Quick or palette work is
approved. No psmodern-re changes were needed. The private citation checker
still has the previously recorded 13 entries in three unchanged files.
