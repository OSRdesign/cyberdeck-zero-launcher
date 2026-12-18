# 068: Launcher themes, contrast of the theme table (step 1, T6, fixed in T7)

Date: 2026-12-18. Branch `launcher-themes`. Companion of report 067 (section 5, risk 2; tasks T6 and T7).

## What was measured

The WCAG 2.x contrast ratio of the main label-on-ground pairs of every theme, computed from the compiled theme table
(`ext_components/cp0_lvgl/src/cp0_ui_theme.c`, dumped by `tests/test_ui_theme -v`): Dark's literal values, and for
Light, High contrast and Green terminal the 12 core tokens plus the derived fields of `CP0_UI_THEME_DERIVE`. No
screenshot was scanned: a pair is a role pairing the widgets use (header comments of `cp0_ui_theme.h`), not a measured
pixel. Anti-aliasing, the RGB565 panels and pairs this list does not name are not covered; the contact sheets (outside
the repository, `pkg-out-launcher-themes/sheets/`) are the visual check.

Floors: text 4.5:1 (WCAG AA), 7:1 for High contrast (AAA, the point of that theme); glyphs and marks (strip glyphs,
chevrons, focus ring, signal bars) 3:1 (non-text). A disabled label is reported with no floor (WCAG exempts it).
**LOW** marks a pair under its floor. `tests/test_ui_theme.c` (`test_pair_floors`) asserts the same floors on the
label-on-fill pairs and the pairs fixed in T7, for all four themes, with Dark's known-low pairs as named exceptions.

## Flagged pairs (after T7)

| Theme | Pair (fg on ground) | Use | Ratio | Floor |
|---|---|---|---|---|
| Dark | `placeholder` on `surface` | TextField placeholder | 2.97 | 4.5 |
| Dark | `text` on `accent_fill` | label on a pressed button (dialog, Esc, toolbar), move badge | 3.05 | 4.5 |
| Dark | `destructive` on `accent_fill` | destructive dialog button, pressed | 1.35 | 4.5 |
| Dark | `text_field` on `primary_pressed` | OSK Enter, pressed | 4.01 | 4.5 |
| Dark | `sudo_hint` on `sudo_bg` | sudo prompt hint | 4.39 | 4.5 |
| Dark | `signal_off` on `bg` | Wi-Fi bars off | 2.48 | 3.0 |

Light, High contrast and Green terminal have no pair under its floor. Dark is today's look and stays pixel-identical:
its flags are the spots report 067 risk 2 listed (two of them, the pressed destructive label and the OSK Enter label
pressed, are pairs this report did not list before T7). They are left for the owner to decide.

## What T7 changed (Light, High contrast, Green terminal only)

- **New derived field `accent_fill`**: the ground of a pressed button or key that carries a label (dialog buttons,
  page Esc, stock-app toolbar, switcher Home / Close all and the card close key, Settings > Strokes buttons and
  cells) and of the home move badge. It replaces `accent` in those eight places. Dark: `#2D9CDB`, the accent itself,
  so nothing changes there; the others: `MIX(accent, bg, 82)`, a deep accent shade in the dark themes and a pale one
  in Light, under which the existing labels (`text`, `destructive`, ...) read. Chosen over a label colour: the labels
  on these fills differ per site (`text`, `text_switcher`, `switcher_muted`, `destructive`, Strokes' mark colours,
  `text_field`), so one label field could not keep Dark identical. The roller switch, progress bars, focus rings,
  cursor and the hold bar keep the plain `accent` (no label on them).
- **`text` on `accent`** is no longer a pair: no label sits on a plain accent fill (the TextField selection uses
  `on_accent`).
- DERIVE rule percentages (named constants in `cp0_ui_theme.c`): `primary` 35 -> 72 and `primary_pressed` 15 -> 63
  (accent toward bg: the OSK Enter and dialog primary labels read on it; was 2.1-3.6 in High contrast and Green);
  `placeholder` 30 -> 10; `signal_off` 20 -> 60; `ok_button` 55 -> 75, pressed 40 -> 62; `warn_button` 50 -> 70,
  pressed 35 -> 58, dim 80 -> 88; `danger_button` 50 -> 65, pressed 35 -> 52, dim 80 -> 88; `on_accent`
  `MIX(bg, text, 6)` -> `surface`.
- Core tokens: Light `title` #9A6A00 -> #8F6200, `ok` #1E7A43 -> #17693A, `error` #C0262B -> #B01E24; High contrast
  `error` #FF5050 -> #FF9696 (the error family, destructive, sudo error, low battery countdown); Green terminal
  `text_muted` #1FA23F -> #22A843.

