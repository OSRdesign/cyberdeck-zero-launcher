/*
 * SPDX-License-Identifier: MIT
 *
 * Colour themes of the launcher (report 067, launcher themes step 1): a built-in table of palettes, one of them
 * active. A theme is 12 core tokens plus derived fields, one per role that today draws a shade of a token or a colour
 * of its own (report 067 sections 1.5 and 1.6), so the widgets read a role, never a literal.
 *
 *   - Dark (id 0, the default) holds today's exact values, core and derived: a launcher drawing from it is
 *     pixel-identical to the one before themes. The public CP0_*_RGB macros (cp0_ui_list.h, cp0_ui_osk.h,
 *     cp0_ui_roller.h, cp0_zone.h) stay as they are and equal Dark's fields (tests/test_ui_theme.c).
 *   - Light, High contrast and Green terminal give the 12 core tokens; their derived fields are computed from them by
 *     one rule table (src/cp0_ui_theme.c, CP0_UI_THEME_DERIVE: each field a mix of two core tokens).
 *
 * Applied at start: the launcher reads its setting and calls cp0_ui_theme_set() once, before it builds any screen;
 * a change restarts the launcher (no live switching). An app that never calls cp0_ui_theme_set() draws Dark.
 *
 * Plain C99, no LVGL: every value is 0xRRGGBB (lv_color_hex()). The tables are constant data: the accessors are safe
 * from any thread; cp0_ui_theme_set() belongs to start-up, before the screens are built.
 */
#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    CP0_UI_THEME_DARK = 0, /* today's look, the default */
    CP0_UI_THEME_LIGHT,
    CP0_UI_THEME_HIGH_CONTRAST,
    CP0_UI_THEME_GREEN_TERMINAL,
    CP0_UI_THEME__COUNT
} cp0_ui_theme_id_t;

/* Every field is 0xRRGGBB. Only uint32_t fields, in this order: tests walk the struct as an array. The comment of a
 * derived field gives Dark's value and its users today. */
