# 067: Launcher themes, step 1 (colour themes in the launcher only): study

Date: 2026-12-18. Status: read-only study; nothing built, no board used. Scope: the launcher (`projects/APPLaunch`) and
the shared widgets (`ext_components/cp0_lvgl`). Apps are out of scope (step 2) and appear only where they constrain step 1.

**Source measured: launcher `github/main` 9f25fcd4** (`git ls-remote github refs/heads/main` returned the same commit on
2026-12-18), unpacked with `git archive 9f25fcd4 ... | tar -x` into a scratch folder. The local checkout
`C:\CLAUDE\zero7\launcher` is on `main` 46f6c7f4 (#176), **46 commits behind**; on it the same count gives 453 matches in
58 files instead of 487 in 59. The difference is Quick controls (`ui_app_quickctl.cpp`, 28), the TextField selection and
bubble (`cp0_ui_text_field.cpp`, +5) and one caption hint (`cp0_ui_page.cpp`, +1). Apps repo: its working tree
(`apps/_common/LAUNCHER_REF` a19b03ee).

Marks: **[F]** read in the source or measured with the command given; **[I]** inferred, not checked; **[U]** unknown.
Owner decisions are listed in section 7; nothing in this report is an owner rule.

---

## 0. Summary

1. 487 colour matches in 59 files; 22 are not UI colours (Unicode limits, a test pattern, a doc comment), leaving
   **465 in 52 files** [F]. Only **206** of them draw on the native screens our boards show (104 launcher shell, 102
   `cp0_lvgl` shared widgets). 195 are in the compat-only legacy path (SDL simulator / upstream Settings and carousel),
   63 in the built-in page apps (Calculator, SSH, terminal), 1 in the map widget (apps only) [F].
2. **No shared `lv_style_t` exists (0 uses)**. Every colour is set once, at object creation, by 352
   `lv_obj_set_style_*color()` calls (200 of them in the board-visible files), from inline literals, 95 file-local
   `constexpr` constants in 18 files, 38 public `CP0_*_RGB` macros in 4 headers, and 6 `#define`s of the status strip's C
   renderer [F].
3. The 206 board-visible literals hold **92 distinct values**. A palette of **12 tokens** (section 1.5) matches 84 of
   them exactly, 75 are shades of a token (a pixel change if normalised), 47 fit no token (11 writing zone, 11 Quick
   controls state colours, 5 legacy top bar, 20 others) [F].
4. Least invasive home for the theme: one plain C header in `cp0_lvgl` (`cp0_ui_theme.h`, the layout service's pattern:
   `cp0_ui_metrics_get()`), with a **dark palette equal to today's exact values** so the 315 golden PNGs of the render
   harness stay pixel-identical and gate the refactor [I].
5. **Runtime switching is feasible but not free**: the home screen, the stock-app toolbar, five lazily built
   overlays (top and system layer), the status strip canvases and the open Settings screen keep the colours they were built with
   [F]. Cheapest reliable path: read the theme at start, restart on change (PDA mode precedent: confirm dialog, exit
   status 76) [F precedent, I fit]. Live switching is about +0.5 session. Owner decision (Q3).
6. Persistence: config key (e.g. `theme`, int) in `~/.config/cardputerzero/config.json` through `cp0_signal_config_api`
   (`SetManyAndSave`, store limit 64 keys) [F]. The page is a native Choice page like Settings > System > SSH indicator
   (66 + 48 lines) plus a model with a unit test [F template].
7. The status strip is a C renderer with 6 `#define` colours drawn on a transparent canvas: its **white battery and SSH
   glyphs vanish on a light ground** [F/I]. 18 apps draw their own compiled copy and viz1090 vendors the C file, so step
   1 changes the launcher's strip only [F].
8. `status.state` is written by the launcher's `status_feed` thread through `cp0_status_state_format()`; step 2 adds a
   key there (before `bt_audio_dev`, which must stay last) [F].
9. Step 1 breakdown: 8 tasks, about **2.5 builder sessions plus an owner review of contact sheets** (section 6) [I].

---

## 1. Colour inventory

### 1.1 Method and commands

All counts from the unpacked 9f25fcd4 tree, at its root:

```sh
# every 6-digit hex literal, lv_color_white()/black(), lv_palette_main(): 487 matches, 59 files
rg -o -e '0x[0-9A-Fa-f]{6}[uU]?\b' -e 'lv_color_(white|black)\(\)' -e 'lv_palette_main\(' \
   projects/APPLaunch/main projects/APPLaunch/pizero2w ext_components/cp0_lvgl/src ext_components/cp0_lvgl/include \
   -g '*.{c,cpp,h,hpp}' | wc -l            # 487 (add -l ... | wc -l: 59 files)
rg -c 'lv_obj_set_style_\w*color\(|lv_style_set_\w*color\(' projects/APPLaunch/main/ui ext_components/cp0_lvgl/src \
   ext_components/cp0_lvgl/include -g '*.{c,cpp,h,hpp}'            # 352 calls in total
rg -c 'lv_style_t\b|lv_style_init\(|lv_obj_add_style\(' (same paths)   # 0
rg -c 'constexpr (uint32_t|int) k\w*\s*=\s*0x[0-9A-Fa-f]{6}' projects/APPLaunch/main/ui ext_components/cp0_lvgl/src   # 95 in 18 files
rg -c '#define\s+CP0_\w+_RGB\b' ext_components/cp0_lvgl/include       # 38 (list 14, zone 12, osk 10, roller 2)
rg -c 'recolor' (same paths)                                          # 0: no image is tinted
```

`lv_color_hex3`, `lv_color_make`, `LV_COLOR_MAKE`, `lv_color_mix`, `lv_color_lighten/darken`: 0 uses. No colour is
written as a short hex or decimal [F].

Every match was then put in a file scope and a role by a script (rules on the style property, the constant's name and the
value, with per-line overrides; the per-line list was reviewed by hand for the board-visible files). Scopes:

| Scope | What | How I decided |
|---|---|---|
| shell | launcher code our boards draw | the native path: `native_ui::enabled()` = `cp0_display_available()` (`native_ui.cpp:1138`) selects the native home, the native Settings host (`settings_native_mode.cpp`) and the clock screensaver (`ui_screensaver.cpp:557`). Quick controls (`page_app/ui_app_quickctl.cpp`) is counted here: a built-in tile with the shared `Page` header, launcher UI, not an app |
| shared | `cp0_lvgl` widgets: drawn by the launcher **and compiled into every app** at its pin | `ext_components/cp0_lvgl` |
| apps-only | `cp0_lvgl` code the launcher does not build | the map widget (`CONFIG_CP0_LVGL_MAP`, off in the launcher) |
| page app | built-in pages that are apps in all but packaging | Calculator, SSH (native form and legacy view), the terminal (`ui_app_st*`) |
| compat | legacy screens drawn only where `native_ui::enabled()` is false (SDL simulator, upstream hardware) | legacy roller Settings (`settings_page`'s legacy pages, `lvgl_components.hpp`, `settings_menu_roller.hpp`, `settings_submenu_page`, `settings_wifi/bluetooth/rtc/system/static_info/battery_info/...`), the carousel home (`ui_launch_page*`), the wallpaper lock screen (`ui_screensaver.cpp`). The native Settings pages include only the legacy pages' *models*, and a legacy value page under the native host is built "logic only" on a hidden binding host (`settings_choice_binding.hpp`) [F] |
| excluded | not a UI colour | `terminal_unicode.cpp` (2), `cp0_keyboard_text.c` (2), `strokes_table.c` (1): 0x10FFFF; `cp0_map_http.c` (1): an HTTP constant; `pizero2w/vfb/fbtest.c` (12) and `test_vfb_file.c` (3): a framebuffer test tool and its test; `ui_app_page.hpp` (1): a doc comment |

Roles: the brief's list plus two that are frequent and fit none of it: **border** (borders, tracks, separators,
scrollbars) and **ok** (green success / "on" / value). "icon" = status-glyph and indicator colours (Wi-Fi bars, Bluetooth
glyph, battery, clock pill, resident dot): there is no image tinting anywhere. "grey" = grey/secondary text.

### 1.2 Totals per scope and role

| Scope | bg | panel | border | text | grey | accent | sel | button | ok | warn | error | icon | other | Total |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| shell (16 files) | 5 | 10 | 7 | 15 | 10 | 4 | 9 | 13 | 4 | 9 | 13 | 2 | 3 | **104** |
| shared (14 files) | 6 | 7 | 7 | 14 | 7 | 6 | 9 | 11 | 5 | 2 | 6 | 20 | 2 | **102** |
| apps-only (1) | | | | | | | | | | | | | 1 | 1 |
| page app (5) | 2 | 4 | 2 | 12 | 7 | 3 | 5 | 5 | 3 | 0 | 3 | 0 | 17 | 63 |
| compat (16) | 17 | 15 | 12 | 34 | 30 | 20 | 18 | 5 | 9 | 22 | 12 | 0 | 1 | 195 |
| **all (52 files)** | 30 | 36 | 28 | 75 | 54 | 33 | 41 | 34 | 21 | 33 | 34 | 22 | 24 | **465** |

Board-visible (shell + shared) = **206** literals, **92 distinct values**; all scopes: 139 distinct values [F].
Colour setter calls per scope: shell 100, shared 100, compat 112, page app 39, a doc comment 1 (352) [F].

### 1.3 Per file and role

| File | Scope | bg | panel | border | text | grey | accent | sel | button | ok | warn | error | icon | other | Total |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `main/ui/page_app/ui_app_quickctl.cpp` | shell | 1 |  |  | 1 | 5 |  | 1 | 8 | 4 | 4 | 4 |  |  | 28 |
| `main/ui/multitask/switcher_view.cpp` | shell | 1 | 1 | 1 | 1 | 1 |  | 3 | 2 |  | 1 | 1 | 1 |  | 13 |
| `main/ui/native_ui.cpp` | shell | 1 | 1 | 1 | 4 |  |  | 3 | 1 |  |  |  | 1 |  | 12 |
| `main/ui/ui_low_battery.cpp` | shell |  | 1 |  | 2 |  |  |  |  |  | 2 | 7 |  |  | 12 |
| `main/ui/settings/settings_strokes_page.cpp` | shell |  | 1 | 1 |  |  |  | 2 | 1 |  |  |  |  | 1 | 6 |
| `main/ui/settings/settings_wait_box.cpp` | shell |  | 1 | 2 | 1 | 1 | 1 |  |  |  |  |  |  |  | 6 |
| `main/ui/launcher_media_osd.cpp` | shell |  | 1 | 1 | 1 |  | 1 |  | 1 |  |  |  |  |  | 5 |
| `main/ui/settings/settings_native_updates_page.cpp` | shell |  |  | 1 |  | 1 | 1 |  |  |  | 1 |  |  |  | 4 |
| `main/ui/ui_loading.cpp` | shell |  | 1 |  | 1 |  | 1 |  |  |  |  |  |  |  | 3 |
| `main/ui/native_screensaver.cpp` | shell | 1 |  |  | 1 | 1 |  |  |  |  |  |  |  |  | 3 |
| `main/ui/settings/settings_native_apps_page.cpp` | shell |  |  |  |  | 1 |  |  |  |  | 1 | 1 |  |  | 3 |
| `main/ui/python_terminal_help.cpp` | shell |  | 1 |  | 1 |  |  |  |  |  |  |  |  |  | 2 |
| `main/ui/launcher_ui_runtime.cpp` | shell |  |  |  |  |  |  |  |  |  |  |  |  | 2 | 2 |
| `main/ui/launcher_toast.cpp` | shell |  | 1 |  | 1 |  |  |  |  |  |  |  |  |  | 2 |
| `main/ui/cli_terminal_help.cpp` | shell |  | 1 |  | 1 |  |  |  |  |  |  |  |  |  | 2 |
| `main/ui/settings/settings_page.cpp` | shell | 1 |  |  |  |  |  |  |  |  |  |  |  |  | 1 |
| `cp0_lvgl/src/ui_app_page.cpp` | shared | 2 |  |  | 1 |  | 1 |  |  |  |  |  | 11 |  | 15 |
| `cp0_lvgl/include/cp0_zone.h` | shared |  | 3 | 1 | 1 | 1 |  | 2 | 2 |  |  | 1 |  | 1 | 12 |
| `cp0_lvgl/src/cp0_ui_text_field.cpp` | shared |  | 2 | 2 | 2 | 2 |  | 2 | 1 |  |  |  |  |  | 11 |
| `cp0_lvgl/include/cp0_ui_osk.h` | shared |  | 1 | 1 | 2 |  |  | 1 | 5 |  |  |  |  |  | 10 |
| `cp0_lvgl/src/cp0_ui_page.cpp` | shared | 1 |  |  | 1 | 1 | 1 | 1 | 1 | 1 | 1 | 1 |  |  | 9 |
| `cp0_lvgl/src/cp0_ui_dialog_widget.cpp` | shared | 1 |  |  | 3 |  |  | 1 | 1 | 1 |  | 2 |  |  | 9 |
| `cp0_lvgl/include/cp0_ui_list.h` | shared |  |  | 1 | 1 | 1 | 1 |  |  | 2 | 1 | 1 |  |  | 8 |
| `cp0_lvgl/src/cp0_ui_roller_widget.cpp` | shared |  |  | 1 | 1 | 1 |  | 1 | 1 | 1 |  |  | 2 |  | 8 |
| `cp0_lvgl/src/cp0/cp0_statusbar.c` | shared | 1 |  |  |  |  |  |  |  |  |  |  | 7 |  | 8 |
| `cp0_lvgl/src/cp0_sudo_async.cpp` | shared |  | 1 |  | 1 | 1 | 2 |  |  |  |  | 1 |  |  | 6 |
| `cp0_lvgl/include/cp0_ui_roller.h` | shared |  |  |  |  |  |  | 1 |  |  |  |  |  | 1 | 2 |
| `cp0_lvgl/src/cp0_ui_info_widget.cpp` | shared |  |  | 1 | 1 |  |  |  |  |  |  |  |  |  | 2 |
| `cp0_lvgl/src/cp0_zone_ui.cpp` | shared | 1 |  |  |  |  |  |  |  |  |  |  |  |  | 1 |
| `cp0_lvgl/src/cp0_ui_status_strip_widget.cpp` | shared |  |  |  |  |  | 1 |  |  |  |  |  |  |  | 1 |
| `cp0_lvgl/src/map/cp0_map_widget.c` | apps-only |  |  |  |  |  |  |  |  |  |  |  |  | 1 | 1 |
| `main/ui/page_app/ui_app_ssh_view.cpp` | page app |  | 4 |  | 7 | 3 | 2 | 3 |  | 2 |  | 1 |  |  | 22 |
| `main/ui/page_app/ui_app_st.cpp` | page app |  |  |  |  |  |  |  |  |  |  |  |  | 16 | 16 |
| `main/ui/page_app/ui_app_calculator.cpp` | page app | 1 |  |  | 3 | 1 | 1 |  | 4 |  |  | 1 |  | 1 | 12 |
| `main/ui/page_app/ui_app_ssh_native.cpp` | page app | 1 |  |  | 1 |  |  | 2 | 1 | 1 |  | 1 |  |  | 7 |
| `main/ui/page_app/ui_app_st_renderer.cpp` | page app |  |  | 2 | 1 | 3 |  |  |  |  |  |  |  |  | 6 |
| `main/ui/settings/settings_bluetooth_page.cpp` | compat | 5 | 5 |  | 9 | 8 | 9 | 6 |  |  | 7 | 1 |  |  | 50 |
| `main/ui/settings/settings_wifi_page.cpp` | compat | 4 | 2 | 2 | 12 | 9 | 5 | 5 |  |  | 2 | 3 |  |  | 44 |
| `main/ui/settings/settings_submenu_page.cpp` | compat |  | 1 |  | 2 | 3 | 1 | 1 |  | 3 | 6 | 5 |  |  | 22 |
| `main/ui/settings/settings_rtc_page.cpp` | compat | 1 | 1 |  | 1 |  |  | 4 | 3 |  | 2 | 1 |  |  | 13 |
| `main/ui/settings/settings_system_page.cpp` | compat | 1 | 2 | 2 | 3 | 2 | 1 |  |  | 1 | 1 |  |  |  | 13 |
| `main/ui/ui_launch_page_carousel_view.cpp` | compat |  | 2 | 5 | 1 |  | 1 |  | 2 |  |  |  |  | 1 | 12 |
| `main/ui/settings/settings_battery_info_page.cpp` | compat | 1 | 2 | 1 | 1 | 2 | 1 |  |  | 1 | 1 |  |  |  | 10 |
| `main/ui/settings/lvgl_components.hpp` | compat | 1 |  |  | 2 | 3 |  | 1 |  | 1 |  |  |  |  | 8 |
| `main/ui/settings/settings_menu_roller.hpp` | compat |  |  |  | 1 | 3 |  | 1 |  |  |  |  |  |  | 5 |
| `main/ui/settings/settings_static_info_page.cpp` | compat | 1 |  |  | 2 |  | 1 |  |  | 1 |  |  |  |  | 5 |
| `main/ui/settings/settings_screen_timeout_page.cpp` | compat |  |  |  |  |  |  |  |  | 1 | 1 | 1 |  |  | 3 |
| `main/ui/ui_screensaver.cpp` | compat | 2 |  |  |  |  | 1 |  |  |  |  |  |  |  | 3 |
| `main/ui/settings/settings_brightness_page.cpp` | compat |  |  |  |  |  |  |  |  | 1 | 1 | 1 |  |  | 3 |
| `main/ui/ui.h` | compat |  |  | 2 |  |  |  |  |  |  |  |  |  |  | 2 |
| `main/ui/ui_launch_page_startup.cpp` | compat | 1 |  |  |  |  |  |  |  |  |  |  |  |  | 1 |
| `main/ui/settings/settings_battery_calibration_page.cpp` | compat |  |  |  |  |  |  |  |  |  | 1 |  |  |  | 1 |

Notes on the table [F]:
- `ui_app_page.cpp`: 2 of its 15 are the black ground of every `AppPageRoot` screen (`:212`) and of the release
  fallback screen; the other 13 belong to the legacy `AppPage` top bar (title `#CCAA00`, battery, Wi-Fi bars, Bluetooth
  label), which no native launcher screen enables (Settings, Calculator, SSH, terminal call `disable_top_bar()`; only the
  compat carousel home and the old lanscan / wifi-survey apps use it).
- `cp0_zone.h` / `cp0_zone_ui.cpp` / `settings_strokes_page.cpp`: the handwriting band (PDA profile boards only).
- The native Settings pages (`settings_native_host/wifi/bluetooth/info/timezone`) hold **no** literal: they draw with
  the shared widgets, so most of Settings follows the theme through `cp0_lvgl` alone.
- `launcher_ui_runtime.cpp:23`: `lv_theme_default_init(disp, BLUE, RED, dark = false, ...)`: the LVGL default theme is in
  *light* mode under a UI that paints every screen black by hand.

### 1.4 Values by role, board-visible scope (shell + shared, 206)

| Role | Values (count) |
|---|---|
| bg | `#000000` (11, incl. `lv_color_black()` 2) |
| panel | `#1E1E1E` 2 (home tile, switcher card), `#1C1C1C` 2 (text field), `#2B2B2B` 1 (selection bubble), `#1F3A5F` 2 (toast, loading), `#10151C` 2 (terminal help), `#171717`, `#20242C` (media OSD), `#1A1A2E` (sudo), `#111111` (OSK), `#141818` 2, `#181C1C`, `#0A0C0C` (writing zone) |
| border | `#3A3A3A` 8 (tile border, tracks, field border), `#4D4D4D`, `#555555` 2 (scrollbars), `#333333`, `#3A404A`, `#465050` 2, `#5A5A5A` (bubble edge) |
| text | `#FFFFFF` 21, `#EEEEEE` 2, `#E0E0E0` 2, `#F0F6FC` 2, `#F2F2F2`, `#EBEBEB`, `#111111` / `#101010` (dark labels on a highlighted key / selected text) |
| grey | `#9A9A9A` 5, `#B0B0B0` 4, `#8A929B` 3, `#707070`, `#9B9BA1`, `#808090`, `#666666` (placeholder), `#8C9696` |
| accent | `#2D9CDB` 2 (progress fill), `#F0B400` 2 (gold page title), `#4A9EFF` 2 (sudo), `#F2C94C` (OSD), `#3B6FA0` (spinner), `#5AAAFF` (list running dot) |
| selection | `#2D9CDB` 11 (focus border, pressed key, check, cursor, selected text), `#33414D` 2 (pressed tile/card), `#262626` (checked tile), `#2B2B2B` (roller/list bar), `#E8E8E8` 2 (armed modifier), `#1E6496` |
| button | `#2A2A2A` 7, `#1C1C1C` (OSK key), `#3A3A3A` (OSK pressed), `#242424` 2, `#3C3C3C` 2, `#181818` 2, `#454545`, `#2E2E32`, `#555C66`, `#1F5F8A` 2 / `#2A7AB0` (OSK Enter, dialog primary), `#FFFFFF` (slider knob), `#242A2A` / `#3A4444` (zone keys) |
| ok | `#66CC88` 3, `#00CC66` 2, `#1E6B47`, `#2A8A5C`, `#C8FFD8`, `#66FF99` |
| warn | `#F0B400` 4, `#FFAA00` 2, `#E7A31A`, `#8A5A12`, `#B07418`, `#3A3020` 2 |
| error | `#FF6666` 3, `#FF4444` 2, `#FF3030` 2, `#FF8A8E` 2 (destructive), `#FF6B6B`, `#FF5555`, `#FF5A5A`, `#160000` 2, `#FF0000`, `#8E2B2B`, `#B03A3A`, `#3A2020` 2 |
| icon | strip: `#8A5A2B` pill, `#33CC33` bars on 3, `#4D4D4D` bars off 3, `#3B9DFF` 2, `#5A5A5A` 3, `#FFFFFF` 3 (clock, battery); `#35C25A` 2 (resident dot); legacy bar `#484847`, `#66CC33`, `#FFF176`, `#FFF2A8` |
| other | `#FF6A3D` (roller chevron), `#FFBE00` (zone ink), `#6E7878` (strokes guide ink), `lv_palette_main` 2 |

Note [F]: `#F0B400` is both the gold title and the warn amber; `#2D9CDB` is both "accent" and "selection blue"; the
dialog box is `CP0_UI_OSK_KEY_RGB` (`#1C1C1C`) through a macro, not a literal.

### 1.5 Proposed palette: 12 semantic tokens

The dark values are today's dominant value for each role, so the default theme can reproduce the current look. Counts are
over the 206 board-visible literals [F, script].

| Token | Meaning | Dark (today) | Exact | Shades | Main users |
|---|---|---|---|---|---|
| `bg` | screen ground, overlay shade | `#000000` | 12 | 0 | every screen, Page caption, dialog shade, strip backing |
| `surface` | tile, card, dialog box, field, OSK, bubble | `#1C1C1C` | 2 | 7 | home tile `#1E1E1E`, OSK `#111111`, `#171717`, `#181818` |
| `line` | border, track, separator, scrollbar | `#3A3A3A` | 8 | 8 | tile border, progress / switch track, field border |
| `text` | labels, values, titles of dialogs | `#FFFFFF` | 23 | 8 | everywhere; `#EEEEEE` field text, `#E0E0E0` dialog / info body |
| `text_muted` | section headers, hints, placeholders, idle glyphs | `#9A9A9A` | 5 | 16 | list sections, field labels, Apps page grey `#8A929B` |
| `title` | page title | `#F0B400` | 2 | 0 | `cp0::ui::add_title`, `Page` title |
| `accent` | focus, pressed, checked, cursor, progress, selected text | `#2D9CDB` | 13 | 6 | home selection border, dialog / toolbar pressed, roller check |
| `selection` | the selected row's bar, checked tile ground | `#2B2B2B` | 2 | 3 | roller and list bar, tile checked `#262626`, pressed `#33414D` |
| `button` | toolbar keys, dialog buttons, Esc, OSK keys | `#2A2A2A` | 7 | 7 | Page Esc, dialog, switcher keys, Quick controls Off |
| `ok` | success, On, value green | `#66CC88` | 3 | 8 | caption, dialog message, list OK; `#00CC66` value green |
| `warn` | warning amber | `#F0B400` | 4 | 3 | list WARN, update offered, caption warn |
| `error` | error, bad, destructive | `#FF6666` | 3 | 9 | caption error, list BAD, destructive label `#FF8A8E` |

Totals: 84 exact, 75 shades, 47 no token (206). On the RGB565 panels several shades are already the same colour: `#1C1C1C`
and `#1E1E1E` both become R 3 / G 7 / B 3, `#2A2A2A` and `#2B2B2B` both R 5 / G 10 / B 5 [F arithmetic; the 480x320
Pi 3A+ profile is RGB565 per the render harness README].

Shades per token (would change pixels if normalised to the token) [F]:

| Token | Shades in use |
|---|---|
| surface | `#1E1E1E` x2, `#181818` x2, `#111111` x2, `#171717` |
| line | `#4D4D4D` x4, `#555555` x2, `#3A404A`, `#333333` |
| text | `#F0F6FC` x2, `#E0E0E0` x2, `#EEEEEE` x2, `#F2F2F2`, `#EBEBEB` |
| text_muted | `#B0B0B0` x4, `#5A5A5A` x4, `#8A929B` x3, `#9B9BA1`, `#707070`, `#808090`, `#666666`, `#8C9696` |
| accent | `#4A9EFF` x2, `#3B9DFF` x2, `#3B6FA0`, `#5AAAFF` |
| selection | `#33414D` x2, `#262626` |
| button | `#242424` x2, `#3C3C3C` x2, `#555C66`, `#2E2E32`, `#454545` |
| ok | `#33CC33` x3, `#35C25A` x2, `#00CC66` x2, `#66FF99` |
| warn | `#FFAA00` x2, `#E7A31A` |
| error | `#FF3030` x2, `#FF4444` x2, `#FF8A8E` x2, `#FF6B6B`, `#FF5555`, `#FF5A5A` |

### 1.6 Literals that fit no token (47, board-visible)

| Group | Values | Where |
|---|---|---|
| Writing zone (11) | `#181C1C` band, `#0A0C0C` ground, `#141818` box x2, `#465050` box border x2, `#242A2A` key, `#3A4444` key pressed, `#1E6496` armed modifier, `#FFBE00` ink, `#6E7878` guide ink | `cp0_zone.h`, `settings_strokes_page.cpp` (PDA boards) |
| Quick controls state colours (11) | Shutdown `#8E2B2B` / `#B03A3A` / dimmed `#3A2020` x2; Reboot `#8A5A12` / `#B07418` / dimmed `#3A3020` x2; radio On `#1E6B47` / `#2A8A5C`, On text `#C8FFD8` | `ui_app_quickctl.cpp:60-74` (state-coloured buttons: an error / warn / ok family of *grounds*, not of text) |
| Legacy top bar (5) | `#CCAA00` title, `#484847`, `#66CC33`, `#FFF176`, `#FFF2A8` | `ui_app_page.cpp` (not drawn on native screens) |
| Status strip (1) | `#8A5A2B` clock pill | `cp0_statusbar.c:24` |
| Primary key (3) | `#1F5F8A` x2, `#2A7AB0` | OSK Enter / locked key, dialog primary button (`cp0_ui_osk.h:76-80`) |
| Inverted key (2) | `#E8E8E8` x2 | armed OSK modifier, locked zone modifier (with a dark label) |
| On-accent text (1) | `#101010` | TextField selected text on `#2D9CDB` |
| Tinted grounds (6) | `#1F3A5F` x2 (toast, loading), `#10151C` x2 (terminal help), `#20242C` (media OSD), `#1A1A2E` (sudo prompt) | each overlay's own ground |
| Alerts (3) | `#160000` x2 low-battery panel, `#FF0000` red tint | `ui_low_battery.cpp` |
| Decorative (2) | `#FF6A3D` roller chevron, `#F2C94C` OSD accent yellow | `cp0_ui_roller.h:39`, `launcher_media_osd.cpp:18` |
| LVGL theme (2) | `lv_palette_main(BLUE)`, `lv_palette_main(RED)` | `launcher_ui_runtime.cpp:23` |

Three small extra tokens would absorb 6 of these without new design work: `primary` (OSK Enter / dialog primary),
`on_accent` (text on `accent`, inverted keys) and `strip_pill`. Whether the writing zone, the alerts and the Quick
controls state colours follow the theme is an owner question (Q5).

Out of step 1 by scope: page apps (63, incl. the terminal's ANSI 16-colour palette `ui_app_st.cpp:193-196`, which no UI
theme should touch), compat (195), apps (673 6-digit hex matches in 132 files of `cyberdeck-zero-apps/apps`, `build`, `third_party`, `vendor` left out;
not classified).

---

## 2. How colours are applied today, and where a theme goes

### 2.1 Mechanisms [F]

| Mechanism | Count | Example |
|---|---|---|
| Inline literal in a style call | most of the 352 setter calls | `lv_obj_set_style_bg_color(tile, lv_color_hex(0x262626), LV_STATE_CHECKED)` (`native_ui.cpp:308`) |
| File-local constants | 95 `constexpr` in 18 files | `kBg / kTileBg / kTileBorder / kAccent` (`native_ui.cpp:61-64`), `kGold` (`cp0_ui_page.cpp:19`, `cp0_ui_status_strip_widget.cpp:31`) |
| Public macros (shared with apps) | 38 `CP0_*_RGB` in `cp0_ui_list.h` 14, `cp0_zone.h` 12, `cp0_ui_osk.h` 10, `cp0_ui_roller.h` 2; used on 71 lines of 10 launcher / `cp0_lvgl` files and **141 lines of 25 app files** | `CP0_UI_LIST_BAR_RGB`, `CP0_UI_OSK_ENTER_RGB` |
| Pure C colour functions | 4 | `cp0_ui_list_tone_rgb / label_rgb / dot_rgb / value_rgb` (`cp0_ui_list.c:190-228`), unit-tested |
| Caller-supplied colour | widget specs and helpers | `RollerRow::value_rgb` (`cp0_ui_widgets.hpp`), `Page::set_caption(tone)`; helpers with a `uint32_t rgb` argument in `settings_wait_box.cpp`, `settings_strokes_page.cpp`, `cp0_zone_ui.cpp`, legacy `create_label(..., color, ...)` |
| C pixel renderer | 6 `#define`s + 2 literals | `cp0_statusbar.c`: draws the strip into an ARGB8888 buffer (FreeType), no LVGL style at all |
| LVGL default theme | 1 call | light mode, primary blue, secondary red (`launcher_ui_runtime.cpp:23`) |
| Shared `lv_style_t` | **0** | none |

Each colour is applied when its object is created. Changing a value later changes nothing on screen until the object is
rebuilt or restyled.

### 2.2 Least invasive place for the theme struct [I]

**One plain C header in `cp0_lvgl`: `include/cp0_ui_theme.h`**, the same shape as the layout service
(`cp0_ui_metrics.h`: a C struct, `cp0_ui_metrics_get()`, `cp0_ui_metrics_set_current()`):

```c
typedef struct {                 /* 0xRRGGBB, the 12 tokens of section 1.5 */
    uint32_t bg, surface, line, text, text_muted, title, accent, selection, button, ok, warn, error;
    /* derived: today's shades, filled from the core tokens when a theme leaves them 0 (dark sets them exactly) */
    uint32_t surface_tile, text_body, text_field, line_scroll, primary, on_accent /* ... */;
} cp0_ui_theme_t;
const cp0_ui_theme_t *cp0_ui_theme_get(void);   /* never NULL; the dark theme until set */
void cp0_ui_theme_set(int id);                   /* built-in table; unknown id = dark */
```

Why there:
- It must be in `cp0_lvgl`: the shared widgets (Page, List, Roller, Dialog, TextField, InfoBlock, OSK, title, strip)
  draw most of native Settings and every page header, and they cannot see launcher headers.
- **Dark = today's exact values, core + derived.** The 12 core tokens give a new theme a short definition; the derived
  fields keep each current shade where it is, so the dark theme stays pixel-identical and the 315 goldens of the render
  harness (`run.sh`, exit 1 on any changed pixel) gate the whole refactor. Normalising shades is then a separate,
  reviewable change (Q6).
- **The macros stay** as they are (the dark values): 141 lines of 25 app source files use them as compile-time
  constants. Widgets switch from the macros to `cp0_ui_theme_get()`; an app rebuilt on the new pin draws dark unless it
  calls `cp0_ui_theme_set()` (step 2) [I].
- A new `.c` file must be added to three explicit source lists: the launcher render harness (`tests/render/Makefile`
  `CP0_SRCS`), the `cp0_lvgl` tests (`tests/run_tests.sh`) and the apps' headless harness
  (`apps/_common/headless/Makefile`, apps repo) [F lists exist]. The device builds pick a new file up on their own: `cp0_lvgl/SConstruct:74` globs `src/*.c*` [F].
  Alternative: put the table and the accessor into a source all three already list (`cp0_ui_metrics.c` or
  `cp0_ui_list.c`).
- The status strip renderer is plain C99 vendored by viz1090 (`apps/viz1090/build/cp0_statusbar.c`): its colours should
  become an optional argument with today's values as the default, not a dependency on the theme header (section 4).

### 2.3 Runtime switching without restart [F objects, I effort]

What keeps its colours after a change:

| Object | Lifetime | What a live switch needs |
|---|---|---|
| Home screen `s_home`, grid, tiles | built once (`ensure_home`, `native_ui.cpp:240`); tiles rebuilt by `refresh_apps()` (`:1152`) | restyle the screen ground, call `refresh_apps()` |
| Stock-app toolbar `s_chrome` | built once (`ensure_chrome`, `:862`) | delete and rebuild, or restyle |
| Status strips | one canvas per screen; `redraw()` skips when the state is unchanged (`cp0_ui_status_strip_widget.cpp:199`) | colours passed in, a forced redraw |
| Toast, media OSD, loading overlay, global hint (toast) | created lazily on `lv_layer_top()`, never deleted (`launcher_toast.cpp:45`, `launcher_media_osd.cpp:78`, `ui_loading.cpp:118`) | restyle or recreate |
| Low-battery overlay, clock screensaver | created on first use and kept: `lv_layer_top()` (`ui_low_battery.cpp:138`), the system layer (`native_screensaver.cpp:84`) | restyle or recreate |
| Settings screen and its native host | alive while Settings is open; the Appearance page sits inside it | rebuild the host, or leave Settings |
| Switcher, dialogs, OSK, Settings pages | built per use | nothing |

Options:

| | How | Cost | Notes |
|---|---|---|---|
| A (recommended for step 1) | theme read at start; a change asks "Restart the launcher?" and restarts | smallest | precedent: Settings > Screen > PDA mode (`settings_pda_page.cpp:81` confirm, `:103` `launcher_session::request_restart()`, exit status 76 restarts the units, `main.cpp`); closes open apps (multitasking) |
| B | stored, applied at the next start; a grey hint says so | smallest | precedent: Settings > Screen > Screen size (`settings_screen_prefs_page.hpp`, `choice_hint()`); nothing visible changes at once |
| C | live: a "theme changed" hook restyles / rebuilds the rows above, then leaves Settings to the rebuilt home | about +0.5 session | every missed object stays in the old colours until a restart; each needs a harness scene |
| D | shared `lv_style_t` objects + `lv_obj_report_style_change()` | large | ~200 setter calls in shell + shared become shared styles; the LVGL-native way, not least invasive |

Restart is not *needed*; it is the cheapest path that is always consistent. The choice changes what the user sees (a
restart prompt, open apps closed): owner decision (Q3).

---

## 3. The persisted setting and Settings > Appearance

### 3.1 Storage [F]

- Every launcher setting of this kind lives in the config service: `cp0_signal_config_api` with `GetInt / SetInt /
  GetStr / SetStr / Save / SetManyAndSave` (`cp0_lvgl/src/cp0_config_service.cpp`), stored as JSON in
  `$HOME/.config/cardputerzero/config.json` (`src/cp0/cp0_lvgl_config.cpp:29-34`, written to a temporary file and
  renamed, `:87`). Limits: 64 keys, 63-character keys, 255-character values (`cp0_config_service.hpp:34-36`); a
  `SetManyAndSave` into a full store is refused, and the screen preferences already report that.
- Precedents for a small choice: `ssh_indicator` (`model/ssh_indicator_model.hpp:29`, absent = default, written only
  when changed), `osk_mode` (`launcher_osk.cpp:27`), `pointer_nav` (`launcher_pointer.cpp:26`), `pda_mode`
  (`pda_mode.hpp:52`), `apps_auto_check`, `idle_dim_percent`, `terminal_font_px` (`screen_prefs.hpp`). Brightness
  (`brightness`) and volume (`volume`) use the same service with `GetInt / SetInt / Save`.
- A theme key fits the same pattern: e.g. `theme`, int, absent = 0 (dark) [I].
- Reading at start: `main.cpp` `options.setup` runs after the services exist and before `launcher_ui::init()` builds any
  screen (`main.cpp:49-51`), so the launcher can read the key there with `GetInt` and call `cp0_ui_theme_set()`. A direct
  file read before the display opens (as `pda_mode::apply_at_start()` and `screen_prefs::apply_at_start()` do) is not
  needed: nothing is drawn before `setup` [F order, I sufficiency].

### 3.2 How Settings pages are built [F]

- The tree is built in `UISettingTreePage::create_page_detail()` (`settings_page.cpp:745`): root rows Screen (`:767`),
  Speaker, Wi-Fi, Ethernet, Bluetooth, Battery, Launcher (`:859`), Touch, Apps, Updates, User, Date & Time, System
  (`:919`), each shown where the board has it. Native-only
  rows are appended under `if (settings_ui::native_selected())`.
- A value page is a `LvSettingValuePage3Base` subclass that implements `SettingsChoiceBinding`
  (`settings_choice_binding.hpp`); the native host draws its options as a list with the current one checked, and may show
  a grey hint (`choice_hint()`), per-option notes (`choice_option_note()`) and a confirmation (`choice_confirm()` -> a host
  Dialog). Its factory must also be listed in `settings_node_kind()`'s Choice list (`settings_page.cpp:708` area),
  otherwise the host does not treat the node as a Choice.
- Smallest template: Settings > System > SSH indicator: `settings_ssh_indicator_page.cpp` (66 lines) + `.hpp` (48) +
  `model/ssh_indicator_model.*` + `tests/test_ssh_indicator_model.cpp` (136, run by `tests/run_tests.sh:66`). With a
  restart question: `settings_pda_page.cpp` (135 lines).

### 3.3 What a Settings > Appearance page needs [I]

1. A model, `model/theme_mode_model.hpp/.cpp` (no LVGL): ids, names, `kConfigKey`, `parse_mode()` (unknown or absent =
   dark), plus a unit test in `tests/run_tests.sh`.
2. A launcher module, `launcher_theme.hpp/.cpp`: `apply_at_start()` (read the key, `cp0_ui_theme_set()`), `mode()`,
   `set_mode()` (one `SetManyAndSave`; false on a full store).
3. The page, `settings/settings_appearance_page.hpp/.cpp` (a Choice page as above), its factory in `settings_node_kind()`,
   its row in `create_page_detail()`, native Settings only. With option A: the restart question through
   `choice_confirm()` and `launcher_session::request_restart()`, as PDA mode.
4. A render-harness scene for the page (the harness answers config from fixtures: `config theme N`), and review scenes
   per theme (section 6).
5. Owner input: theme names and order, the row's place (root "Appearance" as the brief says, or inside Screen /
   Launcher), apply mode, whether the list shows a preview (a preview needs a custom native panel, not a Choice page).

