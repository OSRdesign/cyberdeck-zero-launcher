# PDA profile: measurements and open points

Moved here from [The PDA profile](../PDA-PROFILE.md) on 2026-11-30.

## Limits

- Accuracy has only been measured on synthetic strokes made from the table's own templates (99.5 % correct on them,
  about 82 % under harsh noise). On the first board test 11 of 26 letters were refused before the training page
  existed. A capture session with a real stylus is planned.
- The physical size of the Pi 4 B's Freenove panel is a guess, to be checked with a ruler.
- Keys from the band do not reach compat apps (they are hidden on portrait).
- An app shown upright in portrait (it declares `X-Portrait`) draws the band itself, by the same setting, once it is
  built with a launcher toolkit that has it (v0.8.11, report 044; Serial Console was the first, see [Apps with the band](../PDA-PROFILE.md#apps-with-the-band)). The
  app reads your trained glyphs when it starts: a glyph trained while it is open counts there after its next start.
  Apps shown turned, and apps built with an older toolkit, keep the standard keyboard.
- A turned app at rotation 180 (PDA mode On rotate right) has not run on a board.
- PDA mode's restart (exit status 76, restarted by both launcher units) was tried on the tablet (v0.8.9, see "Large
  screens: the tablet"); a run on a Pi board is not recorded.

## Render sources

The 480x800 pictures of the guide are renders made by the launcher's render harness, not photographs of the board.
They were last re-rendered with v0.10.10 (byte-identical to the v0.10.12 renders, checked 2026-11-30).

The Serial Console pictures show the app in its demonstration world, made by the apps repo's headless harness (scene
`portrait-band`) with the shipped strokes table: "help" has been written into the line field. They are not photographs
of a board.

The four tablet pictures are renders made by the launcher's render harness at 800x1280 (scenes `pda_tablet`,
`pda_tablet_terminal` and `pda_mode` in `projects/APPLaunch/tests/render/`), with the tablet's board name and panel
size. They are not photographs of the tablet.