Notes:

- High contrast: the pressed fill is now a dark teal (#00292E) under white labels, the primary button #004047; the
  error red is lighter (#FF9696) to reach 7:1 on every ground, so the Shutdown button is a muted red (#6E4949).
- Green terminal: the primary button is a dark olive (#334716) with the green label; pressed buttons #212E0E.
- Light: primary is a pale blue (#B3CFE0) with the dark label, pressed buttons #CADCE6.
- Not in the table: the status strip's clock pill and battery glyph (strip renderer colours, T3): see the sheets. App
  icons on light tiles (report 067 risk 3): T9, below.

## T9: app icons on the Light tile (after the board check)

The board check found the Klondike, Vinyl and Home Assistant icons faint on Light's home tile (`surface_tile`
#FCFCFB). The icons are drawn for Dark's tile (ICON-PALETTE: one hue + ink #14181C or white), so white and pale parts
lose their edge on any light ground, and no single tile colour serves both the pale icons (white needs a ground at
most #959595 for 3:1) and the mid-luminance hues (the red / pink / blue bodies need one at most about #444444).

Change: a new derived field **`icon_plate`**, the ground drawn behind a home tile's icon (`native_ui.cpp`
`build_tile`: a rounded plate the size of the icon's box, radius a fifth of it, under the icon; none for a tile without
an icon). Rule: a theme whose tile is light (`CP0_THEME_IS_LIGHT`: 0.2 R + 0.7 G + 0.1 B above mid-grey) gets
`MIX(text, surface, 6)`; a theme with a dark tile gets `icon_plate = surface_tile`, which the launcher reads as "no
plate" (no object is created). Values: Dark #1E1E1E (= its tile, no plate: pixel-identical), Light **#1F1F1F**, High
contrast #1E1E1E and Green terminal #041405 (= their tiles, no plate). The tile ground, its border, the selection
border and the label colours are unchanged in all four themes. `test_icon_plate` (`tests/test_ui_theme.c`) checks the
rule, white on the plate within 5 % of white on Dark's tile, and the plate's edge >= 3:1 on the tile and the checked
tile.

Measured on the shipped icon set (the 20 `apps/*/icon.png` of the apps repository and the launcher's 11
`share/images/*_100.png`): the dominant colours of each icon (colour groups covering >= 10 % of its opaque pixels),
WCAG contrast against the ground under the icon. "Light parts" = dominant colours with a relative luminance above 0.4;
the ink #14181C is left out (an inner detail, as on Dark).

| Icon | dominant colours | Light tile #FCFCFB, before | Light plate #1F1F1F, after | Dark #1E1E1E |
|---|---|---|---|---|
| klondike-solitaire | #F4F1E4, #F1EEE1 | 1.10 | 14.25 | 14.42 |
| home-assistant | #E6EBF0 | 1.17 | 13.75 | 13.91 |
| vinyl | #DBD3BC, #1F7A72 | 1.44 / 1.44 | 11.13 / 3.22 | 11.26 / 3.25 |
| vhs | #DFD5AF | 1.42 | 11.29 | 11.42 |
| cassette | #DAC99C | 1.58 | 10.14 | 10.26 |
| markdown-notes | #CBF22C | 1.25 | 12.88 | 13.03 |
| serial-console | #FEC219 | 1.57 | 10.24 | 10.35 |
| rss-reader | #FEA11B | 1.97 | 8.13 | 8.23 |
| lanscan, wifi-survey | #33CC33, #3B9DFF | 1.82 | 5.85 | 5.92 |
| setting_100 (Settings) | #CBCBFF, #6666FE | 1.50 | 10.69 / 3.87 | 10.81 / 3.91 |
| math_100 (Calculator) | #FE0066, #32CB32, #00CBFE, #FECB00 | 1.47 | 7.71 / 4.27 | 7.80 / 4.32 |
| mine-field, system-monitor, net-walk, mmwave-radar, deck-atlas, quickctl_100 | a hue body + white details | 1.02 (white) | >= 16.3 (white), hue >= 4.30 | >= 16.5, hue >= 4.35 |

Worst light part: Light tile before 1.02 (white details), Light plate after **7.71** (Calculator), Dark 7.80. Every
dominant colour on the plate is within 1.2 % of its contrast on Dark's tile (the plate is one step from Dark's tile), so
the target (>= 3:1 for the light parts) holds for the whole set. High contrast (tile #1E1E1E) has Dark's numbers; Green
terminal (tile #041405) is higher for every icon (worst light part 8.87): neither has the problem, both stay unchanged.
Low numbers that exist on Dark too (the dark-grey bodies of the built-in CLI, Python, SSH and Rec icons, 1.3-2.0) are
icon designs for Dark and the same on the plate. The plate on the tile: 16.1:1 on #FCFCFB, 14.2:1 on the checked tile
#EEEEED.

## Tables per theme

Columns: the foreground role, the ground role, where the pair is used, both colours, the ratio.

### Dark (floor 4.5 for text, 3.0 for glyphs)

| fg role | ground role | use | fg | ground | ratio | flag |
|---|---|---|---|---|---|---|
| `text` | `bg` | labels on the page ground | #FFFFFF | #000000 | 21.00 |  |
| `title` | `bg` | page title | #F0B400 | #000000 | 11.23 |  |
| `text_muted` | `bg` | section headers, hints on the ground | #9A9A9A | #000000 | 7.46 |  |
| `value` | `bg` | list / roller value green | #00CC66 | #000000 | 9.83 |  |
| `text_note` | `bg` | Settings > Apps / Updates grey | #8A929B | #000000 | 6.67 |  |
| `accent` | `bg` | selected text, accent labels | #2D9CDB | #000000 | 6.89 |  |
| `ok` | `bg` | OK caption on the ground | #66CC88 | #000000 | 10.56 |  |
| `warn` | `bg` | warning on the ground | #F0B400 | #000000 | 11.23 |  |
| `error` | `bg` | error caption on the ground | #FF6666 | #000000 | 7.34 |  |
| `text` | `surface` | text on a card / dialog box / field | #FFFFFF | #1C1C1C | 17.04 |  |
| `text_muted` | `surface` | hint, field label on a surface | #9A9A9A | #1C1C1C | 6.06 |  |
| `text_body` | `surface` | dialog body | #E0E0E0 | #1C1C1C | 12.91 |  |
| `text_field` | `surface` | TextField text, OSK key label | #EEEEEE | #1C1C1C | 14.69 |  |
| `placeholder` | `surface` | TextField placeholder | #666666 | #1C1C1C | 2.97 | **LOW** |
| `ok` | `surface` | OK on a surface | #66CC88 | #1C1C1C | 8.57 |  |
| `warn` | `surface` | warning on a surface | #F0B400 | #1C1C1C | 9.12 |  |
| `error` | `surface` | error on a surface | #FF6666 | #1C1C1C | 5.96 |  |
| `destructive` | `surface` | dialog destructive label | #FF8A8E | #1C1C1C | 7.53 |  |
| `text` | `selection` | selected row label | #FFFFFF | #2B2B2B | 14.16 |  |
| `text_muted` | `selection` | muted value on the selected row | #9A9A9A | #2B2B2B | 5.03 |  |
| `value` | `selection` | value green on the selected row | #00CC66 | #2B2B2B | 6.63 |  |
| `text` | `accent_fill` | label on a pressed button (dialog, Esc, toolbar), move badge | #FFFFFF | #2D9CDB | 3.05 | **LOW** |
| `destructive` | `accent_fill` | destructive dialog button, pressed | #FF8A8E | #2D9CDB | 1.35 | **LOW** |
| `on_accent` | `accent` | TextField selected text | #101010 | #2D9CDB | 6.24 |  |
| `text` | `button` | toolbar key, dialog button, Esc | #FFFFFF | #2A2A2A | 14.35 |  |
| `destructive` | `button` | destructive dialog button | #FF8A8E | #2A2A2A | 6.34 |  |
| `text` | `primary` | dialog primary button | #FFFFFF | #1F5F8A | 6.86 |  |
| `text` | `primary_pressed` | the same, pressed | #FFFFFF | #2A7AB0 | 4.66 |  |
| `text_field` | `primary` | OSK Enter / locked key label | #EEEEEE | #1F5F8A | 5.91 |  |
| `text_field` | `primary_pressed` | OSK Enter, pressed | #EEEEEE | #2A7AB0 | 4.01 | **LOW** |
| `text_field` | `osk_key_pressed` | OSK key label, pressed | #EEEEEE | #3A3A3A | 9.80 |  |
| `text_field` | `osk_bg` | OSK label on its ground | #EEEEEE | #111111 | 16.28 |  |
| `on_inverted` | `inverted` | armed OSK modifier label | #111111 | #E8E8E8 | 15.41 |  |
| `text` | `bubble_bg` | selection bubble label | #FFFFFF | #2B2B2B | 14.16 |  |
| `text` | `toast_bg` | toast, loading overlay | #FFFFFF | #1F3A5F | 11.48 |  |
| `text` | `surface_tile` | home tile / switcher card label | #FFFFFF | #1E1E1E | 16.67 |  |
| `text_switcher` | `surface_tile` | switcher label | #F2F2F2 | #1E1E1E | 14.89 |  |
| `switcher_muted` | `surface_tile` | switcher secondary text | #9B9BA1 | #1E1E1E | 6.03 |  |
| `switcher_warn` | `surface_tile` | switcher amber | #E7A31A | #1E1E1E | 7.66 |  |
| `text` | `tile_pressed` | home tile, pressed | #FFFFFF | #33414D | 10.48 |  |
| `text` | `sudo_bg` | sudo prompt text | #FFFFFF | #1A1A2E | 17.06 |  |
| `sudo_accent` | `sudo_bg` | sudo prompt title | #4A9EFF | #1A1A2E | 6.19 |  |
| `sudo_hint` | `sudo_bg` | sudo prompt hint | #808090 | #1A1A2E | 4.39 | **LOW** |
| `sudo_error` | `sudo_bg` | sudo prompt error | #FF5555 | #1A1A2E | 5.43 |  |
| `text_help` | `help_bg` | terminal help overlay | #F0F6FC | #10151C | 16.83 |  |
| `text` | `osd_bg` | media OSD title | #FFFFFF | #20242C | 15.55 |  |
| `ok_button_text` | `ok_button` | Quick controls: radio On | #C8FFD8 | #1E6B47 | 5.77 |  |
| `text` | `warn_button` | Quick controls: Reboot | #FFFFFF | #8A5A12 | 5.91 |  |
| `text` | `danger_button` | Quick controls: Shutdown | #FFFFFF | #8E2B2B | 8.30 |  |
| `text_off` | `button` | Quick controls: Off label | #B0B0B0 | #2A2A2A | 6.62 |  |
| `text_disabled` | `button_unavailable` | Quick controls: unavailable (disabled) | #707070 | #181818 | 3.59 | (disabled, no floor) |
| `alert_text` | `alert_bg` | low battery countdown | #FF4444 | #160000 | 5.96 |  |
| `alert_reminder` | `alert_reminder_bg` | low battery reminder | #FFAA00 | #171717 | 9.39 |  |
| `strip_glyph` | `bg` | status strip glyphs | #FFFFFF | #000000 | 21.00 |  |
| `chevron` | `bg` | roller chevron | #FF6A3D | #000000 | 7.38 |  |
| `text_muted` | `selection` | list chevron on the selected row | #9A9A9A | #2B2B2B | 5.03 |  |
| `accent` | `surface` | focus ring on a surface | #2D9CDB | #1C1C1C | 5.59 |  |
| `signal_off` | `bg` | Wi-Fi bars off | #4D4D4D | #000000 | 2.48 | **LOW** |

### Light (floor 4.5 for text, 3.0 for glyphs)

| fg role | ground role | use | fg | ground | ratio | flag |
|---|---|---|---|---|---|---|
| `text` | `bg` | labels on the page ground | #111111 | #F4F4F2 | 17.15 |  |
| `title` | `bg` | page title | #8F6200 | #F4F4F2 | 4.87 |  |
| `text_muted` | `bg` | section headers, hints on the ground | #5A5A5A | #F4F4F2 | 6.26 |  |
| `value` | `bg` | list / roller value green | #17693A | #F4F4F2 | 6.12 |  |
| `text_note` | `bg` | Settings > Apps / Updates grey | #525C63 | #F4F4F2 | 6.21 |  |
| `accent` | `bg` | selected text, accent labels | #0B6FB0 | #F4F4F2 | 4.87 |  |
| `ok` | `bg` | OK caption on the ground | #17693A | #F4F4F2 | 6.12 |  |
| `warn` | `bg` | warning on the ground | #9A6200 | #F4F4F2 | 4.63 |  |
| `error` | `bg` | error caption on the ground | #B01E24 | #F4F4F2 | 6.24 |  |
| `text` | `surface` | text on a card / dialog box / field | #111111 | #FFFFFF | 18.88 |  |
| `text_muted` | `surface` | hint, field label on a surface | #5A5A5A | #FFFFFF | 6.90 |  |
| `text_body` | `surface` | dialog body | #272727 | #FFFFFF | 14.94 |  |
| `text_field` | `surface` | TextField text, OSK key label | #1C1C1C | #FFFFFF | 17.04 |  |
| `placeholder` | `surface` | TextField placeholder | #696969 | #FFFFFF | 5.49 |  |
| `ok` | `surface` | OK on a surface | #17693A | #FFFFFF | 6.73 |  |
| `warn` | `surface` | warning on a surface | #9A6200 | #FFFFFF | 5.10 |  |
| `error` | `surface` | error on a surface | #B01E24 | #FFFFFF | 6.87 |  |
| `destructive` | `surface` | dialog destructive label | #B01E24 | #FFFFFF | 6.87 |  |
| `text` | `selection` | selected row label | #111111 | #DADADA | 13.51 |  |
| `text_muted` | `selection` | muted value on the selected row | #5A5A5A | #DADADA | 4.93 |  |
| `value` | `selection` | value green on the selected row | #17693A | #DADADA | 4.82 |  |
| `text` | `accent_fill` | label on a pressed button (dialog, Esc, toolbar), move badge | #111111 | #CADCE6 | 13.39 |  |
| `destructive` | `accent_fill` | destructive dialog button, pressed | #B01E24 | #CADCE6 | 4.87 |  |
| `on_accent` | `accent` | TextField selected text | #FFFFFF | #0B6FB0 | 5.36 |  |
| `text` | `button` | toolbar key, dialog button, Esc | #111111 | #E4E4E0 | 14.81 |  |
| `destructive` | `button` | destructive dialog button | #B01E24 | #E4E4E0 | 5.39 |  |
| `text` | `primary` | dialog primary button | #111111 | #B3CFE0 | 11.62 |  |
| `text` | `primary_pressed` | the same, pressed | #111111 | #9EC3DA | 10.14 |  |
| `text_field` | `primary` | OSK Enter / locked key label | #1C1C1C | #B3CFE0 | 10.48 |  |
| `text_field` | `primary_pressed` | OSK Enter, pressed | #1C1C1C | #9EC3DA | 9.15 |  |
| `text_field` | `osk_key_pressed` | OSK key label, pressed | #1C1C1C | #E2E2E2 | 13.16 |  |
| `text_field` | `osk_bg` | OSK label on its ground | #1C1C1C | #FBFBFA | 16.46 |  |
| `on_inverted` | `inverted` | armed OSK modifier label | #E4E4E2 | #252525 | 12.04 |  |
| `text` | `bubble_bg` | selection bubble label | #111111 | #DADADA | 13.51 |  |
| `text` | `toast_bg` | toast, loading overlay | #111111 | #C2DBEB | 13.15 |  |
| `text` | `surface_tile` | home tile / switcher card label | #111111 | #FCFCFB | 18.39 |  |
| `text_switcher` | `surface_tile` | switcher label | #171717 | #FCFCFB | 17.46 |  |
| `switcher_muted` | `surface_tile` | switcher secondary text | #585B5D | #FCFCFB | 6.66 |  |
| `switcher_warn` | `surface_tile` | switcher amber | #9A6200 | #FCFCFB | 4.96 |  |
| `text` | `tile_pressed` | home tile, pressed | #111111 | #CEE2EF | 14.16 |  |
| `text` | `sudo_bg` | sudo prompt text | #111111 | #E2EEF6 | 16.00 |  |
| `sudo_accent` | `sudo_bg` | sudo prompt title | #0C649D | #E2EEF6 | 5.35 |  |
| `sudo_hint` | `sudo_bg` | sudo prompt hint | #515D64 | #E2EEF6 | 5.74 |  |
| `sudo_error` | `sudo_bg` | sudo prompt error | #B01E24 | #E2EEF6 | 5.82 |  |
| `text_help` | `help_bg` | terminal help overlay | #111619 | #F0F6FA | 16.72 |  |
| `text` | `osd_bg` | media OSD title | #111111 | #E7F1F7 | 16.48 |  |
| `ok_button_text` | `ok_button` | Quick controls: radio On | #13271B | #B1C5B7 | 8.65 |  |
| `text` | `warn_button` | Quick controls: Reboot | #111111 | #CEBD9D | 10.24 |  |
| `text` | `danger_button` | Quick controls: Shutdown | #111111 | #D29F9E | 8.27 |  |
| `text_off` | `button` | Quick controls: Off label | #4B4B4B | #E4E4E0 | 6.84 |  |
| `text_disabled` | `button_unavailable` | Quick controls: unavailable (disabled) | #90908F | #EBEBE8 | 2.68 | (disabled, no floor) |
| `alert_text` | `alert_bg` | low battery countdown | #B01E24 | #EDDFDD | 5.30 |  |
| `alert_reminder` | `alert_reminder_bg` | low battery reminder | #9A6200 | #FDFDFC | 5.01 |  |
| `strip_glyph` | `bg` | status strip glyphs | #111111 | #F4F4F2 | 17.15 |  |
| `chevron` | `bg` | roller chevron | #A54012 | #F4F4F2 | 5.71 |  |
| `text_muted` | `selection` | list chevron on the selected row | #5A5A5A | #DADADA | 4.93 |  |
| `accent` | `surface` | focus ring on a surface | #0B6FB0 | #FFFFFF | 5.36 |  |
| `signal_off` | `bg` | Wi-Fi bars off | #868684 | #F4F4F2 | 3.31 |  |

### High contrast (floor 7.0 for text, 3.0 for glyphs)

| fg role | ground role | use | fg | ground | ratio | flag |
|---|---|---|---|---|---|---|
| `text` | `bg` | labels on the page ground | #FFFFFF | #000000 | 21.00 |  |
| `title` | `bg` | page title | #FFD000 | #000000 | 14.27 |  |
| `text_muted` | `bg` | section headers, hints on the ground | #D0D0D0 | #000000 | 13.62 |  |
| `value` | `bg` | list / roller value green | #00FF66 | #000000 | 15.50 |  |
| `text_note` | `bg` | Settings > Apps / Updates grey | #BBD2D5 | #000000 | 13.29 |  |
| `accent` | `bg` | selected text, accent labels | #00E5FF | #000000 | 13.65 |  |
| `ok` | `bg` | OK caption on the ground | #00FF66 | #000000 | 15.50 |  |
| `warn` | `bg` | warning on the ground | #FFD000 | #000000 | 14.27 |  |
| `error` | `bg` | error caption on the ground | #FF9696 | #000000 | 10.05 |  |
| `text` | `surface` | text on a card / dialog box / field | #FFFFFF | #101010 | 19.03 |  |
| `text_muted` | `surface` | hint, field label on a surface | #D0D0D0 | #101010 | 12.34 |  |
| `text_body` | `surface` | dialog body | #F1F1F1 | #101010 | 16.85 |  |
| `text_field` | `surface` | TextField text, OSK key label | #F8F8F8 | #101010 | 17.92 |  |
| `placeholder` | `surface` | TextField placeholder | #BBBBBB | #101010 | 9.91 |  |
| `ok` | `surface` | OK on a surface | #00FF66 | #101010 | 14.04 |  |
| `warn` | `surface` | warning on a surface | #FFD000 | #101010 | 12.93 |  |
| `error` | `surface` | error on a surface | #FF9696 | #101010 | 9.11 |  |
| `destructive` | `surface` | dialog destructive label | #FF9696 | #101010 | 9.11 |  |
| `text` | `selection` | selected row label | #FFFFFF | #303030 | 13.20 |  |
| `text_muted` | `selection` | muted value on the selected row | #D0D0D0 | #303030 | 8.56 |  |
| `value` | `selection` | value green on the selected row | #00FF66 | #303030 | 9.74 |  |
| `text` | `accent_fill` | label on a pressed button (dialog, Esc, toolbar), move badge | #FFFFFF | #00292E | 15.48 |  |
| `destructive` | `accent_fill` | destructive dialog button, pressed | #FF9696 | #00292E | 7.41 |  |
| `on_accent` | `accent` | TextField selected text | #101010 | #00E5FF | 12.37 |  |
| `text` | `button` | toolbar key, dialog button, Esc | #FFFFFF | #202020 | 16.29 |  |
| `destructive` | `button` | destructive dialog button | #FF9696 | #202020 | 7.80 |  |
| `text` | `primary` | dialog primary button | #FFFFFF | #004047 | 11.51 |  |
| `text` | `primary_pressed` | the same, pressed | #FFFFFF | #00555E | 8.53 |  |
| `text_field` | `primary` | OSK Enter / locked key label | #F8F8F8 | #004047 | 10.84 |  |
| `text_field` | `primary_pressed` | OSK Enter, pressed | #F8F8F8 | #00555E | 8.03 |  |
| `text_field` | `osk_key_pressed` | OSK key label, pressed | #F8F8F8 | #2D2D2D | 12.97 |  |
| `text_field` | `osk_bg` | OSK label on its ground | #F8F8F8 | #0A0A0A | 18.64 |  |
| `on_inverted` | `inverted` | armed OSK modifier label | #121212 | #E8E8E8 | 15.29 |  |
| `text` | `bubble_bg` | selection bubble label | #FFFFFF | #303030 | 13.20 |  |
| `text` | `toast_bg` | toast, loading overlay | #FFFFFF | #0C454C | 10.65 |  |
| `text` | `surface_tile` | home tile / switcher card label | #FFFFFF | #1E1E1E | 16.67 |  |
| `text_switcher` | `surface_tile` | switcher label | #FBFBFB | #1E1E1E | 16.11 |  |
| `switcher_muted` | `surface_tile` | switcher secondary text | #CAD1D1 | #1E1E1E | 10.76 |  |
| `switcher_warn` | `surface_tile` | switcher amber | #FFD000 | #1E1E1E | 11.33 |  |
| `text` | `tile_pressed` | home tile, pressed | #FFFFFF | #0D3B40 | 12.23 |  |
| `text` | `sudo_bg` | sudo prompt text | #FFFFFF | #0E2A2D | 15.13 |  |
| `sudo_accent` | `sudo_bg` | sudo prompt title | #1FE8FF | #0E2A2D | 10.12 |  |
| `sudo_hint` | `sudo_bg` | sudo prompt hint | #B7D3D6 | #0E2A2D | 9.59 |  |
| `sudo_error` | `sudo_bg` | sudo prompt error | #FF9696 | #0E2A2D | 7.25 |  |
| `text_help` | `help_bg` | terminal help overlay | #F2FEFF | #0F1D1E | 16.79 |  |
| `text` | `osd_bg` | media OSD title | #FFFFFF | #0E2528 | 15.98 |  |
| `ok_button_text` | `ok_button` | Quick controls: radio On | #BFFFD9 | #185832 | 7.47 |  |
| `text` | `warn_button` | Quick controls: Reboot | #FFFFFF | #635516 | 7.39 |  |
| `text` | `danger_button` | Quick controls: Shutdown | #FFFFFF | #6E4949 | 7.74 |  |
| `text_off` | `button` | Quick controls: Off label | #D9D9D9 | #202020 | 11.54 |  |
| `text_disabled` | `button_unavailable` | Quick controls: unavailable (disabled) | #878787 | #121212 | 5.21 | (disabled, no floor) |
| `alert_text` | `alert_bg` | low battery countdown | #FF9696 | #1A0F0F | 8.98 |  |
| `alert_reminder` | `alert_reminder_bg` | low battery reminder | #FFD000 | #0D0D0D | 13.21 |  |
| `strip_glyph` | `bg` | status strip glyphs | #FFFFFF | #000000 | 21.00 |  |
| `chevron` | `bg` | roller chevron | #FFB34B | #000000 | 11.80 |  |
| `text_muted` | `selection` | list chevron on the selected row | #D0D0D0 | #303030 | 8.56 |  |
| `accent` | `surface` | focus ring on a surface | #00E5FF | #101010 | 12.37 |  |
| `signal_off` | `bg` | Wi-Fi bars off | #E3E3E3 | #000000 | 16.36 |  |

### Green terminal (floor 4.5 for text, 3.0 for glyphs)

| fg role | ground role | use | fg | ground | ratio | flag |
|---|---|---|---|---|---|---|
| `text` | `bg` | labels on the page ground | #33FF66 | #000000 | 15.64 |  |
| `title` | `bg` | page title | #66FF99 | #000000 | 16.33 |  |
| `text_muted` | `bg` | section headers, hints on the ground | #22A843 | #000000 | 6.75 |  |
| `value` | `bg` | list / roller value green | #66FF99 | #000000 | 16.33 |  |
| `text_note` | `bg` | Settings > Apps / Updates grey | #31B144 | #000000 | 7.50 |  |
| `accent` | `bg` | selected text, accent labels | #B6FF4D | #000000 | 17.40 |  |
| `ok` | `bg` | OK caption on the ground | #66FF99 | #000000 | 16.33 |  |
| `warn` | `bg` | warning on the ground | #FFB000 | #000000 | 11.46 |  |
| `error` | `bg` | error caption on the ground | #FF5A4D | #000000 | 6.82 |  |
| `text` | `surface` | text on a card / dialog box / field | #33FF66 | #031003 | 14.49 |  |
| `text_muted` | `surface` | hint, field label on a surface | #22A843 | #031003 | 6.25 |  |
| `text_body` | `surface` | dialog body | #2EE55C | #031003 | 11.56 |  |
| `text_field` | `surface` | TextField text, OSK key label | #30F261 | #031003 | 12.97 |  |
| `placeholder` | `surface` | TextField placeholder | #1F973C | #031003 | 5.14 |  |
| `ok` | `surface` | OK on a surface | #66FF99 | #031003 | 15.13 |  |
| `warn` | `surface` | warning on a surface | #FFB000 | #031003 | 10.62 |  |
| `error` | `surface` | error on a surface | #FF5A4D | #031003 | 6.32 |  |
| `destructive` | `surface` | dialog destructive label | #FF5A4D | #031003 | 6.32 |  |
| `text` | `selection` | selected row label | #33FF66 | #0B2E12 | 11.06 |  |
| `text_muted` | `selection` | muted value on the selected row | #22A843 | #0B2E12 | 4.77 |  |
| `value` | `selection` | value green on the selected row | #66FF99 | #0B2E12 | 11.55 |  |
| `text` | `accent_fill` | label on a pressed button (dialog, Esc, toolbar), move badge | #33FF66 | #212E0E | 10.70 |  |
| `destructive` | `accent_fill` | destructive dialog button, pressed | #FF5A4D | #212E0E | 4.67 |  |
| `on_accent` | `accent` | TextField selected text | #031003 | #B6FF4D | 16.12 |  |
| `text` | `button` | toolbar key, dialog button, Esc | #33FF66 | #0A200E | 12.76 |  |
| `destructive` | `button` | destructive dialog button | #FF5A4D | #0A200E | 5.56 |  |
| `text` | `primary` | dialog primary button | #33FF66 | #334716 | 7.61 |  |
| `text` | `primary_pressed` | the same, pressed | #33FF66 | #435E1C | 5.47 |  |
| `text_field` | `primary` | OSK Enter / locked key label | #30F261 | #334716 | 6.82 |  |
| `text_field` | `primary_pressed` | OSK Enter, pressed | #30F261 | #435E1C | 4.90 |  |
| `text_field` | `osk_key_pressed` | OSK key label, pressed | #30F261 | #092D0F | 10.04 |  |
| `text_field` | `osk_bg` | OSK label on its ground | #30F261 | #020A02 | 13.37 |  |
| `on_inverted` | `inverted` | armed OSK modifier label | #041207 | #2EE85D | 11.71 |  |
| `text` | `bubble_bg` | selection bubble label | #33FF66 | #0B2E12 | 11.06 |  |
| `text` | `toast_bg` | toast, loading overlay | #33FF66 | #304C16 | 7.20 |  |
| `text` | `surface_tile` | home tile / switcher card label | #33FF66 | #041405 | 14.12 |  |
| `text_switcher` | `surface_tile` | switcher label | #32F863 | #041405 | 13.31 |  |
| `switcher_muted` | `surface_tile` | switcher secondary text | #26AB43 | #041405 | 6.31 |  |
| `switcher_warn` | `surface_tile` | switcher amber | #FFB000 | #041405 | 10.35 |  |
| `text` | `tile_pressed` | home tile, pressed | #33FF66 | #274012 | 8.55 |  |
| `text` | `sudo_bg` | sudo prompt text | #33FF66 | #182D0C | 11.02 |  |
| `sudo_accent` | `sudo_bg` | sudo prompt title | #A6FF50 | #182D0C | 12.01 |  |
| `sudo_hint` | `sudo_bg` | sudo prompt hint | #34B244 | #182D0C | 5.35 |  |
| `sudo_error` | `sudo_bg` | sudo prompt error | #FF5A4D | #182D0C | 4.81 |  |
| `text_help` | `help_bg` | terminal help overlay | #3AFF65 | #0E1E07 | 12.98 |  |
| `text` | `osd_bg` | media OSD title | #33FF66 | #15280A | 11.67 |  |
| `ok_button_text` | `ok_button` | Quick controls: radio On | #40FF73 | #215831 | 6.30 |  |
| `text` | `warn_button` | Quick controls: Reboot | #33FF66 | #544B0A | 6.55 |  |
| `text` | `danger_button` | Quick controls: Shutdown | #33FF66 | #603424 | 7.76 |  |
| `text_off` | `button` | Quick controls: Off label | #25B94A | #0A200E | 6.62 |  |
| `text_disabled` | `button_unavailable` | Quick controls: unavailable (disabled) | #166D2C | #061208 | 2.97 | (disabled, no floor) |
| `alert_text` | `alert_bg` | low battery countdown | #FF5A4D | #1A0908 | 6.28 |  |
| `alert_reminder` | `alert_reminder_bg` | low battery reminder | #FFB000 | #020D02 | 10.80 |  |
| `strip_glyph` | `bg` | status strip glyphs | #33FF66 | #000000 | 15.64 |  |
| `chevron` | `bg` | roller chevron | #FF8527 | #000000 | 8.64 |  |
| `text_muted` | `selection` | list chevron on the selected row | #22A843 | #0B2E12 | 4.77 |  |
| `accent` | `surface` | focus ring on a surface | #B6FF4D | #031003 | 16.12 |  |
| `signal_off` | `bg` | Wi-Fi bars off | #1A8934 | #000000 | 4.67 |  |
