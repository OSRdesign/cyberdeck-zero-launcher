# cp0_lvgl Interface Reference

This document is the public contract for `ext_components/cp0_lvgl`. New pages and extension modules can use it as their first reference. When fixing a bug, changing behavior, or checking a platform difference, inspect the actual implementation under `src/` and the matching `*_contract.*` files. Device and SDL backends share signal names and argument formats, but their underlying capabilities can differ.

## Quick Start

Important headers:

- `include/hal_lvgl_bsp.h`: C++ signal declarations and `cp0_file_path`.
- `include/signal_register_plan.h`: the complete `cp0_signal_*` signature list.
- `include/cp0_lvgl_app.h`: C ABI for filesystem, network, process, battery, backlight, time, and sudo.
- `include/cp0_lvgl_app_runner.hpp`: LVGL runner.
- `include/ui_app_page.hpp`: page bases and page startup helpers.

Signals are global eventpp `CallbackList` objects. Request signals normally take `std::list<std::string>`: element zero is the command and the final argument is usually `std::function<void(int, std::string)>`. A callback receives `(code, data)`; `code == 0` is success and a negative code is an error. `data` may be empty, text, line records, or binary struct bytes. Do not assume the callback runs on the calling thread, and do not let callback exceptions escape.

Call `cp0_lvgl_init()` before using services; `cp0_lvgl_run()` does this automatically. Kconfig options named `CONFIG_CP0_LVGL_INIT_*` select services and `cp0_init_plan` controls their order. A disabled service has no usable implementation.

```cpp
cp0_signal_wifi_api({"Status"}, [](int code, std::string payload) {
    if (code != 0) return;
    // payload: connected:ssid:ip:signal:ethernet
});
```

Prefer the C wrappers in `cp0_lvgl_app.h` when one exists; they validate arguments and decode wire data.

## LVGL and Page API

```cpp
struct Cp0LvglRunOptions {
    std::function<void()> after_lvgl_init;
    std::function<void()> after_resource_init;
    std::function<bool()> setup;
    std::function<bool()> should_quit;
    std::function<void()> teardown;
};
int cp0_lvgl_run(Cp0LvglRunOptions options = {});
void cp0_lvgl_wake();
```

The runner supports one successful run per process. Its order is `lv_init`, `after_lvgl_init`, `cp0_lvgl_init`, `after_resource_init`, `setup`, the LVGL timer loop, `teardown`, and service cleanup. A false `setup`, an exception, or a missing display returns 1. `should_quit` ends the loop; `cp0_lvgl_wake()` wakes a loop waiting for the next LVGL timer.

`AppPageRoot` owns an LVGL screen and input group. `AppPage` adds the standard content container `ui_APP_Container` and top bar. `AppPageWithBottomBarLayout` adds `ui_BOTTOM_Container`. Use `cp0_lvgl_start_app_page(AppPageRoot&)` for an existing page or `cp0_lvgl_start_app<PageT>(args...)` to construct and load one. Create and destroy page objects on the LVGL thread. The standard top bar is 20 px high.

### Status strip and title (`include/cp0_ui_widgets.hpp`, `include/cp0_ui_status_strip.h`)

The launcher's top-right status strip (clock pill, Wi-Fi bars, Bluetooth glyph, a battery, the SSH indicator) and the home grid's title are part of the `cp0::ui` widget set. Native apps use them as they are: never draw your own clock or icons and never copy the code.

```cpp
using StatusSource = std::function<void(cp0_statusbar_state_t &state)>;
StatusSource default_status_source();          // sysfs / procfs, needs no service
class StatusStrip {
public:
    static StatusStrip *add(lv_obj_t *parent, StatusSource source = StatusSource());
    void refresh();
    lv_obj_t *canvas() const;
};
int status_strip_left();                       // x of the strip's leftmost drawn pixel (the SSH slot included)
lv_obj_t *add_title(lv_obj_t *parent, const char *text);
```