---

## 4. Status strip, top bar and `status.state`

### 4.1 How the strip is drawn [F]

- `cp0::ui::StatusStrip` (`cp0_ui_status_strip_widget.cpp`) is an ARGB8888 `lv_canvas` at the top right of a screen,
  cleared to transparent and filled by the C renderer `cp0_statusbar_render_scaled()` (`cp0/cp0_statusbar.c`,
  FreeType). Device builds only: under the SDL simulator there is no strip.
- Colours are compile-time `#define`s: `PILL_COLOR #8A5A2B` (`:24`), `BAR_ON #33CC33`, `BAR_OFF #4D4D4D`,
  `BT_CONNECTED #3B9DFF`, `BT_IDLE #5A5A5A` (`:35-38`), `BATT_COLOR #FFFFFF` (`:44`, `BAR_ON` while charging, `:367`); clock digits `#FFFFFF` (`:346`);
  SSH glyph = `BT_CONNECTED`, blink phase = white; optional black backing (`:334`). The roller's Wi-Fi bars copy two of
  them (`cp0_ui_roller_widget.cpp:29-30`).
- Around the glyphs the canvas is transparent: what shows there is the screen ground (`bg`). The pill is opaque.
- The page title beside it is `add_title()` / `Page` in gold `#F0B400` (`cp0_ui_status_strip_widget.cpp:31,41`,
  `cp0_ui_page.cpp:19,82`).