typedef struct {
    /* ---- the 12 core tokens (report 067 section 1.5) ---- */
    uint32_t bg;         /* #000000 screen ground, dialog shade, Page caption ground */
    uint32_t surface;    /* #1C1C1C tile, card, dialog box, text field, OSK key */
    uint32_t line;       /* #3A3A3A border, track, separator */
    uint32_t text;       /* #FFFFFF labels, values, dialog titles */
    uint32_t text_muted; /* #9A9A9A section headers, hints, field labels, idle glyphs, list chevron */
    uint32_t title;      /* #F0B400 page title (add_title, Page) */
    uint32_t accent;     /* #2D9CDB focus, pressed, checked, cursor, progress, selected text */
    uint32_t selection;  /* #2B2B2B the selected row's bar (roller, list), list separator */
    uint32_t button;     /* #2A2A2A toolbar keys, dialog buttons, Esc */
    uint32_t ok;         /* #66CC88 success, list OK, caption */
    uint32_t warn;       /* #F0B400 warning amber, update offered */
    uint32_t error;      /* #FF6666 error, list BAD, caption error */

    /* ---- grounds ---- */
    uint32_t surface_tile;      /* #1E1E1E home tile, switcher card */
    uint32_t tile_checked;      /* #262626 home tile, checked */
    uint32_t tile_pressed;      /* #33414D home tile / switcher card, pressed */
    uint32_t icon_plate;        /* #1E1E1E the ground drawn behind a home tile's icon. Equal to surface_tile: no plate
                                 * (Dark, and every theme with a dark tile: the icons are drawn for a dark ground,
                                 * ICON-PALETTE). A theme with a light tile (Light) gets a dark plate, so white and
                                 * pale icon parts keep their contrast (report 068, T9) */
    uint32_t osk_bg;            /* #111111 on-screen keyboard ground (CP0_UI_OSK_BG_RGB) */
    uint32_t osk_key_pressed;   /* #3A3A3A OSK key, pressed (CP0_UI_OSK_KEY_PRESSED_RGB) */
    uint32_t bubble_bg;         /* #2B2B2B TextField selection bubble */
    uint32_t bubble_pressed;    /* #454545 TextField selection bubble, pressed */
    uint32_t toast_bg;          /* #1F3A5F toast, loading overlay */
    uint32_t help_bg;           /* #10151C terminal help overlays */
    uint32_t osd_bg;            /* #20242C media OSD */
    uint32_t sudo_bg;           /* #1A1A2E sudo password prompt */
    uint32_t button_busy;       /* #242424 Quick controls: a radio button while busy */
    uint32_t button_unavailable; /* #181818 Quick controls: radio unavailable */
    uint32_t button_pressed_neutral; /* #3C3C3C Quick controls: an Off / Unknown button, pressed */
    uint32_t switcher_close_key; /* #2E2E32 switcher: the close (X) key */
    uint32_t primary;           /* #1F5F8A OSK Enter / locked key, dialog primary button (CP0_UI_OSK_ENTER_RGB) */
    uint32_t primary_pressed;   /* #2A7AB0 the same, pressed (CP0_UI_OSK_ENTER_PRESSED_RGB) */
    uint32_t inverted;          /* #E8E8E8 armed OSK modifier, locked zone modifier (CP0_UI_OSK_ARMED_RGB) */
    uint32_t accent_fill;       /* #2D9CDB an accent ground under a label: a pressed button / key (dialog, Esc, toolbar,
                                 * switcher, Strokes), the home move badge. Dark: the accent itself; the other themes
                                 * a shade the labels on it read on (report 068) */

    /* ---- lines ---- */
    uint32_t line_soft;      /* #333333 OSK top edge, dialog border (CP0_UI_OSK_BORDER_RGB) */
    uint32_t scrollbar;      /* #555555 list / info scrollbar (CP0_UI_LIST_SCROLLBAR_RGB) */
    uint32_t signal_off;     /* #4D4D4D roller Wi-Fi bars, off */
    uint32_t bubble_edge;    /* #5A5A5A TextField selection bubble edge */
    uint32_t osd_border;     /* #3A404A media OSD border */
    uint32_t osd_bar_track;  /* #555C66 media OSD bar track */

    /* ---- text ---- */
    uint32_t text_field;     /* #EEEEEE TextField text, OSK key label (CP0_UI_OSK_LABEL_RGB) */
    uint32_t text_body;      /* #E0E0E0 dialog body, info page body */
    uint32_t text_switcher;  /* #F2F2F2 switcher labels */
    uint32_t text_help;      /* #F0F6FC terminal help text */
    uint32_t placeholder;    /* #666666 TextField placeholder */
    uint32_t text_off;       /* #B0B0B0 Quick controls: Off label and dot */
    uint32_t text_disabled;  /* #707070 Quick controls: dimmed / unavailable label */
    uint32_t text_note;      /* #8A929B Settings > Apps / Updates grey, wait box */
    uint32_t switcher_muted; /* #9B9BA1 switcher secondary text */
    uint32_t sudo_hint;      /* #808090 sudo prompt hint */
    uint32_t on_accent;      /* #101010 text on an accent ground (TextField selected text) */
    uint32_t on_inverted;    /* #111111 label on `inverted` (CP0_UI_OSK_ARMED_LABEL_RGB) */
    uint32_t knob;           /* #FFFFFF slider knob */
    uint32_t strip_glyph;    /* #FFFFFF status strip glyphs: clock digits, battery, SSH blink phase */

    /* ---- accents ---- */
    uint32_t accent_dot;     /* #5AAAFF list: running action's dot, the map's position (CP0_UI_LIST_ACCENT_RGB) */
    uint32_t sudo_accent;    /* #4A9EFF sudo prompt border and title */
    uint32_t loading_spinner; /* #3B6FA0 loading overlay spinner arc */
    uint32_t osd_accent;     /* #F2C94C media OSD bar fill */
    uint32_t chevron;        /* #FF6A3D roller chevron (CP0_UI_ROLLER_CHEVRON_RGB) */

    /* ---- ok family ---- */
    uint32_t value;             /* #00CC66 roller / list value green (CP0_UI_LIST_VALUE_RGB) */
    uint32_t signal_on;         /* #33CC33 roller Wi-Fi bars, on */
    uint32_t resident;          /* #35C25A resident-app dot (home, switcher) */
    uint32_t ok_button;         /* #1E6B47 Quick controls: radio On */
    uint32_t ok_button_pressed; /* #2A8A5C Quick controls: radio On, pressed */
    uint32_t ok_button_text;    /* #C8FFD8 Quick controls: label on ok_button */
    uint32_t ok_bright;         /* #66FF99 Quick controls: On dot */

    /* ---- warn family ---- */
    uint32_t switcher_warn;       /* #E7A31A switcher amber */
    uint32_t alert_reminder;      /* #FFAA00 low battery reminder: border and text */
    uint32_t warn_button;         /* #8A5A12 Quick controls: Reboot */
    uint32_t warn_button_pressed; /* #B07418 Quick controls: Reboot, pressed */
    uint32_t warn_button_dim;     /* #3A3020 Quick controls: Reboot, dimmed */

    /* ---- error family ---- */
    uint32_t destructive;           /* #FF8A8E dialog destructive label, switcher danger */
    uint32_t error_soft;            /* #FF6B6B Settings > Apps: bad */
    uint32_t sudo_error;            /* #FF5555 sudo prompt error hint */
    uint32_t alert_tint;            /* #FF0000 low battery: red tint */
    uint32_t alert_bg;              /* #160000 low battery: critical panel */
    uint32_t alert_border;          /* #FF3030 low battery: critical border */
    uint32_t alert_text;            /* #FF4444 low battery: countdown */
    uint32_t alert_reminder_bg;     /* #171717 low battery: reminder panel */
    uint32_t danger_button;         /* #8E2B2B Quick controls: Shutdown */
    uint32_t danger_button_pressed; /* #B03A3A Quick controls: Shutdown, pressed */
    uint32_t danger_button_dim;     /* #3A2020 Quick controls: Shutdown, dimmed */

    /* ---- the PDA writing zone (cp0_zone.h) ---- */
    uint32_t zone_band;        /* #181C1C behind the strip (CP0_ZONE_BAND_RGB) */
    uint32_t zone_write;       /* #0A0C0C behind the boxes (CP0_ZONE_WRITE_RGB) */
    uint32_t zone_box;         /* #141818 a box (CP0_ZONE_BOX_RGB) */
    uint32_t zone_box_border;  /* #465050 (CP0_ZONE_BOX_BORDER_RGB) */
    uint32_t zone_key;         /* #242A2A a strip key (CP0_ZONE_KEY_RGB) */
    uint32_t zone_key_pressed; /* #3A4444 (CP0_ZONE_KEY_PRESSED_RGB) */
    uint32_t zone_lit;         /* #1E6496 an armed modifier (CP0_ZONE_LIT_RGB) */
    uint32_t zone_label;       /* #EBEBEB (CP0_ZONE_LABEL_RGB) */
    uint32_t zone_box_label;   /* #8C9696 "abc", "123" (CP0_ZONE_BOX_LABEL_RGB) */
    uint32_t zone_ink;         /* #FFBE00 a stroke's ink, the mode line (CP0_ZONE_INK_RGB) */
    uint32_t zone_guide_ink;   /* #6E7878 Settings > Strokes: the glyph's guide ink */
    uint32_t zone_reject;      /* #FF5A5A a refused stroke's flash (CP0_ZONE_REJECT_RGB) */
} cp0_ui_theme_t;

#define CP0_UI_THEME_CORE_FIELDS 12 /* bg .. error, the first fields */

/* The active theme: never NULL, Dark until cp0_ui_theme_set(). */
const cp0_ui_theme_t *cp0_ui_theme(void);
/* Makes theme `id` active and returns the id applied: an unknown id (outside 0 .. count - 1) applies Dark. */
int cp0_ui_theme_set(int id);
/* The active theme's id. */
int cp0_ui_theme_id(void);

int cp0_ui_theme_count(void);                       /* CP0_UI_THEME__COUNT */
const cp0_ui_theme_t *cp0_ui_theme_by_id(int id);   /* never NULL: an unknown id gives Dark */
const char *cp0_ui_theme_name(int id);              /* "Dark", "Light", "High contrast", "Green terminal"; NULL when unknown */

/* The derivation rule's mix: per channel round((a * (100 - pct) + b * pct) / 100), pct clamped to 0..100. */
uint32_t cp0_ui_theme_mix(uint32_t a, uint32_t b, int pct);

#ifdef __cplusplus
}
#endif
