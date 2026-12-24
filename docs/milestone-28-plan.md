# Milestone 28 plan - Enhanced interface polish

**Status: completed and accepted, Tier B, 2026-12-21.** Implementation and
acceptance are recorded together in **Close milestone 28 with whole Enhanced
windows**.

## Scope

In the Enhanced interface, a window opened over another either leaves it whole
or covers it whole. Original mode, saves, settings and timing did not change.

## Defects and causes (ROM run, Enhanced, both cartridges)

1. **Rows lost under the cartridge's own lists.** Enhanced learns which rows of
   the party cards and battle windows are drawn by comparing the cartridge's
   name table with their layouts. A native list or message overlaps some of
   those cells, so the rows stopped matching, although Enhanced draws the list
   elsewhere. The battle item list (`00:3521`) cut the enemy windows and the
   last two cards, and the spell list (`00:3478`) the first two cards.
2. **Short lists left pieces of their parents below them:** the command panel
   under the battle spell list, a five-spell list under the ally picker
   (`00:3682`), and the field menu under the field spell list.
3. **Sheets and panels covered only part of a window.** The status and
   equipment sheets (`00:37CF`, `00:3707`) began 10 pixels too low. On the
   field, the caster's HP and MP window cut "Who?" and the help cut the cards.

## Decisions (maintainer, 2026-12-21)

- Enemy windows and party cards stay whole while a battle list is open.
- Battle and field spell lists and the battle ally picker are never shorter
  than the menu beneath them. Empty space with few spells is accepted.
- The sheets start at the top of the windows they cover. Over the item list,
  the equipment sheet takes the list's size.
- On the field, the caster's HP and MP cover "Who?" and the line of help covers
  the party cards. This was found during the implementation and approved in the
  play-test.
- The money window stays to the left of the member picker in the hospital and
  the church.

## Implementation

A row whose parent window is open now ignores the cells that an open native
list or message holds (`WindowState::covers`). Its other cells must still
match, so opening and closing stay progressive. Covered HP and MP come from the
RAM of the same picture. Only a member with a card on the cartridge gets one:
the absent and the dead have none (`00:2F16`). The final battle still shows no
enemy HP. A list whose first row arrives early also keeps its position now; it
used to lose it for one frame. How it works: [menus](how-it-works/menus.md).

## The 2026-12-10 audit's five suspicions

None was confirmed. The 24-item branch of `00:201C` and the world-map variant
of the stale battle layout already had tests. The church's second question is
correct and now has one. The end of a fight showed no difference in the 52
playthrough links beyond the accepted enemy `31h` exception. The lost fight
with that enemy was correct when forced through `00:1602`; no recording loses it.

## Validation and acceptance

- Complete suite on the final build: 485 passed, no failure or skip.
  Playthrough group: 378 passed, no failure or skip.
- The new battle, field-list and sheet scenarios failed before the fixes, at 1x
  and 4x. The church scenario is a regression test.
- In 59 recordings of both cartridges, no parent row is missing under an open
  list, except the card of a member who has just joined, which the cartridge
  has not drawn yet either. No settled window is cut by another, checked on one
  frame in four.
- The maintainer passed the Windows play-test on 2026-12-21. The one-spell
  battle list was not seen there: NOAH learns more spells after the first fight
  of the test save, which the guide did not say. The maintainer accepted it on
  the rendered pictures and the automated tests, which cover one spell on both
  cartridges.