- The legacy `AppPage` top bar (`ui_app_page.cpp`, title `#CCAA00`, image backgrounds `cp0_status_time_background`,
  `cp0_status_battery_background`) is not on any native launcher screen (section 1.3 note).

### 4.2 Do apps depend on its colours? Yes [F]

- 18 apps call `StatusStrip::add` (cassette, template, deck-atlas, home-assistant, klondike, markdown-notes, mesh-hop,
  mine-field, mmwave-radar, net-toolbox, net-walk, reticulum, rss-reader, serial-console, system-monitor, vhs, vinyl,
  viz1090). Each links `cp0_lvgl` statically at its pin (`apps/_common/LAUNCHER_REF`), so the strip's colours are
  compiled into each app.
- viz1090 vendors `cp0_statusbar.c/.h` and `cp0_ui_status_strip.c/.h` in `apps/viz1090/build/` for its non-LVGL
  framebuffer shim: the renderer's API must stay backward compatible.
- The app design checklist pins the toolkit colours for apps (`docs/dev/checklists/app-design.md` D-56: black ground,
  white text, gold title `#F0B400`, bar `#2B2B2B`, accent `#5AAAFF`, muted `#9A9A9A`, chevrons `#FF6A3D`), and the
  design QA compares an app's header band with the launcher's shots.