- `StatusStrip::add(parent)` draws the strip at the top right of `parent` (a full-width screen or `Page::header()`, at y 0), placed and scaled by the layout service (shell `bar_h`, `status_w`, `status_top`, `status_pct`). It belongs to `parent`: its 1 s clock timer and 2 s status timer stop and it frees itself when `parent` is deleted. Never delete it yourself. Under the SDL simulator it returns NULL (the FreeType renderer `cp0_statusbar.c` is built for the device only).
- The source fills `wifi_up`, `wifi_pct`, `bt_on` and `bt_connected`; the strip sets the clock itself. It runs on the LVGL thread when the strip is added, every 2 s while the strip's screen is active, and on `refresh()`. It must return at once. Without a source the strip uses the launcher's status feed while the launcher is alive (`status.state`, `cp0_app_status_read()`: Wi-Fi, Bluetooth "Powered" and connected, battery, as the home grid shows them; APP-CONTRACT section 5b), else sysfs and procfs (`cp0_statusbar_read_state`, which finds the Wi-Fi interface under any name; `$APPLAUNCH_STATUS_SYSFS_ROOT` points it at a fake tree in host tests). The launcher passes its own source (`native_ui::fill_status`: its Wi-Fi and Bluetooth services). `cp0_ui_status_set_wifi()` applies the bars' rule: connected shows at least one bar.
- The battery: the strip reads it itself before the source runs (`cp0_power_supply_battery()`, `include/cp0_power_supply.h`: a Linux `power_supply` device of type Battery). A board with one shows its level glyph and percentage left of the Bluetooth glyph's place, green while charging (`cp0_ui_status_set_battery()`); a board without one (the Pi boards) shows the strip as before. `status_strip_left()` includes the battery when the board has one at its first call.
- The SSH indicator (2026-10-30): while the launcher sees an incoming SSH session (`status.state` `ssh=` above 0, APP-CONTRACT section 5b) the strip draws the terminal glyph U+F120 in its leftmost slot, left of the battery's level glyph or of the Bluetooth glyph's place, in the Bluetooth "connected" blue; while `ssh_act=1` (traffic in the launcher's last 2 s sample) it alternates with white on the strip's 1 s clock tick, and only while the strip's screen is the active one (no timer of its own, at most one redraw a second; the strip redraws only when what it draws changed). With a battery the percentage is left out while the glyph shows (the level glyph stays), so the strip keeps its width. The default source sets it from the feed (none without the launcher); a source of your own sets `ssh` / `ssh_active` with `cp0_ui_status_set_ssh()` or leaves them 0 (nothing drawn); the strip owns the blink phase `ssh_bright` (`cp0_ui_status_ssh_tick()`). The launcher's source shows nothing while Settings > System > SSH indicator is Off and keeps the glyph steady while its lock screen is up.
- `status_strip_left()` always includes the SSH indicator's slot (owner decision 2026-10-30), whether a session, the setting or the board shows it or not: a header's Esc and title never move when a session starts. On a board without a battery that puts the Esc 49 px further left at 100 % (35 px on the 72 % strips) than before the indicator, and the title's room shrinks as much (a long title is cut with dots sooner: the launcher gave three Settings pages a shorter header title, "Key test", "Paired", "Screen keyboard", with `SettingEntry::page_title`; arbitrary text such as a long Wi-Fi network name ends in dots); on a battery board the glyph fits where "100%" was, so nothing moves.
- Call `refresh()` right after loading the screen, so the icons are current at once.
- Fonts: `share/font/Montserrat-Medium.ttf` and `FontAwesome5-Solid+Brands+Regular.woff` through `cp0_file_path_c`, else `/usr/share/APPLaunch/share/font`. Apps do not bundle them.
- `status_strip_left()` is the `strip_left` argument of `cp0_ui_roller_page()`: a header keeps its own controls left of it. `add_title()` is the label `Page`'s `TitleFactory` makes (shell `title_x`, `title_y`, `title_px`, gold `#F0B400`). On a narrow header (`cp0_ui_narrow_header()`: the portrait 480x640 / 480x800) `title_px` is 18 and `Page::set_title()` shows only the last part of a breadcrumb, a path or one string with `" > "` (`title_last_only`).

### Text fields: selection, clipboard and the touch caret (`include/cp0_ui_widgets.hpp`, `include/cp0_ui_text_edit.hpp`)
- `TextField` keeps its text, caret and selection anchor in a `text_edit::Buffer` (byte offsets on UTF-8 character boundaries; header only, unit tested). `has_selection()`, `selected_text()`, `caret_byte()`, `anchor_byte()`, `select_all()`, `copy_selection()`, `cut_selection()`, `paste_clipboard()`.
- Keys while editing: Shift+Left / Right / Home / End extend a selection; plain Left / Right collapse it to the near end; Ctrl+A selects all; **Ctrl+C / Ctrl+Insert copy, Ctrl+X / Shift+Delete cut, Ctrl+V / Shift+Insert paste** (by key code, on a press only; Alt or Logo with them: nothing). Typing, Backspace, Delete and Enter in a multi-line field replace or delete the selection. Esc and leaving the field end it. The on-screen keyboard's one-shot Ctrl then a letter sends the same key, so it works there too; its arrow keys carry no Shift, so Ctrl then A is its way to select.
- `TextFieldSpec::clipboard_keys = false` leaves Ctrl+A / C / X / V, Ctrl+Insert, Shift+Insert and Shift+Delete to the app (a terminal line field that sends Ctrl keys to a port); the other selection keys stay.
- Copy takes the selection, or the whole field when nothing is selected; Cut only the selection (and removes it only once the clipboard has taken it); a **Password field neither copies nor cuts** (Paste works). Paste replaces the selection, drops what the field cannot hold (a single-line field loses CR and LF and turns a tab into a space; a Number field keeps the digits) and **cuts the text at a character boundary to the field's maximum length** instead of refusing it.
- The clipboard is the launcher's (above): about 100 ms at most per call; an older launcher, no socket or a slow one: nothing happens and nothing is shown (a failed call makes the next ones wait 3 s). The highlight is the label's own text selection (`LV_LABEL_TEXT_SELECTION`, on in the launcher's and the apps' LVGL configuration), accent blue behind dark text.
- A tap (touch or pointer) in the field puts the caret at the tapped character, in a field scrolled sideways too, and ends a selection. **Touch bubble (step 2, `TextFieldSpec::clipboard_touch`, default on):** after a finger tap a small handle appears under the caret; a tap on it opens a bubble [Select all] [Paste] (Paste only when the clipboard holds text); a **double tap** on a word, or Select all, gives a range with a handle at each end and [Cut] [Copy] [Paste] [All] (Password: no Cut or Copy). A handle drags its end (the bubble steps aside while it is held). Copy shows "Copied" in its own button for 1.5 s. The bubble and handles are objects on the display's top layer, above the field and clear of the header and of the on-screen keyboard, never a child of the page, and a tap on them neither moves the focus nor shows or hides the keyboard. They appear only after a touch: any key (physical or on the keyboard), Esc, a press elsewhere or the end of the editing puts them away. `clipboard_touch = false` turns bubble, handles and double tap off (a tap still places the caret). **An app that sends Ctrl keys to something else, Serial Console's line field, must set both `clipboard_touch = false` and `clipboard_keys = false`.** No long press is used anywhere (`docs/dev/clipboard.md`). `copy_selection()` now returns whether the clipboard took the text; `TextField::touch_ui()` gives the bubble's and handles' objects for layout checks.

### Lists: Roller or CompactList (`include/cp0_ui_widgets.hpp`, `include/cp0_ui_list.h`)

Two list widgets share the page scaffold, the keys (Up / Down, Enter and Right activate, Esc and Left go back, through
`LV_EVENT_KEY` on the page's input group, so the navigation aliases of `cp0_keyboard_navigation_contract.h` work) and
the touch rule (a tap selects a row, a tap on the selected row activates it).

| Use | When |
| --- | --- |
| `Roller` | Few big items you pick from: menus, Settings, choice lists, toggles and sliders. The selected row is centred under a fixed bar, the rows around it shrink and fade, orange chevrons show that more rows exist. A `Nav` row may opt in to `CompactList`'s grey row chevron (`RowSpec::chevron`: the value, then the chevron at the right edge; Settings > Date & Time > Time zone); a `Nav` value too long for its row ends with dots so the label keeps at least a third of it. |
| `CompactList` | Data and app lists, especially 8 rows or more: process tables, logs, sensor readings, serial ports, a menu inside an app. Top-aligned (row 0 under the header, the highlight moves down; the list scrolls only to keep the highlight and one row of context in view), no scroll chevrons, a thin scrollbar at the right edge while scrolling (gone 1 s later, none when every row fits). |

`CompactList` has two densities from the layout tokens: `ListDensity::Compact` (rows of the `CP0_TOK_LIST_ROW_H` token,
5.0 mm, at least 24 px: 57 px and about 7.5 rows under the header on the 640x480 deck; for dense data, below the 7 mm
list-row rule on purpose because a mis-tap only moves the highlight) and `ListDensity::Comfortable` (the roller's 7 mm
`CP0_TOK_ROW_H` row, for 3-6 touch-friendly rows and any list whose rows trigger an action). Rows are items (label left, cut with dots; value right,
never cut, coloured by `ValueTone::Normal / Ok / Warn / Bad / Muted`; Muted is the label grey for an absent / unset thing, never the only signal of status) or section headers (grey, upper case, never selected).
`set_rows()` is the live refresh: only changed texts and colours are touched, the scroll offset and the selected index
stay (no flicker, no jump). `reset_rows()` is new content (top, highlight on `selected`). `read_only` makes a plain
scrolling list without highlight; `empty_text` (or your own card in `empty_area()`) shows while there is no row;
`layout.separator_px = 1` draws hairlines between items.

```cpp
cp0_ui_roller_page_t page_layout;
cp0_ui_roller_page(cp0_ui_metrics_get(), cp0::ui::status_strip_left(), &page_layout);
cp0::ui::Page page(screen, page_layout, cp0::ui::add_title, [] { /* back */ });

cp0_ui_list_layout_t layout;
cp0_ui_list_page_layout(cp0_ui_metrics_get(), &page_layout, CP0_UI_LIST_COMPACT, &layout);
cp0::ui::CompactListEvents events;
events.activate = [](int index, std::intptr_t id) { open_process(static_cast<int>(id)); };
events.back = [] { /* the page's back */ };
cp0::ui::CompactListOptions options;
options.empty_text = "No process";
cp0::ui::CompactList list(page.root(), layout, std::move(events), options);
lv_group_add_obj(group, list.focus_object());
lv_group_focus_obj(list.focus_object());

std::vector<cp0::ui::ListRow> rows;
rows.push_back(cp0::ui::ListRow::section("Top processes by CPU"));
rows.push_back(cp0::ui::ListRow::item("python3 logger.py", "23.4 %", cp0::ui::ValueTone::Warn, 1234 /* id */));
list.reset_rows(rows);   // first time / new page: top, first item highlighted
list.set_rows(rows);     // every second afterwards: values in place, scroll and selection kept
```

#### Row affordances: what a row does, at a glance

An item can say what activating it does, so the user tells actionable rows from static information before touching
one. It is an optional field of each row, `ListRow::affordance` (`cp0::ui::RowAffordance`, also the last argument of
`ListRow::item()`), and it is purely visual: keys, taps, row heights and tap targets do not change.

| Affordance | Use it when the row ... | Look |
| --- | --- | --- |
| `Open` | navigates: opens a page or a sub-list (a tool, a detail page) | a grey chevron `›` at the right edge |
| `Edit` | changes a value, in place or through a picker ("Network: Automatic (wlan0)", a baud rate) | the value in its tone (green, ...), then the chevron |
| `Action` | performs something (Save, Start, Listen, Send, Wake) and can be started now | a filled white dot in the chevron's slot; the label stays white |
| `ActionRunning` | is that action, in progress (listening, a speed test running) | the same dot in the accent blue `#5AAAFF` |
| `Info` | is read-only information (an address, a vendor, a reading) | no chevron; a `Normal` value is drawn grey (`Muted`, `#9A9A9A`); an explicit `Ok` / `Warn` / `Bad` / `Muted` tone is kept |
| `Unspecified` (default) | has not been tagged yet | exactly as before affordances existed |

Apps adopt it **per row**: a row nobody tagged keeps today's look pixel for pixel, so an app opts in row by row, in its
own change. On an `Info` row only an explicit tone (`Ok`, `Warn`, `Bad`) keeps a coloured value. The chevron (`CP0_UI_LIST_CHEVRON_TEXT`, U+203A of Montserrat Medium)
is 160 % of the label size (its ink about 7/8 of the capitals' height), centred on the row's middle and drawn in its own box at
the right inset; the label and the value end a gap before that box, the value is still never cut. The Action dot
(60 % of the label size, 20 px on the deck's comfortable rows) sits in that same box, centred in it and on the row's
middle, so the values of chevron rows and dot rows end in one column. White is the idle dot on the black rows and on
the selected bar (`#2B2B2B`, 14:1); blue says the action runs. Switch a row between `Action` and `ActionRunning` with
the live refresh (`set_rows()`, or `update_row()` / `set_value()` keep the row's other fields): only the dot's colour
changes, nothing is rebuilt, the selection and the scroll stay. Sections ignore the field.

```cpp
using cp0::ui::ListRow;
using cp0::ui::RowAffordance;
using cp0::ui::ValueTone;
rows.push_back(ListRow::item("Network", "Automatic (wlan0)", ValueTone::Normal, kNetwork, RowAffordance::Edit));
rows.push_back(ListRow::item("Diagnose my connection", "", ValueTone::Normal, kDiagnose, RowAffordance::Open));
rows.push_back(ListRow::item("MAC address", mac, ValueTone::Normal, 0, RowAffordance::Info));
rows.push_back(ListRow::item("Save for Wake-on-LAN", "", ValueTone::Normal, kSaveWol, RowAffordance::Action));
rows.push_back(ListRow::item("Listen", listening ? "listening" : "", ValueTone::Normal, kListen,
                             listening ? RowAffordance::ActionRunning : RowAffordance::Action));
list.set_rows(rows); // the listen state changed: only that dot turns blue (or white again)
```

A list of your own draws the same mapping from `cp0_ui_list.h`: `cp0_ui_list_has_chevron()`, `cp0_ui_list_has_dot()`,
`cp0_ui_list_label_rgb()`, `cp0_ui_list_value_rgb()`, `cp0_ui_list_dot_rgb()`, `cp0_ui_list_chevron_px()` / `_w()`,
`cp0_ui_list_trail_w()` (what to keep free at the right, the same for a chevron and a dot), `cp0_ui_list_dot_px()` /
`cp0_ui_list_dot_x()` and `cp0_ui_list_chevron_y()` (the chevron or the dot centred in a row of any height, a two-line
row too), with the palette constants `CP0_UI_LIST_CHEVRON_RGB`, `CP0_UI_LIST_DOT_IDLE_RGB` and
`CP0_UI_LIST_DOT_RUNNING_RGB` (= `CP0_UI_LIST_ACCENT_RGB`).

The maths (row tops, scroll-to-visible, key and tap rules, the refresh rule, the affordance mapping) are pure C in
`cp0_ui_list.c`, unit-tested by `tests/test_ui_list.c`; the render harness scene `compact_list` shows both densities at
640x480, 800x480, 720x720 and 480x320, `compact_list_affordance` every affordance at the five sizes.

### The PDA writing zone (`include/cp0_zone.h`, `include/cp0_zone_ui.h`, `include/strokes.h`; report 041, 042)

With `APPLAUNCH_PDA=1` on a portrait canvas the display manager can draw a band at the bottom of the panel (a third LVGL
display): the key strip (Keyb, Tab, Ctrl, Alt, the arrows, Enter) on top of the writing zone (letters and digits
boxes, a third of the panel's height, at most `h - strip - 400` px). The band behaves like the fallback on-screen
keyboard: the host hands the keyboard service a zone hook (`cp0::ui::osk::set_zone()`), and where a field would get the
keyboard (it asked, the policy allows it, its screen is the one shown) and the hook says the zone is the text input,
the band shows instead (`cp0_zone_ui_set_text_wanted()`); a page may keep it shown (`cp0_zone_ui_set_pinned()`). The
strip's Keyb key calls the host (`cp0_zone_ui_set_keyb_cb()`), which puts the standard keyboard in the band's place;
that keyboard then has a close cross at the right of its top row (`cp0::ui::osk::set_close()`, the layout's
`cp0_ui_osk_layout_add_close()`), whose callback brings the band back. The launcher does this only with Settings >
System > On-screen keyboard on Handwriting + keyboard (`cp0_ui_osk_setting_t`, report 042). The native display is the
whole panel; while the band shows it covers the bottom `band_h` rows, which `Page` bodies, the terminal and dialogs
leave free through the keyboard's inset (`cp0::ui::osk::set_reserved_inset()`). A touch whose first contact lands in
the shown band never reaches the native or compat display; a pen stroke goes to the Strokes recogniser (`strokes.h`,
plain C99, built from `src/strokes/`; its tables in `/usr/share/APPLaunch/strokes`) and what it recognises is typed
with `cp0_keyboard_inject_key()` like the on-screen keyboard's keys (characters as their US key with their text,
characters without a key as text alone). A capture (`cp0_zone_ui_set_capture()`, the Strokes training page) takes the
finished strokes instead of typing them; `cp0_zone_ui_reload()` loads the tables again after the user overlay changed.
`cp0_display_zone_active()` says whether the band exists, `cp0_zone_ui_shown()` whether it shows. The geometry, the
touch router, the strip's sticky modifiers and what a result types are pure C (`cp0_zone.c`, `tests/test_zone.c`); the
render harness scenes `zone_*` draw it at 480x640 and 480x800.

The host side (report 044) is shared: `cp0::ui::zone_host` (`include/cp0_zone_host.hpp`) does the zone hook, the Keyb
choice and the cross for any process that has the band, the launcher and an app it runs upright with `APPLAUNCH_PDA=1`
alike. `bind(Hooks)` once, after the keyboard policy is installed, with `hand` (the user chose Handwriting + keyboard:
the launcher's setting, an app's `input.state` `hand=1`, `cp0_app_input_t.hand`), an optional `gate` (the launcher: not
while a fullscreen app is in front) and an optional `changed` (the band showed or hid, Keyb or the cross switched: the
launcher publishes `input.state` again); `hand_changed()` / `gate_changed()` when those answers change;
`band_input()`, `keyboard_instead()`, `active()`, `shown()`. Its rule is pure C (`cp0_zone_host_*` in `cp0_zone.h`,
`tests/test_zone.c`); without the band, or on SDL, it does nothing.

### Colour themes (`include/cp0_ui_theme.h`; report 067)

The launcher's palettes: a built-in table of four themes, one active. Plain C99, no LVGL, constant data
(`src/cp0_ui_theme.c`).

```c
const cp0_ui_theme_t *cp0_ui_theme(void);       // the active theme, never NULL; Dark until set
int cp0_ui_theme_set(int id);                    // returns the id applied; an unknown id applies Dark
int cp0_ui_theme_id(void);
int cp0_ui_theme_count(void);                    // 4
const cp0_ui_theme_t *cp0_ui_theme_by_id(int id); // an unknown id gives Dark
const char *cp0_ui_theme_name(int id);           // "Dark", "Light", "High contrast", "Green terminal"
uint32_t cp0_ui_theme_mix(uint32_t a, uint32_t b, int pct); // the derivation rule's mix
```

| Id | Theme |
|---|---|
| 0 `CP0_UI_THEME_DARK` | today's look, the default |
| 1 `CP0_UI_THEME_LIGHT` | light grounds, dark text |
| 2 `CP0_UI_THEME_HIGH_CONTRAST` | black ground, white text and lines, saturated states |
| 3 `CP0_UI_THEME_GREEN_TERMINAL` | black ground, green text, amber warn |

`cp0_ui_theme_t` holds only `uint32_t` 0xRRGGBB values (for `lv_color_hex()`): 12 core tokens (`bg`, `surface`,
`line`, `text`, `text_muted`, `title`, `accent`, `selection`, `button`, `ok`, `warn`, `error`), then derived fields
named by role (`surface_tile`, `primary`, `text_body`, `placeholder`, `toast_bg`, `strip_glyph`, the Quick controls
state buttons, the low-battery alert, the writing zone, ...; the header comments each one with Dark's value and its
users). Draw from a role, never from a literal.

- Dark holds today's exact values, core and derived, so a widget that reads the theme draws the same pixels as
  before. The public `CP0_*_RGB` macros (`cp0_ui_list.h`, `cp0_ui_osk.h`, `cp0_ui_roller.h`, `cp0_zone.h`) stay and
  equal Dark's fields.
- The other themes give the 12 core tokens; every derived field is computed from them by one rule table
  (`CP0_UI_THEME_DERIVE` in `src/cp0_ui_theme.c`: a mix of two core tokens, or a token itself).
- Applied at start: the launcher calls `cp0_ui_theme_set()` once, before it builds a screen; a change of the setting
  restarts the launcher (no live switching). An app that never calls it draws Dark.
- `tests/test_ui_theme.c`: Dark against the macros and today's literals, every field filled in every theme, and WCAG
  contrast floors: `text` on `bg` and on `surface` and `text_muted` on `bg` at least 4.5:1 (High contrast 7:1),
  `accent` / `ok` / `warn` / `error` on `bg` at least 3:1 (High contrast 4.5:1). A new theme must pass them.

## Public C ABI

Declarations are in `include/cp0_lvgl_app.h` and `include/hal_lvgl_bsp.h`. Unless noted otherwise, 0 means success and a negative value means failure.

### Filesystem and paths

```c
void cp0_lvgl_init(void);
const char *cp0_file_path_c(const char *file);
int cp0_dir_list(const char *path, cp0_dirent_t *entries, int max_entries, int *out_count);
cp0_watcher_t cp0_dir_watch_start(const char *path);
int cp0_dir_watch_poll(cp0_watcher_t watcher);
void cp0_dir_watch_stop(cp0_watcher_t watcher);
int cp0_file_read_first_line(const char *path, char *out, int out_size);
```

`cp0_file_path_c` resolves logical names such as `applications`, `appstore_exec`, `launcher_settings`, `home_dir`, `lock_file`, `keyboard_device`, `keyboard_map`, and `share/images/`, `share/audio/`, or font resources. The returned C string belongs to a thread-local cache; copy it if it must outlive the call. Watch handles are nonzero module-owned values and may only be passed to the matching start/poll/stop functions.

### Network and Wi-Fi

```c
int cp0_network_list(cp0_netif_info_t *entries, int max_entries, int *out_count);
int cp0_wifi_status_read(cp0_wifi_status_t *status);
int cp0_wifi_scan(cp0_wifi_ap_t *entries, int max_entries);
int cp0_wifi_connect(const char *ssid, const char *password);
int cp0_wifi_connect_hidden(const char *ssid, const char *password);
int cp0_wifi_profile_forget(const char *ssid);
int cp0_wifi_profile_exists(const char *ssid);
int cp0_wifi_disconnect_active(void);
int cp0_wifi_radio_enabled(void);
int cp0_wifi_radio_set_enabled(int enabled);
```

`cp0_wifi_scan` returns an AP count or `CP0_WIFI_ERROR_INVALID=-1`, `RADIO_OFF=-2`, `AUTH=-3`, `NOT_FOUND=-4`, `IP_CONFIG=-5`, `SERVICE=-6`, or `TIMEOUT=-7`. `signal` is normally RSSI dBm; legacy backends may use 0..100.

### Process and system

`cp0_process_exec_blocking`, `cp0_process_spawn`, `cp0_process_stop`, `cp0_process_check_lock`, `cp0_process_kill`, `cp0_system_shutdown`, `cp0_system_reboot`, `cp0_process_run_argv`, and `cp0_process_capture_argv` are declared in `cp0_lvgl_app.h`. `keep_root` and `background` are 0/1. `grace_ms` is limited to 300000. `cp0_process_run_sudo` is deprecated; use asynchronous sudo. Check an executable with `cp0_desktop_exec_is_safe` before launching it.

### Sudo C API

`cp0_sudo_run_argv_async` and `cp0_sudo_run_shell_async` accept a callback-thread selection, output callback, completion callback, and user pointer. `cp0_sudo_run_argv_async_ex` additionally accepts `auth_timeout_ms`, `exec_timeout_ms`, and an output `request_id`. `cp0_sudo_cancel(request_id)` is idempotent while the id is retained; unknown or expired ids return `-ENOENT`. `cp0_sudo_queue_password` queues a short-lived password for the LVGL prompt.

`CP0_SUDO_CALLBACK_LVGL` delivers output and completion on the LVGL thread; `CP0_SUDO_CALLBACK_WORKER` calls them on a worker. Output is ordered and LVGL delivery has bounded backpressure, so callbacks must return quickly. Completion results are `CP0_SUDO_RESULT_SUCCESS`, `AUTH_FAILED`, `EXEC_FAILED`, `CANCELLED`, or `TIMED_OUT`, together with the process exit code.

### Battery, backlight, and time

`cp0_battery_read` reads the latest background snapshot and performs no hardware I/O; use it only when `valid == 1`. Battery units are mV, mA, 0.1 C, mAh, and percent SOC. `cp0_bq27220_calibrate` accepts indices 0..3. `cp0_power_supply_battery()` (`include/cp0_power_supply.h`, no service, plain C) reads any Linux `power_supply` battery directly from sysfs: the first entry in name order whose type is Battery, whose scope is not Device and whose `present` is not 0; percent, state (Discharging, Charging, Full, Not charging, Unknown), power in mW, minutes to empty or to full, voltage, health (full / design capacity), -1 for what the driver does not give; 0 when there is none (mains and USB supplies never count). `$APPLAUNCH_POWER_SUPPLY_ROOT` replaces `/sys/class/power_supply` (tests, the render harness). With no sysfs battery (default directory only), `$APPLAUNCH_GAUGE=max17048:<i2c-dev path or auto>:<address>` (e.g. `max17048:/dev/i2c-15:0x36`; `auto` = the bus that has the touch controller, a `<bus>-0048` entry of `/sys/bus/i2c/devices`) reads a MAX17048 fuel gauge over i2c-dev: percent (SOC), voltage (VCELL), state from CRATE (beyond +/-0.5 %/h; Full at 99 % or more otherwise), device name `max17048`, no power, minutes or health; a bad VERSION register or any I/O error is no battery. Test hooks: `$APPLAUNCH_GAUGE_FILE` (registers read from a regular file, byte offset = register), `$APPLAUNCH_I2C_SYSFS_ROOT`. `cp0_backlight_write` clamps to 0..max.

`include/cp0_capabilities.h` (report 030; no service, plain C) says what the board has, at run time: `cp0_caps_probe(&caps, server_timeout_ms)` fills the battery (the `power_supply` rule above), the backlight (`cp0_caps_backlight()`: `APPLAUNCH_BACKLIGHT` `gpio:`, `sysfs:` or `none` wins, else the kernel's preferred device of `/sys/class/backlight`, firmware then platform then raw; `max_brightness` 1 is on/off, more is levels; `writable`) and the sound output (a non-HDMI ALSA card of `/proc/asound/cards` with a playback PCM and a playback volume among Master, Speaker, PCM, Headphone, found with `amixer -c N`; else, when `server_timeout_ms >= 0`, a sound server's sink from `pactl list short sinks` other than `auto_null` and HDMI ones, a Bluetooth speaker included). Each is `CP0_CAP_PRESENT`, `CP0_CAP_ABSENT`, or `CP0_CAP_NOT_SET_UP` with a reason in `note_*` when the board profile names it (`APPLAUNCH_HINT_BATTERY`, `APPLAUNCH_HINT_BACKLIGHT`, `APPLAUNCH_HINT_SOUND`). The sound probe runs programs: call it as a page opens, not per frame. `cp0_caps_run()` runs a program with a timeout and captures its output. Test hooks: `$APPLAUNCH_BACKLIGHT_ROOT`, `$APPLAUNCH_ASOUND_ROOT`, `$APPLAUNCH_AMIXER`, `$APPLAUNCH_PACTL`. With no `APPLAUNCH_BACKLIGHT`, `cp0_backlight_profile_kind()` follows the same detection (a levels device named `backlight` keeps the default path; `CP0_BACKLIGHT_KIND_NONE` when there is none: every backlight read and write fails); the SDL simulator keeps the default. `cp0_time_set` requires `YYYY-MM-DD HH:MM:SS`; manual RTC persistence requires NTP to be disabled. `cp0_time_ntp_get/set` controls NTP.

Other C functions read Ethernet/default network information, account information, time text and desktop execution safety.

### App contract reader (`include/cp0_app_contract.h`)

Public since task 014 P5, for apps the launcher starts. Pure C99 + POSIX, no LVGL and no cp0 runtime: an app may copy `include/cp0_app_contract.h` + `src/cp0_app_contract.c` with `include/cp0_ui_metrics.h` + `src/cp0_ui_metrics.c` (class names, token fallback), and `src/cp0/cp0_fb_output.{h,c}` to draw on a rotated or 16 bpp framebuffer.

```c
int cp0_app_env_read(cp0_app_env_t *out);                         /* 0: started by a contract-1 launcher, -1 otherwise */
int cp0_app_state_path(const char *file, char *buf, size_t size); /* APPLAUNCH_STATE_DIR, XDG_RUNTIME_DIR/applaunch, /tmp */
int cp0_app_screen_read(const char *path, cp0_app_screen_t *out); /* NULL = default path; parse: cp0_app_screen_parse */
int cp0_app_screen_compute(int w, int h, int rot, int ppmm_x100, cp0_app_screen_t *out); /* no file: same numbers */
int cp0_app_input_read(const char *path, cp0_app_input_t *out);   /* parse: cp0_app_input_parse */
const char *cp0_app_mode_name(cp0_app_mode_t mode);               /* "compat", "fullscreen", ""; parse: cp0_app_mode_parse */
const char *cp0_app_vkb_name(cp0_app_vkb_t vkb);                  /* "auto", "off", "force", "zone"; parse: cp0_app_vkb_parse */
int cp0_app_osk_allowed(const cp0_app_input_t *in, int64_t now_mono_s); /* the shared on-screen keyboard rule */
int64_t cp0_app_monotonic_s(void);
```

The readers return 0 or -1 and always fill `out` (cleared on failure); unknown keys are ignored. `cp0_ui_osk_policy_allows()` calls the same `cp0_app_osk_rule()`, so apps and the launcher decide alike. Variables, file keys, failure modes and the stability promise: [`APP-CONTRACT.md`](APP-CONTRACT.md).

### Board facts and requests to the launcher (`include/cp0_app_contract.h`, `include/cp0_app_client.h`)

Report 035; contract text in [`APP-CONTRACT.md`](APP-CONTRACT.md) sections 5b, 5c and 14. Plain C99 + POSIX, no LVGL, copy-ready like the contract reader.

```c
/* board.state: board, arch, RAM, battery, backlight, sound (and its kind), the verbs launcher.sock answers here, and
   (launcher 0.10.1) bt_audio (the sound stack that owns the BlueZ endpoints), bt_hfp, bt_le_audio */
int cp0_app_board_read(const char *path, cp0_app_board_t *out);   /* NULL = default path; -1 = nothing to assume */
int cp0_app_board_has_request(const cp0_app_board_t *board, const char *verb);
/* status.state gained volume (-1 = no sound), mute, brightness_pct (-1 = no backlight) in cp0_app_status_t,
   then (2026-10-30) ssh (incoming SSH connections, 0 = none) and ssh_act (0|1),
   then (launcher 0.10.1) bt_audio_dev (the paired Bluetooth audio devices, the last key) */
int cp0_app_status_read(const char *path, cp0_app_status_t *out); /* NULL = default path; 0 good feed (the pid is alive), -1 none */
int cp0_app_bt_audio_dev_get(const cp0_app_status_t *s, int i, cp0_app_bt_audio_dev_t *out); /* bt_audio_dev entries, -1 after the last */

/* launcher.sock: one request line, one reply line; 0 "ok ...", 1 "err ...", -1 no service / timeout (200 ms default) */
int cp0_app_client_call(const char *line, char *reply, size_t size, int timeout_ms);
int cp0_app_beep(const char *name);     /* NULL = "notify"; 1 = "err nosound" (board.state sound=0) */
int cp0_app_toast(const char *text);    /* shown on the launcher's toast when the launcher is in front */
int cp0_app_backlight(int on);             /* 0 = backlight fully off, nonzero = back; not saved; 1 = err busy / absent (board.state requests= has no "screen"); the launcher restores it by itself when the app hides, exits or dies; waits up to CP0_APP_BACKLIGHT_TIMEOUT_MS = 1500 ms (beep and toast: 200 ms) */
/* The launcher's clipboard (launcher.sock `clipboard`, APP-CONTRACT section 14): one UTF-8 text, 1 to CP0_APP_CLIPBOARD_MAX = 4096 bytes, memory only, forgotten 10 minutes after the last set.
 * 0 CP0_APP_CLIPBOARD_OK, 1 REFUSED (err bad / size / limit), 2 UNSUPPORTED (err unknown: a launcher without the verb), -1 NOSERVICE (no socket, timeout). A UI thread passes about 100 ms. */
int cp0_app_clipboard_set(const char *text, size_t len, int timeout_ms);
int cp0_app_clipboard_get(char *buf, size_t size, size_t *len, int timeout_ms); /* OK with *len == 0: empty or expired */
int cp0_app_clipboard_clear(int timeout_ms);
```

Unset fields of `cp0_app_board_t` are `-1` / `""`; a missing, stale or older-launcher file makes the reader return `-1`, and the app hides what depends on it. The client never blocks longer than its timeout and prints nothing; call it from a worker thread, not the LVGL thread. `cp0_app_backlight` is the one call with a longer wait (1500 ms): the launcher answers `screen` on its UI loop, which a slow board (Pi Zero 2 W) or a frame being drawn can keep busy for more than 200 ms, so it may block that long and must not be called from the UI thread's hot path (use a worker, or accept the short wait); a nonzero return means refused (`1`) or no answer (`-1`, the request may still be carried out). Command line: `cyberdeckzero-ctl` (`projects/APPLaunch/pizero2w/ctl`) is the same client as a command. The launcher's side is `cp0_board_state.{h,c}` (writer of the file, launcher only) and `projects/APPLaunch/main/ui/app_request*.{hpp,cpp}` (server, protocol, limits).

### Lifecycle helper (`include/cp0_app_lifecycle.h`)

The app side of the multitasking protocol (hide, show, close, `ack <n>`), plain C99 + POSIX, no LVGL; the rules are in [`APP-CONTRACT.md`](APP-CONTRACT.md) section 13.

```c
int  cp0_app_lifecycle_init(cp0_app_lifecycle_t *lc, const cp0_app_lifecycle_ops_t *ops, void *ctx);   /* from APPLAUNCH_LIFECYCLE / APPLAUNCH_CONTROL_FD; 1 = active */
int  cp0_app_lifecycle_attach(cp0_app_lifecycle_t *lc, int fd, const cp0_app_lifecycle_ops_t *ops, void *ctx); /* a socket the caller has (tests) */
int  cp0_app_lifecycle_service(cp0_app_lifecycle_t *lc);          /* every turn of the main loop; messages handled, -1 launcher gone */
int  cp0_app_lifecycle_send(cp0_app_lifecycle_t *lc, const char *msg); /* "home" or "switcher" */
void cp0_app_lifecycle_close(cp0_app_lifecycle_t *lc);
void cp0_app_lifecycle_keys_shown(cp0_app_lc_keys_t *k);          /* after a show */
int  cp0_app_lifecycle_key_drop(cp0_app_lc_keys_t *k, int hidden, uint32_t code, int state, int alt); /* 1 = drop the key */
```

### Map engine (`include/cp0_map.h`; `CONFIG_CP0_LVGL_MAP`; report 054 section 3.7, report 055)

The non-LVGL core of the map engine that Deck Atlas and, later, Mesh Hop link (task 1 of Deck Atlas 0.1). Compiled from `src/map/` only when the app's configuration sets `CONFIG_CP0_LVGL_MAP=y` (Kconfig, default `n`; the SConstruct then adds `-DCONFIG_CP0_LVGL_MAP=1` and links `-ldl -lm`): the launcher and apps that draw no map carry none of it. Plain C11 + POSIX, no LVGL, no global state, C++-compatible headers, opaque handles. Every call that can fail returns `CP0_MAP_OK` (0) or a negative `CP0_MAP_E_*` code; `cp0_map_strerror(code)` gives a short English text. `CP0_MAP_E_NO_TILE` is the normal answer for a tile an archive does not have; `CP0_MAP_E_ARCHIVE_MISSING` means the archive file is gone (a USB stick pulled) and the next call tries again; `CP0_MAP_E_SQLITE_MISSING` ("SQLite library missing (install libsqlite3-0)") means `libsqlite3.so.0` could not be loaded, so MBTiles do not work while PMTiles still do. Headers: `cp0_map_common.h` (codes, formats, boxes, byte buffers, progress), `cp0_map_geo.h`, `cp0_map_tile.h`, `cp0_map_archive.h`, `cp0_map_source.h` (online source rules, task 3), `cp0_map_store.h`, `cp0_map_overlay.h`, `cp0_map_fetch.h` (fetch clients, task 3); `cp0_map.h` includes them all.

```c
/* geometry: pure, any thread (world pixels of 256 px web tiles; XYZ tiles; MBTiles rows are TMS) */
void   cp0_map_latlon_to_world_px(double lat, double lon, int zoom, double *x, double *y);
void   cp0_map_world_px_to_latlon(double x, double y, int zoom, double *lat, double *lon);
double cp0_map_metres_per_px(double lat, int zoom, float scale);   /* ground metres per screen px at display scale */
int    cp0_map_latlon_to_tile(double lat, double lon, int zoom, uint32_t *x, uint32_t *y);
int    cp0_map_tile_bbox(int zoom, uint32_t x, uint32_t y, cp0_map_bbox_t *out);
uint32_t cp0_map_tms_row(int zoom, uint32_t y);                     /* 2^z - 1 - y, both ways */
int    cp0_map_scalebar(double metres_per_px, int max_px, cp0_map_units_t units, cp0_map_scalebar_t *out); /* 1-2-5 */
float  cp0_map_choose_scale(int ppmm_x100);                         /* 1, 1.5 or 2 from the panel density */
float  cp0_map_resolve_scale(float requested, int ppmm_x100);       /* 0 = Auto, else snapped */

/* decoded tiles: thread-safe decode, RGB565 (default) or ARGB8888; scalers without allocation; a mutex-guarded LRU */
int  cp0_map_decode_tile(const uint8_t *data, size_t len, cp0_map_pixfmt_t pixfmt, int scale_x2, cp0_map_image_t **out);
int  cp0_map_scale_rgb565(const uint16_t *src, int sw, int sh, int src_stride, int scale_x2,
                          int dx, int dy, int dw, int dh, uint16_t *dst, int dst_stride);
cp0_map_cache_t *cp0_map_cache_new(size_t budget_bytes);            /* 0: from board.state ram_mb */
const cp0_map_image_t *cp0_map_cache_get(cp0_map_cache_t *c, const cp0_map_tile_key_t *key);   /* pinned */
int  cp0_map_cache_put(cp0_map_cache_t *c, const cp0_map_tile_key_t *key, cp0_map_image_t *img,
                       const cp0_map_image_t **pinned);
void cp0_map_cache_release(cp0_map_cache_t *c, const cp0_map_image_t *img);

/* one archive, read-only: MBTiles (SQLite loaded at run time) or PMTiles v3 (pread, gzip directories) */
int  cp0_map_archive_open(const char *path, cp0_map_archive_t **out);
int  cp0_map_archive_info(const cp0_map_archive_t *a, cp0_map_archive_info_t *out);
int  cp0_map_archive_get_tile(cp0_map_archive_t *a, int z, uint32_t x, uint32_t y, cp0_map_buf_t *out,
                              cp0_map_format_t *fmt);
void cp0_map_archive_close(cp0_map_archive_t *a);

/* the shared store ($XDG_DATA_HOME/cyberdeckzero/maps/): records, imports, lookup across archives */
int  cp0_map_store_open(const cp0_map_store_cfg_t *cfg, cp0_map_store_t **out);
int  cp0_map_store_sources(cp0_map_store_t *s, cp0_map_source_info_t *out, int max);    /* archives, then sources */
int  cp0_map_store_import_ex(cp0_map_store_t *s, const char *path, const cp0_map_import_opts_t *opts);
int  cp0_map_store_import(cp0_map_store_t *s, const char *path, int copy, cp0_map_progress_cb cb, void *user);
int  cp0_map_store_remove(cp0_map_store_t *s, const char *archive_id);
int  cp0_map_store_get_tile(cp0_map_store_t *s, const char *id, int z, uint32_t x, uint32_t y, cp0_map_buf_t *out,
                            cp0_map_tile_meta_t *meta);                  /* id NULL: the first archive that has it */
cp0_map_cache_t *cp0_map_store_ram_cache(cp0_map_store_t *s);
void cp0_map_store_close(cp0_map_store_t *s);
```

**Display scale.** Web tiles are drawn for about 3.8 px/mm; `cp0_map_choose_scale()` takes the panel density (`APPLAUNCH_SCREEN_PPMM`, `screen.state` `ppmm`) and returns the nearest of 1x / 1.5x / 2x to `ppmm / 3.8` (below 4.75 px/mm 1x, below 6.65 px/mm 1.5x, else 2x): zero8 and the Pi 3A+ 3.5" panel (6.3 px/mm) 1.5x, every other board 2x (the table is in `cp0_map_geo.h`). The Settings override is `0` (Auto), 1, 1.5 or 2 (`cp0_map_scale_parse()` / `cp0_map_scale_name()`: "auto", "1x", "1.5x", "2x"). The scalers take the scale as half-steps (`cp0_map_scale_x2()`: 2, 3, 4): 2x is nearest; 1.5x is the fixed-phase path (every 2 source pixels give 3, weights 1/3 and 2/3 as 85 and 171 of 256, rounded, horizontal then vertical; the exact rule is in `cp0_map_tile.h`); both write any destination rectangle of the magnified tile and allocate nothing.

**Decode and the RAM cache.** `cp0_map_decode_tile()` uses the engine's own stb_image 2.30 (PNG + JPEG, built `STB_IMAGE_STATIC`: no `stbi_*` symbol leaves the engine), refuses sides over 1024 px and stops a decode past 24 MiB of its own buffers; RGB565 output composites transparency over white. The cache counts pixel bytes against its budget and never holds more: a hit is returned pinned and stays valid until `cp0_map_cache_release()` even if evicted; a put that cannot fit because everything else is pinned returns `CP0_MAP_E_FULL` and the caller keeps its image. Default budget from `board.state` `ram_mb` (`cp0_app_board_read()`; without a live launcher, `sysconf`): 8 MiB below 768 MB (64 tiles of 256 px RGB565, the 25 MB rule on the Zero 2 W), 24 MiB below 3 GB, 48 MiB above. Mesh Hop passes its own (3 MiB) as `ram_cache_bytes`.

**Archives.** MBTiles 1.3 (a `tiles` table or mbutil's view, TMS rows flipped to XYZ) are opened read-only with a 256 KiB SQLite page cache and no mmap; SQLite is `dlopen("libsqlite3.so.0")` once per process (`$CP0_MAP_SQLITE_LIB` names another file, for tests), so an app that enables the engine lists `libsqlite3-0` in its `depends`. PMTiles v3 are read with `pread()` only (report 055: mmap counts the archive in VmRSS), directories with no or gzip compression, leaves, run lengths. Each `get_tile` checks that the path still names the opened file: when it is gone the answer is `CP0_MAP_E_ARCHIVE_MISSING` and the handle closes; the next call reopens it when it is back (and a replaced file is reopened). One archive handle is used from one thread at a time.

**Store.** Layout, record keys and import rules are in `cp0_map_store.h`: `archives/<id>.conf` (one key=value record per imported archive, with the note "user supplied: terms are the importer's responsibility"), `archives/<id>.mbtiles|.pmtiles` (copies and converted folders), `sources/<id>.conf` (online source records and the user's switches, below), `sources/<id>.key` (API keys, mode 0600), `tiles/<id>.mbtiles` (a source's persistent viewing cache), `tiles/<id>.lock` (its writer lock) and `state/<id>.state` (a provider's day, request count and pauses). `cp0_map_store_import_ex()` copies an MBTiles / PMTiles file into the store (progress in bytes) or registers it in place (a USB stick: listed with state `CP0_MAP_E_ARCHIVE_MISSING` while the stick is out), and converts a `z/x/y` tile folder (`.png`, `.jpg`, `.jpeg`, `.png.tile` and extensionless names; formats from the bytes; TMS folders with a `tilemapresource.xml` flipped; `metadata.json` name and attribution used) into one new MBTiles: rollback journal, 256 tiles per transaction, a `cancel` flag, and a resume that skips the rows of an interrupted conversion of the same folder. Imported archives are never evicted; `cp0_map_store_remove()` deletes the record and the store's own file, never an in-place file. A converted folder's `bounds`, `minzoom` and `maxzoom` are the union over all its zooms and its record keeps one `zoom_extent=z,x0,y0,x1,y1` line per zoom, so the lookup across all archives (`cp0_map_store_get_tile(store, NULL, ...)`, the widget's "all" source) tests each zoom on its own; archives without those lines (copied or in-place files, folders converted before 2026-11-07, whose bounds cover the deepest zoom only) keep the declared bounds rule: import such a folder again to get the lines. Remove and import drop the RAM-cached tiles of the "all" view as well as the archive's own, and an open widget reloads its view. `cp0_map_source_info_t` also carries `tiles`, `imported` (Unix time), `source_path` and `has_zoom_extents` for archives. Vector and WebP archives are refused (`CP0_MAP_E_UNSUPPORTED`). `cfg.read_only = 1` (a second app) lists and reads but never writes. Every store call is thread-safe; an import holds the store's lock only to register its result, so run it on a worker and keep drawing.

**The widget (`include/cp0_map_widget.h`, overlay data in `include/cp0_map_overlay.h`).** An LVGL object over a store, on the LVGL thread:

```c
lv_obj_t *cp0_map_create(lv_obj_t *parent, cp0_map_store_t *store);     /* the parent's size; every archive */
int   cp0_map_set_source(lv_obj_t *map, const char *source_id);          /* NULL = every archive; sets the zooms */
void  cp0_map_set_center(lv_obj_t *map, double lat, double lon);
void  cp0_map_get_center(lv_obj_t *map, double *lat, double *lon);
void  cp0_map_set_zoom(lv_obj_t *map, int zoom);                        /* the source's zooms + 1 over-zoom */
void  cp0_map_set_scale(lv_obj_t *map, float scale);                    /* 0 = automatic from the panel density */
void  cp0_map_pan_px(lv_obj_t *map, int dx, int dy);                    /* as a finger drag */
void  cp0_map_set_position(lv_obj_t *map, const cp0_map_fix_t *fix);    /* dot, accuracy circle, heading; NULL hides */
cp0_map_layer_t *cp0_map_add_markers(lv_obj_t *map, const char *name);
int   cp0_map_markers_set(cp0_map_layer_t *l, const cp0_map_marker_t *m, int n); /* node, repeater, room, waypoint */
cp0_map_layer_t *cp0_map_add_track(lv_obj_t *map, const char *name);
int   cp0_map_track_append(cp0_map_layer_t *l, double lat, double lon);
void  cp0_map_layer_show(cp0_map_layer_t *l, int on);
void  cp0_map_on_tile(lv_obj_t *map, cp0_map_tile_cb cb, void *user);   /* loaded / no tile / archive missing */
/* the centre or zoom changed (a drag, key, zoom, set_*), at most once per 40 ms tick; none for a scale change */
typedef void (*cp0_map_view_cb)(void *user, double lat, double lon, int zoom);
void  cp0_map_on_view_change(lv_obj_t *map, cp0_map_view_cb cb, void *user);
int   cp0_map_handle_key(lv_obj_t *map, uint32_t key_code, uint32_t mods);
```

It draws the visible tiles (RGB565) from the store's RAM cache in its own `LV_EVENT_DRAW_MAIN`, allocating nothing per frame; a tile not loaded yet shows its parent magnified (when cached) or a neutral grid, a missing in-place archive a message strip over the grid. One tile-load thread per widget (`src/map/cp0_map_loader.c`) reads, decodes and scales the visible tiles and a ring of one tile around them, the view's centre first; a new view replaces its queue. A 40 ms LVGL timer collects the loaded tiles, redraws their area only, calls `cp0_map_on_tile()` and redraws a moving view at most 20 times a second (1 s when idle); the LVGL thread never waits on I/O. Tiles are scaled once, on the loader: 256 px tiles to the display scale (1x / 1.5x / 2x), 512 px tiles to half of it (`cp0_map_resample_rgb565()`: 0.5x / 0.75x / 1x), an over-zoom tile from its parent's quadrant (2x / 3x / 4x). The automatic display scale is `cp0_map_choose_scale(cp0_ui_metrics_get()->ppmm_x100)`. Its own controls are laid out inside its rectangle (`src/map/cp0_map_view.c`): the zoom pair at the right edge centred vertically and the locate button above it (while a fresh fix is set), each a plate of at most 15 % of the widget's shorter side drawn in a touch square of the TARGET token (neighbours' squares never overlap); the scale bar bottom left (1-2-5 steps, metric or imperial, `cp0_map_set_units()`); the attribution bottom right in the caption font (a row higher, left of the buttons, cut with dots, when it does not fit; the builtin fonts have no copyright sign, so "©" becomes "(C)"); "overzoom" at the top left. Marker labels show from `CP0_MAP_LABEL_ZOOM` (14) and for the selected marker, placed greedily beside their glyph and never over another label or a control. Tracks are simplified per zoom (Douglas-Peucker, 0.75 px). Limits: `CP0_MAP_MARKERS_MAX` 2000 markers per layer, `CP0_MAP_TRACK_POINTS_MAX` 20000 points per track, `CP0_MAP_LAYERS_MAX` 8 layers. Colours: the shell palette of `cp0_ui_list.h` (dark plates, white text, the accent blue for the position and focus), day mode only.

Input: touch drag pans, a double tap zooms in at the point, a tap on a control acts. Keys reach it while it has the focus of its LVGL group: it reads the toolkit's `LV_EVENT_KEYBOARD` on its screen (for Shift and the physical keys; it ignores `LV_EVENT_KEY`) or the app passes them to `cp0_map_handle_key()`: arrows (and the deck's F / X / Z / C aliases) pan by 1/8 of the view, with Shift by 1/2; `=` / keypad `+` / Page Up zoom in; `-` / keypad `-` / Page Down zoom out; Home centres on the fix. A mouse or trackpoint arrives as keys (pointer navigation), so its wheel pans. The widget uses its object's user data. For scripted tests: `cp0_map_wait_idle()` (blocks until the view's tiles are in) and `cp0_map_control_area()`; the render harness scenes `map_widget`, `p320_map` and `pda_map` draw it at 640x480, 480x320, 320x480 and 480x800 over synthetic tiles (`tests/render/src/harness_map.cpp`).

**Online sources and the persistent viewing cache (task 3; `include/cp0_map_source.h`, `cp0_map_store.h`, `cp0_map_fetch.h`).** Decided by the owner (report 054 D3, D10): the OSM Foundation's tile servers (tile.openstreetmap.org, the OSMF vector server) are never used, in no default, no option and no record; three opt-in sources ship as records built into the toolkit; the viewing cache stays on the SD card after the app quits, holds only tiles a user viewed, and nothing is ever fetched ahead of the view.

```c
/* records, rules (pure, any thread) */
int  cp0_map_source_check_url(const char *url_template);           /* HTTPS only (http to 127.0.0.1 / localhost / [::1]),
                                                                       never an OSMF host, {z} {x} {y} [{key}] */
int  cp0_map_user_agent(char *buf, size_t size, const char *app_id, const char *version);
/* the store: switches, keys, network, cap, statistics (any thread) */
int  cp0_map_source_set_enabled(cp0_map_store_t *s, const char *id, int on);
int  cp0_map_source_set_key(cp0_map_store_t *s, const char *id, const char *key);    /* sources/<id>.key, 0600 */
int  cp0_map_source_clear_key(cp0_map_store_t *s, const char *id);
int  cp0_map_source_set_daily_cap(cp0_map_store_t *s, const char *id, uint32_t cap); /* lower only */
int  cp0_map_store_set_network(cp0_map_store_t *s, int on);         /* off: caches and archives only */
int  cp0_map_store_set_cap(cp0_map_store_t *s, uint64_t bytes);      /* 0: min(512 MiB, 10 % of free space) */
int  cp0_map_store_cache_stats(cp0_map_store_t *s, cp0_map_store_stats_t *out); /* RAM, disk, cap, per source */
int  cp0_map_store_clear_cache(cp0_map_store_t *s, const char *source_id);       /* NULL: every source */
int  cp0_map_store_flush(cp0_map_store_t *s);                        /* commit now (also on close) */
int  cp0_map_store_download(cp0_map_store_t *s, const char *id, const cp0_map_bbox_t *box, int zmin, int zmax,
                            cp0_map_progress_cb cb, void *user);     /* 0.2: CP0_MAP_E_REFUSED / _NOT_IN_VERSION */
/* a viewer's wishes: the visible tiles it lacks (one thread per client; never blocks) */
int  cp0_map_client_new(cp0_map_store_t *s, cp0_map_client_t **out);
int  cp0_map_client_view(cp0_map_client_t *c, const char *source_id, const cp0_map_tile_id_t *tiles, int n);
int  cp0_map_client_poll(cp0_map_client_t *c, cp0_map_tile_event_t *out, int max); /* FETCHED / REFUSED / FAILED */
void cp0_map_client_free(cp0_map_client_t *c);
```

*Records and the policy model.* A source record is `sources/<id>.conf` (key=value, `v=1`; keys in `cp0_map_source.h`): `title`, `url` (`{z}/{x}/{y}`, `{key}`), `format`, `tile_px`, `minzoom`, `maxzoom`, `attribution`, `licence`, `note`, `enabled` and the policy flags `viewing_cache`, `bulk_ok`, `max_parallel` (default 2, at most 4), `daily_cap` (requests per local day, any answer counts), `needs_key`, `user_agent_required`, `min_request_interval_ms`, plus `blocked_hashes` / `blocked_sizes` (pictures a provider is known to send instead of tiles). The shipped records are in `src/map/cp0_map_source.c`; a user file with a shipped id can only switch it and make it stricter (lower caps, fewer zooms, a longer interval, flags off): its URL, attribution and looser values are ignored. A user record on a shipped provider's host (another Thunderforest style) gets that record's flags as ceilings and its attribution, uses its key when it has none, and shares its daily count and pauses. An app's `cfg.sources_dir` records are overlaid by the store's own file of the same id (its keys win). A record the rules refuse (plain http, an OSMF host, user info in the URL, `{key}` missing where a key is needed) is listed with state `CP0_MAP_E_REFUSED` and never fetches. `cp0_map_source_info_t` (the listing) carries the policy in force, `enabled`, `has_key` (never the key), `fetches_today`, `cache_tiles`, `until` and the source's `state`: `CP0_MAP_OK` or why it does not fetch now (`_DISABLED`, `_NO_KEY`, `_OFFLINE`, `_CURL_MISSING`, `_NO_USER_AGENT`, `_READ_ONLY`, `_BLOCKED`, `_CAP_REACHED`, `_BACKOFF`, `_NETWORK`, `_CACHE_FULL`, `_REFUSED`); its cached tiles are read in every state.

*Shipped records (all off until the user switches them on, and the keyed ones until a key is set; URLs from each provider's documentation, not contacted while this was written).*

| Id | URL | Terms (report 054) | Flags | Attribution shown | Note |
|---|---|---|---|---|---|
| `opentopomap` | `https://tile.opentopomap.org/{z}/{x}/{y}.png`, z0-17 | apps allowed if the small server is not overloaded, no mass downloads; style CC-BY-SA (2.2 [OTM]) | viewing cache, no area download, 2 at once, 200 ms apart, 2,000 a day (no number from the provider: a day of normal use, 054 2.7), no key | Map data: © OpenStreetMap contributors, SRTM \| Map style: © OpenTopoMap (CC-BY-SA) | **unverified: check before enabling** its caching headers (054 section 10) |
| `thunderforest` | `https://tile.thunderforest.com/outdoors/{z}/{x}/{y}.png?apikey={key}`, z0-22 | "tiles may be cached in-browser and on-device for offline use"; area download only on paid plans; free Hobby key 150,000 tiles a month (2.2 [TF-terms], [TF-price]) | viewing cache, no area download, 2 at once, 5,000 a day, the user's own key | Maps © Thunderforest, Data © OpenStreetMap contributors | **unverified: check before enabling** the offline-caching term for an app's cache and its caching headers (054 section 10) |
| `geoapify` | `https://maps.geoapify.com/v1/tile/osm-bright/{z}/{x}/{y}.png?apiKey={key}`, z0-20 | "you can cache, store, and redistribute the generated map tiles"; free plan 3,000 credits a day at 0.25 a tile; attribution mandatory on the free plan (2.2, 12.4 [Geoapify-*]) | viewing cache, area download allowed (phase 0.2, `cp0_map_store_download()` answers `CP0_MAP_E_NOT_IN_VERSION`), 2 at once, 100 ms apart, 12,000 a day, the user's own key | Powered by Geoapify \| © OpenMapTiles © OpenStreetMap contributors | **unverified: check before enabling** its caching headers and the free plan's request rate (054 12.5) |

*Fetching (`src/map/cp0_map_fetch.c`, `cp0_map_http.c`).* A pool of at most 4 threads (started only when the network is on), one libcurl handle each; libcurl (`libcurl.so.4`, Debian's `libcurl4t64`, the boards' TLS stack) is opened with `dlopen` as the Home Assistant app does, so the toolkit links nothing new; without it the sources say `CP0_MAP_E_CURL_MISSING` ("network unavailable: library missing (install libcurl4t64)"). An app with online sources lists `libcurl4t64, ca-certificates` (and `libsqlite3-0`) in its `depends`. Every request carries `cfg.user_agent` (`<app-id>/<version> (+https://github.com/OSRdesign/cyberdeck-zero-apps)`; none, or a library default, refuses fetching), connect timeout 5 s, total 15 s, no signals; redirects are followed by the engine (at most 3), each target checked like a template (HTTPS, never an OSMF host); at most 2 MB per answer; a 200 must be `image/png` or `image/jpeg` with matching bytes; TLS checks are libcurl's defaults. A worker takes the next wanted tile within the provider's `max_parallel`, `min_request_interval_ms`, daily cap and pauses, checks the viewing cache first (fresh: answered without a request; a 404 remembered: the same), sends `If-None-Match` / `If-Modified-Since` for a stale one (304 refreshes it), stores what comes back and tells the clients that want it (one request per tile whatever the number of clients). A tile that leaves every client's list is dropped before it is asked, and a request on the wire for it is cancelled. 429 / 503 pause the provider for `Retry-After` (60 s without one, at most 1 h; `CP0_MAP_E_BACKOFF`); five network or server errors in a row pause it 30 s, doubling to 1 h (`CP0_MAP_E_NETWORK`); a failing tile is retried no sooner than 5 s, doubling to 1 h. Keys are read from their files (made 0600 first if a user loosened them), never logged: every message (`cfg.log`, default stderr) shows URLs with the key as `***` and is scrubbed of every key the store knows.

*The three guards (054 2.7).* Blocked picture: when the same bytes come back for 4 different tiles within 2 minutes (2 when the size is in the record's `blocked_sizes`, at once when the hash is in `blocked_hashes`) and the picture is not one plain colour (open sea), the provider is paused 1 h (`CP0_MAP_E_BLOCKED`, written to its state file, so a restart keeps it), the bytes are not stored and the copies already stored are removed, and the event is logged without the key. Missing tiles: 404 / 410 answers go to the cache file's `cp0_missing` table for 24 h and are not asked again (restarts included). Daily cap: at `daily_cap` requests the provider stops until local midnight (`CP0_MAP_E_CAP_REACHED`, `until` = midnight); the count is kept in `state/<group>.state` (written at most every 5 s and at once when the cap or a pause is reached), so a restart does not reset it; a user may lower the cap, never raise it above the shipped value.

*The viewing cache (`src/map/cp0_map_vcache.c`).* One MBTiles 1.3 file per source, `tiles/<id>.mbtiles`, that other tools open (metadata, `tiles` in TMS rows with its unique index), plus the engine's `cp0_tile_state` (size, fetch time, expiry, last use, hash, ETag, Last-Modified) and `cp0_missing` tables. One writer per file: the first app that opens the store read-write takes `tiles/<id>.lock` (`flock`) for every source and is the only one that writes it and fetches for it; a second app (or `cfg.read_only`) reads it (`CP0_MAP_E_READ_ONLY` for fetching) and follows the writer's state files. Writes go through a bounded queue to a cache-writer thread: a commit every 32 tiles or 2 s after the first uncommitted one, rollback journal (no WAL, report 055), `synchronous=NORMAL`, `auto_vacuum=INCREMENTAL`; queued tiles are readable at once, `cp0_map_store_flush()` and `cp0_map_store_close()` commit the rest, and a writer killed mid-commit leaves a valid file with whole batches (the tests abort and SIGKILL one). Freshness: `Cache-Control: max-age` (minus `Age`), else `Expires` minus `Date`, else 7 days, clamped to 1 h .. 30 days (`CP0_MAP_FRESH_*`); `no-store` tiles, and every tile of a source whose `viewing_cache` is off, are kept in a small RAM ring only. An expired tile is still shown (`cp0_map_tile_meta_t.stale`, a LOADED event with `stale`) and revalidated when the network is on; offline or on errors it simply stays. Cap: `cfg.cache_cap_bytes` / `cp0_map_store_set_cap()`, default the smaller of 512 MiB and 10 % of the free space of the store's file system counted without the caches themselves (so the cap does not shrink as the cache grows); over it the least recently used tiles of all the viewing caches go (last use written at most once a day per tile), down to 90 % of the cap, and a lower cap shrinks the files at once; imported archives live in `archives/` and are never seen by eviction or `cp0_map_store_clear_cache()`. Below 64 MiB of free space, or for a minute after a failed write, the cache stops growing (`CP0_MAP_E_CACHE_FULL`: nothing is fetched, the cache is still read). `cp0_map_store_cache_stats()` reports the RAM cache, the cache files' bytes, the cap (and whether it is the default), disk hits and misses, tiles and stale tiles, today's requests, the store's state and, per source, state, pause end, writer, tiles, stale, bytes, today's count and cap, and fetched / not modified / missing / failed / refused counts since the store was opened.

*The widget with an online source.* The loader only reads the store (the viewing cache, uncommitted tiles included); the visible tiles it did not find, or found stale, go to the store's fetch pool through the widget's own client (`cp0_map_view_fetch_tiles()` takes the visible slots only, never the ring of one tile around the view, and an over-zoom view asks for the parent); a FETCHED event makes the widget load that tile again (the old picture stays until the new one is in), a 404 is not asked again by the view, and `cp0_map_on_tile()` receives the fetch events too (`kind` FETCHED / REFUSED / FETCH_FAILED). While the source does not fetch, the widget shows why in its message strip across the top, in amber (the missing-archive message stays red): "Offline: saved tiles only", "Daily tile limit reached: saved tiles only", "Source paused by the server: saved tiles only", "Server busy: retrying later", "No connection: saved tiles only", "This source needs an API key", "Source switched off: saved tiles only", "Network library missing (libcurl4t64)", "Another app updates this map: saved tiles only", "Map cache full: saved tiles only". The source's attribution is drawn in the corner like an archive's. Render scenes: `map_widget`, `p320_map` and `pda_map` end with an online source over saved tiles, offline and without its key.

**Extension points.** Phase 0.2: the area download (`cp0_map_store_download()`, Geoapify only, with its count, size, rate limit, resume and the daily cap; whether downloaded tiles count against the cache cap is to be settled then). Tests: `tests/test_map_*.c` in `tests/run_tests.sh` (fixtures and their generator in `tests/fixtures/map/`); the online part in `test_map_source.c` (no network), `test_map_vcache.c` and `test_map_fetch.c` against `tests/fake_tile_server.py` (Python stdlib on 127.0.0.1: no test ever contacts a real tile server).

## Complete `cp0_signal_*` Usage

All `args` below are `std::list<std::string>` with the command at element zero. Request callbacks use `void(int code, std::string data)` unless a different signature is shown.

### Audio

- `cp0_signal_audio_play(std::string path)`: one-way playback of a path.
- `cp0_signal_audio_cap(bool enable)`: one-way start/stop capture.
- `cp0_signal_system_play(std::string name)`: play a system sound name. Register extra names first with `RegisterSystemSounds`.
- `cp0_signal_audio_setup`: `{"set_callback"}`, `{"set_waveform"}` or `{"set_waveform","0"}`, and `{"stop_play"}` set status callbacks, waveform reporting, and stop playback.
- `cp0_signal_audio_api`: `PlayFile path`, `Play asset`, `PlayPause`, `PlayContinue`, `PlayEnd`, `Cap`, `CapPause`, `CapContinue`, `CapEnd`, `CapFileSave path`, `SetCallback`, `VolumeRead`, `VolumeWrite 0..100`, `MuteRead`, `MuteToggle`, `SetSystemSoundNames [up to 3 names]`, `RegisterSystemSounds [1..32 names]`, `SystemSoundPlay 0..2`, `SystemSoundSuspend`, `SystemSoundPrepare`, and `SystemSoundEnable [0|1/on/off...]`. `Play` resolves a separator-free name as a resource; `PlayFile` uses the supplied path. Errors are negative codes with text. On the device, `VolumeRead`, `VolumeWrite`, `MuteRead` and `MuteToggle` use `pactl` on the default sink when a sound server answers, else the local card's playback control (`cp0_capabilities.h`) through `amixer -M` (report 030); the system sounds play through PulseAudio, else ALSA's default device.

### PTY

`cp0_signal_pty_api` commands are `Open executable [columns] [rows] [argv...]` (default 80x24, returns a numeric handle), `Read handle [max_read]` (default 4096, max 1 MiB; code is byte count), `Write handle data` (code is byte count), `Resize handle columns rows`, `CheckChild handle` (code 0 running, 1 exited; data is exit code), and `Close handle`. Handles are not PIDs. Linux children use `TERM=vt100` and may drop privileges according to `run_as_user`; teardown kills remaining children.

### Configuration

`cp0_signal_config_api` uses `$HOME/.config/cardputerzero/config.json`, up to 64 entries, 63-byte keys, and 255-byte values. Commands are `Init`, `Save`, `GetInt key fallback`, `SetInt key value`, `GetStr key fallback`, `SetStr key value`, and `SetManyAndSave key value [key value...]`. Set operations change memory; call `Save` to persist, or use the transaction command for atomic update-and-save.

### Filesystem signal: `cp0_signal_filesystem_api(args, cb)`

Commands are `Path logical_name`, `DirList path`, `DirListDetail path`, `Exists path`, `ReadFile path [max_bytes]`, `EnsureDirForUser path`, `Touch path`, `Remove path`, `WatchStart path`, `WatchPoll handle`, and `WatchStop handle`. `Exists` returns `1/0`; `WatchStart` returns a handle; directory data is line-encoded. Empty or NUL-containing paths are invalid. Unknown commands return code -2.

### Wi-Fi

Commands are `Status`, `Scan [0..32]`, `Connect ssid [password]`, `ConnectHidden ssid [password]`, `Disconnect`, `ProfileForget ssid`, `ProfileExists ssid`, `ProfileDisconnectActive`, `RadioEnabled`, and `RadioSetEnabled on|off|1|0|true|false`. Status data is `connected:ssid:ip:signal:ethernet`. Scan data has one `ssid:signal:security:in_use:saved` record per line, with backslash, colon, LF, and CR escaped. Prefer the C wrappers for decoding.

### Bluetooth and Agent

`cp0_signal_bt_api` supports `BtStatus`, `BtList [max=16]`, `BtConnectedList [max=16]`, `BtScan [max=16]`, `BtReset`, `BtPower 0|1`, `BtAlias name`, `BtDiscoverable 0|1`, `BtDiscoveryStart`, `BtDiscoveryStop`, `BtPair address`, `BtCancelPairing address`, `BtConnect address`, `BtDisconnect address`, `BtRemove address`, and `BtDeviceAlias address name` (a known device's name, BlueZ `Device1.Alias`; the name follows the `BtAlias` rules: 1-63 bytes, no control characters). Addresses must be `XX:XX:XX:XX:XX:XX`. Status data is `powered<TAB>address<TAB>discoverable<TAB>alias`; device lines are `address<TAB>rssi<TAB>connected<TAB>paired<TAB>trusted<TAB>name`, optionally followed by four read-only BlueZ facts `<TAB>icon<TAB>class<TAB>uuids<TAB>a2dp` (`Device1.Icon`; the Class of Device as a decimal number, `0` = unknown; `Device1.UUIDs` comma separated, Bluetooth-base UUIDs as four lowercase hex digits such as `111e`; `1` when BlueZ has an A2DP `MediaTransport1` for the device). A reader accepts a line with six fields (an older backend) up to ten, and ignores what it does not know; `cp0_bt_device_t` carries the same facts (`icon`, `cls`, `uuids`, `a2dp`). The launcher turns them into the `bt_audio_dev` key of `status.state` (`docs/APP-CONTRACT.md` section 5b).

Session commands are `BtSessionInit` (returns an id), `BtSessionDeinit id`, `BtStatusGet id`, `BtConnectedListInit id`, `BtConnectedListGet id`, `BtConnectedListDeinit id`, `BtScanOn id`, and `BtScanOff id`. `BtScanOn` reports from a worker about every three seconds; stop it before destroying the session. `BtScan`, pairing, and connection operations can complete asynchronously.

`cp0_signal_bt_agent` has signature `(uint64_t id, std::string method, std::string device, std::string value, std::function<void(bool accepted, std::string text)> reply)`. It originates on a BlueZ worker thread. Marshal UI work to the LVGL/event loop, then call `reply` exactly once. `method` is `RequestPinCode`, `RequestPasskey`, `RequestConfirmation` (value: the 6-digit code), `RequestAuthorization` or `AuthorizeService` (value: the service UUID). `DisplayPasskey` (value: the 6-digit passkey) and `DisplayPinCode` (value: the PIN) are notices: BlueZ was already answered and the user types the code on the remote device (a keyboard); their `reply` does nothing, and they are only sent while a subscriber exists.

### Settings

`cp0_signal_settings_api` commands are `BacklightRead`, `BacklightMax`, `BacklightWrite value`, `Log topic message`, and `TimeStr`. Integer results are returned as decimal text; `TimeStr` is `HH:MM`.

### Process, OS information, and time

`cp0_signal_process_api` commands are `ExecBlocking executable keep_root`, `Spawn executable keep_root`, `Stop pid`, `CheckLock path`, `Kill pid grace_ms`, `RunArgv background argv...`, `RunSudo password argv...` (legacy only), `CaptureArgv argv...`, `DesktopExecIsSafe executable`, `Shutdown`, `Reboot`, and `DelayMs milliseconds`. `Spawn` returns a PID; `CaptureArgv` returns stdout.

`cp0_signal_osinfo_api` and `cp0_signal_timedate_api` share one service. Commands are `NetworkDefaultInfoRead`, `EthInfoRead` (three lines: IPv4, gateway, MAC), `NetworkList` (tab-separated interface records), `AccountInfoRead` (user and hostname), `TimeSet timestamp`, `LocalTime` (`year,month,day,hour,minute,second`), `RandomU32`, `NtpGet`, and `NtpSet 0|1`.

### Battery, screenshot, camera, and soundcard

- `cp0_signal_bq27220_api`: `Read` returns encoded `cp0_battery_info_t`; `Calibrate index` accepts 0..3.
- `cp0_signal_screenshot_api`: `Save directory` writes a BMP and returns its complete path.
- `cp0_signal_battery_pub(std::function<void()>)`: triggers one battery event publication to the active LVGL screen. The function argument is retained for signature compatibility, not subscription registration; call on the LVGL thread.
- `cp0_signal_camera_api`: `Open [width] [height]`, `Start`, `Close`, `Stop`, `Capture [path] [width] [height]`, `Photo`, `Status`, `SetCallback`, `SetFrameCallback`, `ZoomIn`, `ZoomOut`, and `Pan dx dy`. Defaults are 320x150. Status code 0 means streaming and 1 means stopped; unsupported libcamera returns -10. Frame callbacks may run off-thread and must be marshalled to LVGL.
- `cp0_signal_soundcard_api`: `ListCards`, `ListControls card_index`, `GetControlDetail card_index control`, and `SetControl card_index control value`. Values preserve raw `amixer` text; unavailable ALSA/process support returns `not supported` or an error.

### Sudo signals

`cp0_signal_sudo_argv_async` takes `(argv, auth_timeout_ms, exec_timeout_ms, complete, started)`. `started(ret, request_id)` arrives first; on success `ret == 0` and the id is nonzero. `complete(result_code, exit_code)` then arrives once. Cancel with `cp0_signal_sudo_cancel(request_id, done)`; `done(0)` means cancellation was accepted.

`cp0_signal_system_admin_async` has the same signature but only accepts `NtpSet 0|1`, `TimezoneSet zone` (runs `timedatectl set-timezone zone`, the zone one argument with no shell; 1..64 bytes of `[A-Za-z0-9_+/-]`, each `/`-separated part starting with a letter: `cp0::tz::valid_name`, `include/cp0_timezone.hpp`), and `TimeSet YYYY-MM-DD HH:MM:SS`. Invalid arguments call only `started(-EINVAL, 0)` and do not produce a completion callback. Keep request ids and cancel them when a UI workflow leaves or times out.

`cp0_signal_network()` and `cp0_signal_forkexec()` are reserved plan declarations. The current `cp0_lvgl` sources do not register them, so confirm an implementation before calling.

## Change and Debug Rules

1. Read this document and `include/signal_register_plan.h` before changing a call site.
2. When changing an interface, update this document, the matching contract, C wrapper, call sites, and tests.
3. For bug fixes, inspect the implementation and contract files; verify callback threads, initialization, teardown, background workers, and wire escaping.
4. Run `ext_components/cp0_lvgl/tests/run_tests.sh`. Changes involving Linux commands, BlueZ, libcamera, framebuffer, or sudo also require target-platform validation.
