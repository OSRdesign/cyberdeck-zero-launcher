/*
 * SPDX-License-Identifier: MIT
 *
 * Colour themes (cp0_ui_theme.h, report 067). Constant tables only: no allocation, no initialisation step, so every
 * accessor is safe from any thread. Plain C99.
 */
#include "cp0_ui_theme.h"

#include <stddef.h>

/* One channel of the mix, rounded: (a * (100 - p) + b * p + 50) / 100. A constant expression for constant inputs, so
 * the derived fields below are computed by the compiler. */
#define CP0_THEME_CH(a, b, p, s) \
    (((((uint32_t)(a) >> (s)) & 0xFFu) * (100u - (uint32_t)(p)) + (((uint32_t)(b) >> (s)) & 0xFFu) * (uint32_t)(p) + 50u) / 100u << (s))
#define CP0_THEME_MIX(a, b, p) (CP0_THEME_CH(a, b, p, 16) | CP0_THEME_CH(a, b, p, 8) | CP0_THEME_CH(a, b, p, 0))

/* The 12 core tokens of theme T, from the macros T##_BG .. T##_ERROR. */
#define CP0_UI_THEME_CORE(T) \
    .bg = T##_BG, .surface = T##_SURFACE, .line = T##_LINE, .text = T##_TEXT, .text_muted = T##_TEXT_MUTED, \
    .title = T##_TITLE, .accent = T##_ACCENT, .selection = T##_SELECTION, .button = T##_BUTTON, .ok = T##_OK, \
    .warn = T##_WARN, .error = T##_ERROR

/* The derivation rule, the only one: every derived field of a theme other than Dark is MIX(a, b, pct) of two of its
 * core tokens (pct of b, see cp0_ui_theme_mix()), or a core token itself (icon_plate picks one of two such mixes by
 * the lightness of the tile, CP0_THEME_IS_LIGHT). Dark does not use it: it keeps today's exact
 * values (below), which these rules approximate. Grounds mix the surface / button toward bg, text or accent; text shades
 * mix text / text_muted; state colours (ok, warn, error) mix into the button for state-coloured buttons.
 *
 * The percentages below were set for contrast (report 068, T7): a label-carrying fill (primary, accent_fill, the
 * Quick controls ok / warn / danger buttons) goes far enough toward bg that its label reads on it (>= 4.5:1, High contrast
 * >= 7:1); placeholder and signal_off stay close enough to text_muted to read on the surface / ground. */
#define PRIMARY_PCT 72             /* primary: accent toward bg; the OSK Enter / dialog primary label is text */
#define PRIMARY_PRESSED_PCT 63     /* pressed: a little more accent */
#define ACCENT_FILL_PCT 82         /* accent_fill: a pressed button's ground, under text / destructive labels */
#define SIGNAL_OFF_PCT 60          /* Wi-Fi bars off: >= 3:1 on bg */
#define PLACEHOLDER_PCT 10         /* placeholder: text_muted, a touch toward bg */
#define OK_BUTTON_PCT 75           /* Quick controls On: ok toward the button, ok_button_text on it */
#define OK_BUTTON_PRESSED_PCT 62
#define WARN_BUTTON_PCT 70         /* Quick controls Reboot: warn toward the button, text on it */
#define WARN_BUTTON_PRESSED_PCT 58
#define WARN_BUTTON_DIM_PCT 88
#define DANGER_BUTTON_PCT 65       /* Quick controls Shutdown: error toward the button, text on it */
#define DANGER_BUTTON_PRESSED_PCT 52
#define DANGER_BUTTON_DIM_PCT 88
#define ICON_PLATE_PCT 6           /* icon_plate on a light tile: text, a touch toward the surface (about Dark's tile) */
/* A light ground, as a constant expression: 0.2 R + 0.7 G + 0.1 B above mid-grey. */
#define CP0_THEME_IS_LIGHT(c) \
    ((((c) >> 16) & 0xFFu) * 2u + (((c) >> 8) & 0xFFu) * 7u + ((c) & 0xFFu) > 128u * 10u)