- Consequence for step 1: themes change the launcher's own strip only; an app in front keeps the dark strip until step 2
  and a rebuild.

### 4.3 How `status.state` is published (for step 2) [F]

- Writer: `projects/APPLaunch/main/ui/status_feed.cpp`, a thread of its own started in `main.cpp` (`status_feed::start()`),
  samples about every 2 s and rewrites the file only when `differs()` (`status_feed.cpp:12`) says a value changed.
- File: `$XDG_RUNTIME_DIR/applaunch/status.state` (fallback `/tmp/applaunch-status.state`), atomic rename, one `key=value`
  per line, `v=1 gen= pid= wifi= wifi_pct= eth= bt= battery= battery_state= volume= mute= brightness_pct= ssh= ssh_act=`,
  then `bt_audio_dev=` **always last** (`cp0_status_state.h`, `src/cp0/cp0_status_state.c:28-46`).
- Struct and reader: `cp0_app_status_t` and `cp0_app_status_parse()` / `cp0_app_status_read()`
  (`cp0_app_contract.h`, `src/cp0_app_contract.c:505`); readers ignore unknown keys and trust the file only while the
  launcher pid lives. Documented in `cp0_app_contract.h` section 3b and `docs/APP-CONTRACT.md`.
- Step 2 path: a field in `cp0_app_status_t`, one line in the format **before** `bt_audio_dev`, the parser, `differs()`,
  tests `cp0_lvgl/tests/test_status_state.c` and `tests/test_status_feed.cpp`, the contract docs. Old apps ignore the
  new key [F rule]. Other candidates exist (`input.state` already carries Settings choices such as `pointer=` and `hand=`;
  `board.state` is for facts that do not change) [F]; the brief names `status.state`.

---

## 5. Risks

1. **The strip on a light ground** [F values, I effect]: battery glyph and percentage `#FFFFFF` on white is 1.0:1; the
   SSH glyph's blink phase too. Bars off `#4D4D4D` (2.5:1 on black today) and Bluetooth idle `#5A5A5A` (3.0:1) are weak
   already. At least the glyph colour must follow the theme.
2. **Contrast spots today** (WCAG ratios, computed) [F]: placeholder `#666666` on field `#1C1C1C` 3.0:1; white label on
   a pressed key `#2D9CDB` 3.0:1; muted `#9A9A9A` on the selection bar `#2B2B2B` 5.0:1; tile border `#3A3A3A` on black
   1.8:1, selection bar on black 1.5:1 (non-text 3:1 not met). On white: muted grey 2.8:1, gold title 1.9:1, ok green
   2.0:1, so a light theme needs its own title / ok / warn values, not today's. A contrast pass per screen and per theme
   is part of step 1.
3. **Icons and images with baked colours** [F]: 44 PNGs in `projects/APPLaunch/APPLaunch/share/images` and every app's
   100x100 icon (transparent, one hue + ink `#14181C` or white, ICON-PALETTE rules); the embedded fallback icon
   `home_icon_fallback.c`; `cp0_lvgl/assets/*.inc` (legacy top bar and legacy Settings only). Nothing is recoloured
   (0 `recolor` uses). Pale hues on a light tile, and white details, may lose contrast [I]: needs the icon sheet on each
   tile colour.