#define M(a, b, p) CP0_THEME_MIX(a, b, p)
#define CP0_THEME_SURFACE_TILE(T) M(T##_SURFACE, T##_LINE, 6)
#define CP0_UI_THEME_DERIVE(T) \
    /* grounds */ \
    .surface_tile = CP0_THEME_SURFACE_TILE(T), \
    .tile_checked = M(T##_SURFACE, T##_LINE, 33), \
    .tile_pressed = M(T##_SURFACE, T##_ACCENT, 20), \
    /* a light tile: a dark plate behind the icon (the icons are drawn for a dark ground); a dark tile: none */ \
    .icon_plate = CP0_THEME_IS_LIGHT(CP0_THEME_SURFACE_TILE(T)) ? M(T##_TEXT, T##_SURFACE, ICON_PLATE_PCT) \
                                                                : CP0_THEME_SURFACE_TILE(T), \
    .osk_bg = M(T##_SURFACE, T##_BG, 40), \
    .osk_key_pressed = M(T##_SURFACE, T##_TEXT, 12), \
    .bubble_bg = T##_SELECTION, \
    .bubble_pressed = M(T##_SELECTION, T##_TEXT, 12), \
    .toast_bg = M(T##_SURFACE, T##_ACCENT, 25), \
    .help_bg = M(T##_SURFACE, T##_ACCENT, 6), \
    .osd_bg = M(T##_SURFACE, T##_ACCENT, 10), \
    .sudo_bg = M(T##_SURFACE, T##_ACCENT, 12), \
    .button_busy = M(T##_BUTTON, T##_BG, 15), \
    .button_unavailable = M(T##_BUTTON, T##_BG, 45), \
    .button_pressed_neutral = M(T##_BUTTON, T##_TEXT, 8), \
    .switcher_close_key = M(T##_BUTTON, T##_ACCENT, 4), \
    .primary = M(T##_ACCENT, T##_BG, PRIMARY_PCT), \
    .primary_pressed = M(T##_ACCENT, T##_BG, PRIMARY_PRESSED_PCT), \
    .inverted = M(T##_TEXT, T##_BG, 9), \
    .accent_fill = M(T##_ACCENT, T##_BG, ACCENT_FILL_PCT), \
    /* lines */ \
    .line_soft = M(T##_LINE, T##_SURFACE, 25), \
    .scrollbar = M(T##_LINE, T##_TEXT_MUTED, 28), \
    .signal_off = M(T##_LINE, T##_TEXT_MUTED, SIGNAL_OFF_PCT), \
    .bubble_edge = M(T##_LINE, T##_TEXT_MUTED, 33), \
    .osd_border = M(T##_LINE, T##_ACCENT, 8), \
    .osd_bar_track = M(T##_LINE, T##_ACCENT, 15), \
    /* text */ \
    .text_field = M(T##_TEXT, T##_TEXT_MUTED, 15), \
    .text_body = M(T##_TEXT, T##_TEXT_MUTED, 30), \
    .text_switcher = M(T##_TEXT, T##_TEXT_MUTED, 8), \
    .text_help = M(T##_TEXT, T##_ACCENT, 5), \
    .placeholder = M(T##_TEXT_MUTED, T##_BG, PLACEHOLDER_PCT), \
    .text_off = M(T##_TEXT_MUTED, T##_TEXT, 20), \
    .text_disabled = M(T##_TEXT_MUTED, T##_BG, 35), \
    .text_note = M(T##_TEXT_MUTED, T##_ACCENT, 10), \
    .switcher_muted = M(T##_TEXT_MUTED, T##_ACCENT, 3), \
    .sudo_hint = M(T##_TEXT_MUTED, T##_ACCENT, 12), \
    .on_accent = T##_SURFACE, \
    .on_inverted = M(T##_BG, T##_TEXT, 7), \
    .knob = T##_TEXT, \
    .strip_glyph = T##_TEXT, \
    /* accents */ \
    .accent_dot = M(T##_ACCENT, T##_TEXT, 15), \
    .sudo_accent = M(T##_ACCENT, T##_TEXT, 12), \
    .loading_spinner = M(T##_ACCENT, T##_BG, 25), \
    .osd_accent = M(T##_TITLE, T##_TEXT, 15), \
    .chevron = M(T##_WARN, T##_ERROR, 50), \
    /* ok family */ \
    .value = T##_OK, \
    .signal_on = T##_OK, \
    .resident = T##_OK, \
    .ok_button = M(T##_OK, T##_BUTTON, OK_BUTTON_PCT), \
    .ok_button_pressed = M(T##_OK, T##_BUTTON, OK_BUTTON_PRESSED_PCT), \
    .ok_button_text = M(T##_TEXT, T##_OK, 25), \
    .ok_bright = M(T##_OK, T##_TEXT, 25), \
    /* warn family */ \
    .switcher_warn = T##_WARN, \
    .alert_reminder = T##_WARN, \
    .warn_button = M(T##_WARN, T##_BUTTON, WARN_BUTTON_PCT), \
    .warn_button_pressed = M(T##_WARN, T##_BUTTON, WARN_BUTTON_PRESSED_PCT), \
    .warn_button_dim = M(T##_WARN, T##_BUTTON, WARN_BUTTON_DIM_PCT), \
    /* error family */ \
    .destructive = T##_ERROR, \
    .error_soft = T##_ERROR, \
    .sudo_error = T##_ERROR, \
    .alert_tint = T##_ERROR, \
    .alert_bg = M(T##_BG, T##_ERROR, 10), \
    .alert_border = T##_ERROR, \
    .alert_text = T##_ERROR, \
    .alert_reminder_bg = M(T##_SURFACE, T##_BG, 20), \
    .danger_button = M(T##_ERROR, T##_BUTTON, DANGER_BUTTON_PCT), \
    .danger_button_pressed = M(T##_ERROR, T##_BUTTON, DANGER_BUTTON_PRESSED_PCT), \
    .danger_button_dim = M(T##_ERROR, T##_BUTTON, DANGER_BUTTON_DIM_PCT), \
    /* the PDA writing zone */ \
    .zone_band = M(T##_SURFACE, T##_BG, 15), \
    .zone_write = M(T##_BG, T##_SURFACE, 40), \
    .zone_box = M(T##_SURFACE, T##_BG, 25), \
    .zone_box_border = M(T##_LINE, T##_TEXT_MUTED, 15), \
    .zone_key = M(T##_BUTTON, T##_BG, 12), \
    .zone_key_pressed = M(T##_BUTTON, T##_TEXT, 10), \
    .zone_lit = M(T##_ACCENT, T##_BG, 35), \
    .zone_label = M(T##_TEXT, T##_BG, 8), \
    .zone_box_label = M(T##_TEXT_MUTED, T##_BG, 8), \
    .zone_ink = M(T##_TITLE, T##_WARN, 50), \
    .zone_guide_ink = M(T##_TEXT_MUTED, T##_BG, 25), \
    .zone_reject = T##_ERROR

/* Light (owner-approved values, 2026-12-18) */
#define LIGHT_BG 0xF4F4F2u
#define LIGHT_SURFACE 0xFFFFFFu
#define LIGHT_LINE 0xC8C8C4u
#define LIGHT_TEXT 0x111111u
#define LIGHT_TEXT_MUTED 0x5A5A5Au
#define LIGHT_TITLE 0x8F6200u
#define LIGHT_ACCENT 0x0B6FB0u
#define LIGHT_SELECTION 0xDADADAu
#define LIGHT_BUTTON 0xE4E4E0u
#define LIGHT_OK 0x17693Au
#define LIGHT_WARN 0x9A6200u
#define LIGHT_ERROR 0xB01E24u

/* High contrast */
#define HC_BG 0x000000u
#define HC_SURFACE 0x101010u
#define HC_LINE 0xFFFFFFu
#define HC_TEXT 0xFFFFFFu
#define HC_TEXT_MUTED 0xD0D0D0u
#define HC_TITLE 0xFFD000u
#define HC_ACCENT 0x00E5FFu
#define HC_SELECTION 0x303030u
#define HC_BUTTON 0x202020u
#define HC_OK 0x00FF66u
#define HC_WARN 0xFFD000u
#define HC_ERROR 0xFF9696u

/* Green terminal */
#define GREEN_BG 0x000000u
#define GREEN_SURFACE 0x031003u
#define GREEN_LINE 0x0F5A1Eu
#define GREEN_TEXT 0x33FF66u
#define GREEN_TEXT_MUTED 0x22A843u
#define GREEN_TITLE 0x66FF99u
#define GREEN_ACCENT 0xB6FF4Du
#define GREEN_SELECTION 0x0B2E12u
#define GREEN_BUTTON 0x0A200Eu
#define GREEN_OK 0x66FF99u
#define GREEN_WARN 0xFFB000u
#define GREEN_ERROR 0xFF5A4Du

static const cp0_ui_theme_t k_themes[CP0_UI_THEME__COUNT] = {
    /* Dark: today's exact values (report 067 sections 1.4-1.6), core and derived; equal to the CP0_*_RGB macros */
    [CP0_UI_THEME_DARK] = {
        .bg = 0x000000, .surface = 0x1C1C1C, .line = 0x3A3A3A, .text = 0xFFFFFF, .text_muted = 0x9A9A9A,
        .title = 0xF0B400, .accent = 0x2D9CDB, .selection = 0x2B2B2B, .button = 0x2A2A2A, .ok = 0x66CC88,
        .warn = 0xF0B400, .error = 0xFF6666,
        .surface_tile = 0x1E1E1E, .tile_checked = 0x262626, .tile_pressed = 0x33414D, .icon_plate = 0x1E1E1E,
        .osk_bg = 0x111111,
        .osk_key_pressed = 0x3A3A3A, .bubble_bg = 0x2B2B2B, .bubble_pressed = 0x454545, .toast_bg = 0x1F3A5F,
        .help_bg = 0x10151C, .osd_bg = 0x20242C, .sudo_bg = 0x1A1A2E, .button_busy = 0x242424,
        .button_unavailable = 0x181818, .button_pressed_neutral = 0x3C3C3C, .switcher_close_key = 0x2E2E32,
        .primary = 0x1F5F8A, .primary_pressed = 0x2A7AB0, .inverted = 0xE8E8E8, .accent_fill = 0x2D9CDB,
        .line_soft = 0x333333, .scrollbar = 0x555555, .signal_off = 0x4D4D4D, .bubble_edge = 0x5A5A5A,
        .osd_border = 0x3A404A, .osd_bar_track = 0x555C66,
        .text_field = 0xEEEEEE, .text_body = 0xE0E0E0, .text_switcher = 0xF2F2F2, .text_help = 0xF0F6FC,
        .placeholder = 0x666666, .text_off = 0xB0B0B0, .text_disabled = 0x707070, .text_note = 0x8A929B,
        .switcher_muted = 0x9B9BA1, .sudo_hint = 0x808090, .on_accent = 0x101010, .on_inverted = 0x111111,
        .knob = 0xFFFFFF, .strip_glyph = 0xFFFFFF,
        .accent_dot = 0x5AAAFF, .sudo_accent = 0x4A9EFF, .loading_spinner = 0x3B6FA0, .osd_accent = 0xF2C94C,
        .chevron = 0xFF6A3D,
        .value = 0x00CC66, .signal_on = 0x33CC33, .resident = 0x35C25A, .ok_button = 0x1E6B47,
        .ok_button_pressed = 0x2A8A5C, .ok_button_text = 0xC8FFD8, .ok_bright = 0x66FF99,
        .switcher_warn = 0xE7A31A, .alert_reminder = 0xFFAA00, .warn_button = 0x8A5A12,
        .warn_button_pressed = 0xB07418, .warn_button_dim = 0x3A3020,
        .destructive = 0xFF8A8E, .error_soft = 0xFF6B6B, .sudo_error = 0xFF5555, .alert_tint = 0xFF0000,
        .alert_bg = 0x160000, .alert_border = 0xFF3030, .alert_text = 0xFF4444, .alert_reminder_bg = 0x171717,
        .danger_button = 0x8E2B2B, .danger_button_pressed = 0xB03A3A, .danger_button_dim = 0x3A2020,
        .zone_band = 0x181C1C, .zone_write = 0x0A0C0C, .zone_box = 0x141818, .zone_box_border = 0x465050,
        .zone_key = 0x242A2A, .zone_key_pressed = 0x3A4444, .zone_lit = 0x1E6496, .zone_label = 0xEBEBEB,
        .zone_box_label = 0x8C9696, .zone_ink = 0xFFBE00, .zone_guide_ink = 0x6E7878, .zone_reject = 0xFF5A5A,
    },
    [CP0_UI_THEME_LIGHT] = {CP0_UI_THEME_CORE(LIGHT), CP0_UI_THEME_DERIVE(LIGHT)},
    [CP0_UI_THEME_HIGH_CONTRAST] = {CP0_UI_THEME_CORE(HC), CP0_UI_THEME_DERIVE(HC)},
    [CP0_UI_THEME_GREEN_TERMINAL] = {CP0_UI_THEME_CORE(GREEN), CP0_UI_THEME_DERIVE(GREEN)},
};
#undef M

static const char *const k_names[CP0_UI_THEME__COUNT] = {
    [CP0_UI_THEME_DARK] = "Dark",
    [CP0_UI_THEME_LIGHT] = "Light",
    [CP0_UI_THEME_HIGH_CONTRAST] = "High contrast",
    [CP0_UI_THEME_GREEN_TERMINAL] = "Green terminal",
};

static int s_active = CP0_UI_THEME_DARK;

static int valid_id(int id) { return id >= 0 && id < CP0_UI_THEME__COUNT; }

const cp0_ui_theme_t *cp0_ui_theme(void) { return &k_themes[s_active]; }

int cp0_ui_theme_set(int id)
{
    s_active = valid_id(id) ? id : CP0_UI_THEME_DARK;
    return s_active;
}

int cp0_ui_theme_id(void) { return s_active; }

int cp0_ui_theme_count(void) { return CP0_UI_THEME__COUNT; }

const cp0_ui_theme_t *cp0_ui_theme_by_id(int id) { return &k_themes[valid_id(id) ? id : CP0_UI_THEME_DARK]; }

const char *cp0_ui_theme_name(int id) { return valid_id(id) ? k_names[id] : NULL; }

uint32_t cp0_ui_theme_mix(uint32_t a, uint32_t b, int pct)
{
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    return CP0_THEME_MIX(a, b, pct);
}