4. **Wallpapers** [F]: none on the native path (black home, black clock screensaver). `lockscreen.png` (a photo) is used
   only by the compat lock screen. Low risk.
5. **Render harness and tests** [F]: 157 scenes, 315 golden PNGs compared pixel-exact; 48 `expect_color` lines in 10
   scenes assert style *and* drawn pixels; `harness_main.cpp:1735` finds roller chevrons by `CP0_UI_ROLLER_CHEVRON_RGB` and
   `:2056` checks list chevrons against `CP0_UI_LIST_CHEVRON_RGB`; `run.sh header` requires every page header's strip
   rectangle to be pixel-identical to the home grid's; `cp0_lvgl/tests/test_ui_list.c:306-310` asserts the tone colours;
   `test_statusbar_ssh.c` asserts strip pixel colours. All of these hold for a dark theme equal to today; checks under
   other themes must read the theme, not the macros.
6. **Normalising shades changes pixels** in the dark theme (75 sites): every such change re-baselines goldens and needs
   the owner's eye. Keeping derived fields avoids it in step 1.
7. **Apps API** [F]: renaming or removing a `CP0_*_RGB` macro breaks 25 app files at the next pin; a new `cp0_lvgl` source
   file breaks the apps' headless harness until its list is updated (section 2.2).
8. **Mixed looks** [I]: the design checklist says the header band "is the launcher's: the toolkit draws it in every app
   exactly as on the launcher's own pages" (`app-design.md:46`) and QA checks app headers against the launcher's shots
   (D-56) [F]. Under a non-dark launcher theme that stops being true until step 2. In step 1 apps, the built-in page apps (Calculator, SSH, terminal) and the handwriting band stay
   dark under a light launcher; the sudo prompt and OSK change with the launcher (shared widgets).
9. **LVGL default theme in light mode** [F]: a widget part that no call styles falls back to the default theme (light
   mode, primary blue). Which parts on our screens do so was not checked [U]. Switching it per theme could change
   today's pixels; leaving it as is keeps them [I].
10. **Config store full** (64 keys, one per launcher app toggle too): the Appearance write can be refused; the page must
    say so as the screen preferences do [F mechanism].

---

## 6. Proposed task breakdown for step 1

Sizes: S about 0.25 session, M about 0.5. Order is top to bottom; T2 and T4 can run in parallel after T1.

| # | Task | Files | Size | Gate |
|---|---|---|---|---|
| T0 | Owner decisions (section 7): themes, names, token values of the three new themes, apply mode, place of the row, what follows the theme | - | owner | written decisions |
| T1 | Theme core: `cp0_ui_theme.h` + table and accessor (12 core + derived fields, dark = today's exact values; light / contrast / terminal from T0), unit test (dark equals the macros, every theme fills every token, text-on-bg contrast floor) | `cp0_lvgl/include/cp0_ui_theme.h`, `src/cp0_ui_metrics.c` or a new `src/cp0_ui_theme.c` (+ 3 source lists), `tests/test_ui_theme.c`, `docs/cp0_lvgl.en.md` | S | `cp0_lvgl/tests/run_tests.sh` |
| T2 | Shared widgets read the theme: `cp0_ui_page`, `cp0_ui_list_widget` + `cp0_ui_list.c` tone functions, `cp0_ui_roller_widget`, `cp0_ui_dialog_widget`, `cp0_ui_info_widget`, `cp0_ui_text_field`, `cp0_ui_osk_widget`, `cp0_ui_status_strip_widget` (title), `ui_app_page.cpp` (root ground only), `cp0_sudo_async`; macros untouched | 10-11 files in `cp0_lvgl/src`, about 100 setter calls | M | render harness `run.sh`: all 315 goldens identical; `run_tests.sh` |
| T3 | Strip renderer colours as an optional argument (today's values as default, C99, viz1090-compatible); `StatusStrip` passes the theme's and forces a redraw | `cp0_statusbar.h/.c`, `cp0_ui_status_strip_widget.cpp`, `test_statusbar_*.c` | S | goldens identical; strip tests |
| T4 | Launcher shell reads the theme: `native_ui.cpp` (ground, tiles, toolbar, move mode, resident dot ring), `switcher_view.cpp`, `launcher_toast.cpp`, `launcher_media_osd.cpp`, `ui_loading.cpp`, `native_screensaver.cpp`, `ui_low_battery.cpp` (per T0), terminal help overlays, `settings_page.cpp` ground, `settings_native_apps/updates_page.cpp`, `settings_wait_box.cpp`, `settings_strokes_page.cpp` (per T0), `ui_app_quickctl.cpp` | 16 files, about 100 setter calls | M | goldens identical; `tests/run_tests.sh` |
| T5 | Setting and page: `model/theme_mode_model.*` + test, `launcher_theme.*` (read in `main.cpp` `setup` before `launcher_ui::init()`), `settings/settings_appearance_page.*`, its entry in `settings_node_kind()` and `create_page_detail()`; restart question if option A | 6 new files, 2 edited | S-M | unit tests; harness scene of the page (new golden) |
| T6 | Harness: `config theme N` scenes for home, Settings list and value page, dialog, TextField with selection, OSK, toast, sudo prompt, Quick controls, at all five sizes, review-only (contact sheets); theme-aware chevron / `expect_color` checks where a scene sets a theme | `tests/render/scenes/theme_*.scene`, `harness_main.cpp` | S-M | sheets render; dark goldens unchanged |
| T7 | Contrast pass: owner reviews the sheets per theme; fix spots (strip glyph, placeholder, pressed labels, icons on light tiles) | T1 table, a few call sites | M (mostly review) | owner OK on sheets |
| T8 | Board check and docs: deck-verifier on one board (switch each theme, restart path, home, Settings, strip, an app launched and back); docs-writer: README Settings section, `docs/cp0_lvgl.en.md`, decisions | - | S | PASS report |

Total about 2.5 builder sessions plus the owner's review [I]. Live switching (option C) would add a T9 of about 0.5
session (hook, rebuild of the six persistent objects of section 2.3, scenes for a switch while Settings is open).

Not in step 1: the compat legacy screens (195 literals), the built-in page apps (63), apps and their strips (step 2:
`theme=` in `status.state`, apps adopt through the toolkit, rebuild and re-pin), shade normalisation (Q6).

---

## 7. Open questions for the owner

Recommended option first where I have one; none of these is decided.

- **Q1 Themes**: is "green/amber terminal" one theme (green text, amber warn and title) or two (green, amber)? Names and
  order in the list.
- **Q2 Token values** of light, high contrast and terminal for the 12 tokens (this study gives only today's dark values; a
  contrast floor per theme, e.g. text on `bg` at least 7:1 for high contrast, would make T1's test meaningful).
- **Q3 Apply mode**: (a) restart on change with the PDA mode question (recommended: always consistent, smallest);
  (b) at the next start with a grey hint; (c) live (+0.5 session).
- **Q4 Place of the row**: root "Appearance" (the brief), or inside Screen, or inside Launcher; position among the root
  rows. Preview swatches or a plain list.
- **Q5 What follows the theme in step 1**: status strip (glyph colour only, or pill and bars too), the handwriting band
  (PDA boards), the low-battery alert colours, Quick controls' state colours, the toast / loading / OSD / sudo tinted
  grounds.
- **Q6 Shades**: keep today's 75 shades as derived fields in dark (recommended for step 1, no pixel change), or normalise
  them to the 12 tokens with a golden re-baseline and a visual review.

---

## Decided (step 1, built and checked on a Pi 4B)

The questions of section 7 were settled as follows; step 1 is done.

- **Themes (Q1, Q2):** four, in this order: Dark (default, today's look), Light, High contrast, Green terminal. The token
  values and the contrast floors are in report 068.
- **Apply mode (Q3):** restart. Picking another theme asks "Restart the launcher?" and restarts it (exit status 76, like
  PDA mode); the choice is stored in config key `theme` (0 to 3, an unknown value falls back to Dark) and read at start,
  before the UI is built. No live switching.
- **Place (Q4):** root row **Theme** after Screen and before Speaker, showing the current theme; it opens a plain list
  (no swatches).
- **Scope (Q5):** the launcher, the shared cp0_lvgl widgets and the status strip glyphs follow the theme. Apps keep their
  own colours until step 2. Light uses a dark plate behind the tile icons.
- **Shades (Q6):** today's shades are kept as derived fields; Dark does not change pixel for pixel.
- **Step 2 (open):** see the roadmap row "Launcher themes".
