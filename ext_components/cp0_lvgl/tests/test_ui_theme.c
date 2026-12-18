/*
 * Unit test of the colour themes (src/cp0_ui_theme.c, report 067 T1):
 *   - Dark equals today's values: the public CP0_*_RGB macros where they exist, the literals of the launcher and the
 *     shared widgets elsewhere (report 067 sections 1.4-1.6);
 *   - every theme fills every field (a field left out of a designated initializer is 0: only bg may be black);
 *   - contrast floors, WCAG 2 relative luminance: text on bg and on surface >= 4.5 (High contrast >= 7), text_muted
 *     on bg >= 4.5 (High contrast >= 7), accent / ok / warn / error on bg >= 3 (High contrast >= 4.5); the labels on
 *     fills and the other pairs of report 068 (test_pair_floors, Dark's known-low pairs as named exceptions);
 *   - the home icon plate: a dark plate on a light tile, none on a dark one (test_icon_plate, report 068 T9);
 *   - the ids, names, the active theme and an unknown id, the mix rule.
 * Pure C, no LVGL. `test_ui_theme -v` prints every theme's fields.
 */
#include "cp0_ui_theme.h"

#include "cp0_ui_list.h"
#include "cp0_ui_osk.h"
#include "cp0_ui_roller.h"
#include "cp0_zone.h"

#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

static int failures;

#define CHECK_RGB(a, b)                                                                                          \
    do {                                                                                                         \
        const unsigned long va_ = (unsigned long)(a), vb_ = (unsigned long)(b);                                  \
        if (va_ != vb_) {                                                                                        \
            fprintf(stderr, "%s:%d: CHECK_RGB failed: %s = #%06lX, expected #%06lX\n", __FILE__, __LINE__, #a,   \
                    va_, vb_);                                                                                   \
            failures++;                                                                                          \
        }                                                                                                        \
    } while (0)

#define CHECK(cond)                                                                  \
    do {                                                                             \
        if (!(cond)) {                                                               \
            fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            failures++;                                                              \
        }                                                                            \
    } while (0)

#define FIELD_COUNT ((int)(sizeof(cp0_ui_theme_t) / sizeof(uint32_t)))

static const uint32_t *fields(const cp0_ui_theme_t *t) { return (const uint32_t *)(const void *)t; }

/* ---- WCAG 2 relative luminance and contrast ratio ---- */
static double channel(uint32_t c8)
{
    const double c = (double)c8 / 255.0;
    return c <= 0.03928 ? c / 12.92 : pow((c + 0.055) / 1.055, 2.4);
}

static double luminance(uint32_t rgb)
{
    return 0.2126 * channel((rgb >> 16) & 0xFF) + 0.7152 * channel((rgb >> 8) & 0xFF) + 0.0722 * channel(rgb & 0xFF);
}

static double contrast(uint32_t a, uint32_t b)
{
    const double la = luminance(a), lb = luminance(b);
    return la > lb ? (la + 0.05) / (lb + 0.05) : (lb + 0.05) / (la + 0.05);
}

static void check_floor(int id, const char *what, uint32_t fg, uint32_t bg, double floor)
{
    const double r = contrast(fg, bg);
    if (r + 1e-9 < floor) {
        fprintf(stderr, "contrast: %s, %s #%06lX on #%06lX = %.2f, floor %.1f\n", cp0_ui_theme_name(id), what,
                (unsigned long)fg, (unsigned long)bg, r, floor);
        failures++;
    }
}

/* ---- Dark = today ---- */
static void test_dark_is_today(void)
{
    const cp0_ui_theme_t *d = cp0_ui_theme_by_id(CP0_UI_THEME_DARK);

    /* core */
    CHECK_RGB(d->bg, 0x000000);
    CHECK_RGB(d->surface, CP0_UI_OSK_KEY_RGB); /* #1C1C1C: text field, OSK key, dialog box */
    CHECK_RGB(d->line, 0x3A3A3A);
    CHECK_RGB(d->text, CP0_UI_LIST_TEXT_RGB);
    CHECK_RGB(d->text_muted, CP0_UI_LIST_SECTION_RGB);
    CHECK_RGB(d->text_muted, CP0_UI_LIST_MUTED_RGB);
    CHECK_RGB(d->text_muted, CP0_UI_LIST_CHEVRON_RGB);
    CHECK_RGB(d->title, 0xF0B400);
    CHECK_RGB(d->accent, 0x2D9CDB);
    CHECK_RGB(d->selection, CP0_UI_ROLLER_BAR_RGB);
    CHECK_RGB(d->selection, CP0_UI_LIST_BAR_RGB);
    CHECK_RGB(d->selection, CP0_UI_LIST_SEPARATOR_RGB);
    CHECK_RGB(d->button, 0x2A2A2A);
    CHECK_RGB(d->ok, CP0_UI_LIST_OK_RGB);
    CHECK_RGB(d->warn, CP0_UI_LIST_WARN_RGB);
    CHECK_RGB(d->error, CP0_UI_LIST_BAD_RGB);

    /* derived fields that have a public macro */
    CHECK_RGB(d->osk_bg, CP0_UI_OSK_BG_RGB);
    CHECK_RGB(d->line_soft, CP0_UI_OSK_BORDER_RGB);
    CHECK_RGB(d->osk_key_pressed, CP0_UI_OSK_KEY_PRESSED_RGB);
    CHECK_RGB(d->text_field, CP0_UI_OSK_LABEL_RGB);
    CHECK_RGB(d->primary, CP0_UI_OSK_ENTER_RGB);
    CHECK_RGB(d->primary, CP0_UI_OSK_LOCKED_RGB);
    CHECK_RGB(d->primary_pressed, CP0_UI_OSK_ENTER_PRESSED_RGB);
    CHECK_RGB(d->inverted, CP0_UI_OSK_ARMED_RGB);
    CHECK_RGB(d->inverted, CP0_ZONE_LOCKED_RGB);
    CHECK_RGB(d->on_inverted, CP0_UI_OSK_ARMED_LABEL_RGB);
    CHECK_RGB(d->scrollbar, CP0_UI_LIST_SCROLLBAR_RGB);
    CHECK_RGB(d->value, CP0_UI_LIST_VALUE_RGB);
    CHECK_RGB(d->accent_dot, CP0_UI_LIST_ACCENT_RGB);
    CHECK_RGB(d->accent_dot, CP0_UI_LIST_DOT_RUNNING_RGB);
    CHECK_RGB(d->text, CP0_UI_LIST_DOT_IDLE_RGB);
    CHECK_RGB(d->chevron, CP0_UI_ROLLER_CHEVRON_RGB);
    CHECK_RGB(d->zone_band, CP0_ZONE_BAND_RGB);
    CHECK_RGB(d->zone_write, CP0_ZONE_WRITE_RGB);
    CHECK_RGB(d->zone_box, CP0_ZONE_BOX_RGB);
    CHECK_RGB(d->zone_box_border, CP0_ZONE_BOX_BORDER_RGB);
    CHECK_RGB(d->zone_key, CP0_ZONE_KEY_RGB);
    CHECK_RGB(d->zone_key_pressed, CP0_ZONE_KEY_PRESSED_RGB);
    CHECK_RGB(d->zone_lit, CP0_ZONE_LIT_RGB);
    CHECK_RGB(d->zone_label, CP0_ZONE_LABEL_RGB);
    CHECK_RGB(d->zone_box_label, CP0_ZONE_BOX_LABEL_RGB);
    CHECK_RGB(d->zone_ink, CP0_ZONE_INK_RGB);
    CHECK_RGB(d->zone_reject, CP0_ZONE_REJECT_RGB);

    /* derived fields from literals (file of today's value) */
    CHECK_RGB(d->surface_tile, 0x1E1E1E);          /* native_ui.cpp kTileBg, switcher_view.cpp kCard */
    CHECK_RGB(d->tile_checked, 0x262626);          /* native_ui.cpp */
    CHECK_RGB(d->tile_pressed, 0x33414D);          /* native_ui.cpp, switcher_view.cpp kCardPressed */
    CHECK_RGB(d->icon_plate, d->surface_tile);     /* no icon plate in Dark (native_ui.cpp draws none) */
    CHECK_RGB(d->bubble_bg, 0x2B2B2B);             /* cp0_ui_text_field.cpp kBubbleBg */
    CHECK_RGB(d->bubble_pressed, 0x454545);        /* kBubbleBgPressed */
    CHECK_RGB(d->toast_bg, 0x1F3A5F);              /* launcher_toast.cpp, ui_loading.cpp */
    CHECK_RGB(d->help_bg, 0x10151C);               /* cli / python terminal help */
    CHECK_RGB(d->osd_bg, 0x20242C);                /* launcher_media_osd.cpp */
    CHECK_RGB(d->sudo_bg, 0x1A1A2E);               /* cp0_sudo_async.cpp */
    CHECK_RGB(d->button_busy, 0x242424);           /* ui_app_quickctl.cpp */
    CHECK_RGB(d->button_unavailable, 0x181818);
    CHECK_RGB(d->button_pressed_neutral, 0x3C3C3C);
    CHECK_RGB(d->switcher_close_key, 0x2E2E32);    /* switcher_view.cpp kCloseKey */
    CHECK_RGB(d->accent_fill, d->accent);          /* pressed buttons / keys, move badge: the accent today */
    CHECK_RGB(d->signal_off, 0x4D4D4D);            /* cp0_ui_roller_widget.cpp kBarOff */
    CHECK_RGB(d->bubble_edge, 0x5A5A5A);
    CHECK_RGB(d->osd_border, 0x3A404A);
    CHECK_RGB(d->osd_bar_track, 0x555C66);
    CHECK_RGB(d->text_body, 0xE0E0E0);             /* dialog / info body */
    CHECK_RGB(d->text_switcher, 0xF2F2F2);
    CHECK_RGB(d->text_help, 0xF0F6FC);
    CHECK_RGB(d->placeholder, 0x666666);
    CHECK_RGB(d->text_off, 0xB0B0B0);
    CHECK_RGB(d->text_disabled, 0x707070);
    CHECK_RGB(d->text_note, 0x8A929B);
    CHECK_RGB(d->switcher_muted, 0x9B9BA1);
    CHECK_RGB(d->sudo_hint, 0x808090);
    CHECK_RGB(d->on_accent, 0x101010);
    CHECK_RGB(d->knob, 0xFFFFFF);
    CHECK_RGB(d->strip_glyph, 0xFFFFFF);           /* cp0_statusbar.c battery, SSH blink (the clock stays white) */
    CHECK_RGB(cp0_ui_theme_mix(d->line, d->text_muted, 33), 0x5A5A5A); /* the strip's Bluetooth idle (StatusStrip) */
    CHECK_RGB(d->sudo_accent, 0x4A9EFF);
    CHECK_RGB(d->loading_spinner, 0x3B6FA0);
    CHECK_RGB(d->osd_accent, 0xF2C94C);
    CHECK_RGB(d->signal_on, 0x33CC33);
    CHECK_RGB(d->resident, 0x35C25A);
    CHECK_RGB(d->ok_button, 0x1E6B47);
    CHECK_RGB(d->ok_button_pressed, 0x2A8A5C);
    CHECK_RGB(d->ok_button_text, 0xC8FFD8);
    CHECK_RGB(d->ok_bright, 0x66FF99);
    CHECK_RGB(d->switcher_warn, 0xE7A31A);
    CHECK_RGB(d->alert_reminder, 0xFFAA00);
    CHECK_RGB(d->warn_button, 0x8A5A12);
    CHECK_RGB(d->warn_button_pressed, 0xB07418);
    CHECK_RGB(d->warn_button_dim, 0x3A3020);
    CHECK_RGB(d->destructive, 0xFF8A8E);
    CHECK_RGB(d->error_soft, 0xFF6B6B);
    CHECK_RGB(d->sudo_error, 0xFF5555);
    CHECK_RGB(d->alert_tint, 0xFF0000);
    CHECK_RGB(d->alert_bg, 0x160000);
    CHECK_RGB(d->alert_border, 0xFF3030);
    CHECK_RGB(d->alert_text, 0xFF4444);
    CHECK_RGB(d->alert_reminder_bg, 0x171717);
    CHECK_RGB(d->danger_button, 0x8E2B2B);
    CHECK_RGB(d->danger_button_pressed, 0xB03A3A);
    CHECK_RGB(d->danger_button_dim, 0x3A2020);
    CHECK_RGB(d->zone_guide_ink, 0x6E7878);        /* settings_strokes_page.cpp kGuideInk */
}

/* ---- every theme fills every field ---- */
static void test_all_fields_filled(void)
{
    CHECK(sizeof(cp0_ui_theme_t) == (size_t)FIELD_COUNT * sizeof(uint32_t)); /* uint32_t only, no padding */
    CHECK(FIELD_COUNT > CP0_UI_THEME_CORE_FIELDS);
    for (int id = 0; id < cp0_ui_theme_count(); id++) {
        const cp0_ui_theme_t *t = cp0_ui_theme_by_id(id);
        const uint32_t *f = fields(t);
        for (int i = 0; i < FIELD_COUNT; i++) {
            const int is_bg = &f[i] == &t->bg;
            if (f[i] > 0xFFFFFFu || (f[i] == 0 && !is_bg)) {
                fprintf(stderr, "%s: field %d = #%06lX (unset or out of range)\n", cp0_ui_theme_name(id), i,
                        (unsigned long)f[i]);
                failures++;
            }
        }
    }
}

/* ---- contrast floors ---- */
static void test_contrast_floors(void)
{
    for (int id = 0; id < cp0_ui_theme_count(); id++) {
        const cp0_ui_theme_t *t = cp0_ui_theme_by_id(id);
        const int hc = id == CP0_UI_THEME_HIGH_CONTRAST;
        const double text_floor = hc ? 7.0 : 4.5, state_floor = hc ? 4.5 : 3.0;
        check_floor(id, "text / bg", t->text, t->bg, text_floor);
        check_floor(id, "text / surface", t->text, t->surface, text_floor);
        check_floor(id, "text_muted / bg", t->text_muted, t->bg, text_floor);
        check_floor(id, "accent / bg", t->accent, t->bg, state_floor);
        check_floor(id, "ok / bg", t->ok, t->bg, state_floor);
        check_floor(id, "warn / bg", t->warn, t->bg, state_floor);
        check_floor(id, "error / bg", t->error, t->bg, state_floor);
    }
    /* the formula against known pairs */
    CHECK(fabs(contrast(0xFFFFFF, 0x000000) - 21.0) < 1e-9);
    CHECK(fabs(contrast(0x777777, 0xFFFFFF) - 4.48) < 0.01);
}

/* ---- labels on fills and the other pairs of report 068 (T7) ----
 * One pair list for every theme: text >= 4.5 (High contrast >= 7), glyphs >= 3. Dark keeps today's values, so its
 * known-low pairs (report 068) are listed as exceptions, by name; any other Dark pair must pass too. */
struct pair_spec {
    const char *what;
    size_t fg, bg; /* offsets into cp0_ui_theme_t */
    int glyph;     /* 1: a glyph / mark (3:1), 0: text */
};
#define PAIR(fg, bg, glyph) {#fg " / " #bg, offsetof(cp0_ui_theme_t, fg), offsetof(cp0_ui_theme_t, bg), glyph}
static const struct pair_spec k_pairs[] = {
    PAIR(text, accent_fill, 0),       /* pressed button label, move badge glyph */
    PAIR(destructive, accent_fill, 0), /* destructive dialog button, pressed */
    PAIR(on_accent, accent, 0),       /* TextField selected text */
    PAIR(text, primary, 0),           /* dialog primary button */
    PAIR(text, primary_pressed, 0),
    PAIR(text_field, primary, 0),     /* OSK Enter / locked key */
    PAIR(text_field, primary_pressed, 0),
    PAIR(on_inverted, inverted, 0),   /* armed OSK modifier */
    PAIR(ok_button_text, ok_button, 0), /* Quick controls On */
    PAIR(text, warn_button, 0),       /* Quick controls Reboot */
    PAIR(text, danger_button, 0),     /* Quick controls Shutdown */
    PAIR(destructive, button, 0),
    PAIR(destructive, surface, 0),
    PAIR(title, bg, 0),
    PAIR(error, bg, 0),
    PAIR(error, surface, 0),
    PAIR(placeholder, surface, 0),
    PAIR(value, selection, 0),
    PAIR(text_muted, selection, 0),
    PAIR(sudo_hint, sudo_bg, 0),
    PAIR(sudo_error, sudo_bg, 0),
    PAIR(alert_text, alert_bg, 0),
    PAIR(signal_off, bg, 1),
};
/* Dark's known-low pairs (report 068): today's look, left as it is */
static const char *const k_dark_exceptions[] = {
    "text / accent_fill",             /* 3.05: white on the accent blue */
    "destructive / accent_fill",      /* 1.35 */
    "text_field / primary_pressed",   /* 4.01 */
    "placeholder / surface",          /* 2.97 */
    "sudo_hint / sudo_bg",            /* 4.39 */
    "signal_off / bg",                /* 2.48 */
};

static int dark_exception(const char *what)
{
    for (size_t i = 0; i < sizeof(k_dark_exceptions) / sizeof(k_dark_exceptions[0]); i++)
        if (strcmp(what, k_dark_exceptions[i]) == 0) return 1;
    return 0;
}

static uint32_t at(const cp0_ui_theme_t *t, size_t off) { return *(const uint32_t *)(const void *)((const char *)t + off); }

static void test_pair_floors(void)
{
    for (int id = 0; id < cp0_ui_theme_count(); id++) {
        const cp0_ui_theme_t *t = cp0_ui_theme_by_id(id);
        const int hc = id == CP0_UI_THEME_HIGH_CONTRAST;
        for (size_t i = 0; i < sizeof(k_pairs) / sizeof(k_pairs[0]); i++) {
            const struct pair_spec *p = &k_pairs[i];
            const uint32_t fg = at(t, p->fg), bg = at(t, p->bg);
            if (id == CP0_UI_THEME_DARK && dark_exception(p->what)) {
                CHECK(contrast(fg, bg) < (p->glyph ? 3.0 : 4.5)); /* still known-low: drop it from the list if fixed */
                continue;
            }
            check_floor(id, p->what, fg, bg, p->glyph ? 3.0 : hc ? 7.0 : 4.5);
        }
    }
}

/* ---- the home icon plate (report 068, T9) ----
 * App icons are drawn for Dark's tile (one hue + ink #14181C or white, ICON-PALETTE): on a light tile, white and pale
 * parts vanish. A theme with a light tile has a plate behind the icon as dark as Dark's tile (white on it within 5 % of
 * white on #1E1E1E); a theme with a dark tile has none (icon_plate == surface_tile, native_ui.cpp draws no plate). */
static int light_tile(uint32_t c) /* the table's CP0_THEME_IS_LIGHT: 0.2 R + 0.7 G + 0.1 B above mid-grey */
{
    return ((c >> 16) & 0xFF) * 2 + ((c >> 8) & 0xFF) * 7 + (c & 0xFF) > 128 * 10;
}

static void test_icon_plate(void)
{
    const double dark_white = contrast(0xFFFFFF, cp0_ui_theme_by_id(CP0_UI_THEME_DARK)->surface_tile);
    CHECK(light_tile(cp0_ui_theme_by_id(CP0_UI_THEME_LIGHT)->surface_tile));
    for (int id = 0; id < cp0_ui_theme_count(); id++) {
        const cp0_ui_theme_t *t = cp0_ui_theme_by_id(id);
        if (light_tile(t->surface_tile)) {
            CHECK(t->icon_plate != t->surface_tile);
            check_floor(id, "white icon part / icon_plate", 0xFFFFFF, t->icon_plate, 0.95 * dark_white);
            check_floor(id, "icon_plate / surface_tile", t->icon_plate, t->surface_tile, 3.0); /* the plate's edge */
            check_floor(id, "icon_plate / tile_checked", t->icon_plate, t->tile_checked, 3.0);
        } else {
            CHECK_RGB(t->icon_plate, t->surface_tile);
        }
    }
    const cp0_ui_theme_t *l = cp0_ui_theme_by_id(CP0_UI_THEME_LIGHT);
    CHECK_RGB(l->icon_plate, cp0_ui_theme_mix(l->text, l->surface, 6)); /* the rule: text, a touch toward the surface */
}

/* ---- ids, names, the active theme ---- */
static void test_ids(void)
{
    CHECK(cp0_ui_theme_count() == 4);
    CHECK(strcmp(cp0_ui_theme_name(0), "Dark") == 0);
    CHECK(strcmp(cp0_ui_theme_name(1), "Light") == 0);
    CHECK(strcmp(cp0_ui_theme_name(2), "High contrast") == 0);
    CHECK(strcmp(cp0_ui_theme_name(3), "Green terminal") == 0);
    CHECK(cp0_ui_theme_name(-1) == NULL);
    CHECK(cp0_ui_theme_name(4) == NULL);

    /* Dark until set */
    CHECK(cp0_ui_theme_id() == CP0_UI_THEME_DARK);
    CHECK(cp0_ui_theme() == cp0_ui_theme_by_id(CP0_UI_THEME_DARK));
    for (int id = 0; id < cp0_ui_theme_count(); id++) {
        CHECK(cp0_ui_theme_set(id) == id);
        CHECK(cp0_ui_theme_id() == id);
        CHECK(cp0_ui_theme() == cp0_ui_theme_by_id(id));
    }
    CHECK(cp0_ui_theme_set(CP0_UI_THEME_LIGHT) == CP0_UI_THEME_LIGHT);
    CHECK(cp0_ui_theme_set(99) == CP0_UI_THEME_DARK); /* unknown: Dark */
    CHECK(cp0_ui_theme() == cp0_ui_theme_by_id(CP0_UI_THEME_DARK));
    CHECK(cp0_ui_theme_set(-1) == CP0_UI_THEME_DARK);
    CHECK(cp0_ui_theme_by_id(7) == cp0_ui_theme_by_id(CP0_UI_THEME_DARK));
    CHECK(cp0_ui_theme_by_id(CP0_UI_THEME_LIGHT) != cp0_ui_theme_by_id(CP0_UI_THEME_DARK));
}

/* ---- the derivation rule ---- */
static void test_mix(void)
{
    CHECK_RGB(cp0_ui_theme_mix(0x000000, 0xFFFFFF, 0), 0x000000);
    CHECK_RGB(cp0_ui_theme_mix(0x000000, 0xFFFFFF, 100), 0xFFFFFF);
    CHECK_RGB(cp0_ui_theme_mix(0x000000, 0xFFFFFF, 50), 0x808080); /* 127.5 rounds up */
    CHECK_RGB(cp0_ui_theme_mix(0x102030, 0x302010, 50), 0x202020);
    CHECK_RGB(cp0_ui_theme_mix(0x123456, 0xABCDEF, -5), 0x123456);  /* clamped */
    CHECK_RGB(cp0_ui_theme_mix(0x123456, 0xABCDEF, 150), 0xABCDEF);
    /* the tables use the same rule: a few derived fields of the new themes, recomputed from their core tokens */
    const cp0_ui_theme_t *l = cp0_ui_theme_by_id(CP0_UI_THEME_LIGHT);
    CHECK_RGB(l->primary, cp0_ui_theme_mix(l->accent, l->bg, 72));
    CHECK_RGB(l->accent_fill, cp0_ui_theme_mix(l->accent, l->bg, 82));
    CHECK_RGB(l->on_accent, l->surface);
    CHECK_RGB(l->text_body, cp0_ui_theme_mix(l->text, l->text_muted, 30));
    CHECK_RGB(l->value, l->ok);
    const cp0_ui_theme_t *g = cp0_ui_theme_by_id(CP0_UI_THEME_GREEN_TERMINAL);
    CHECK_RGB(g->danger_button, cp0_ui_theme_mix(g->error, g->button, 65));
    CHECK_RGB(g->strip_glyph, g->text);
}

static void dump(void)
{
    for (int id = 0; id < cp0_ui_theme_count(); id++) {
        const uint32_t *f = fields(cp0_ui_theme_by_id(id));
        printf("%s:", cp0_ui_theme_name(id));
        for (int i = 0; i < FIELD_COUNT; i++) printf(" %06lX", (unsigned long)f[i]);
        printf("\n");
    }
}

int main(int argc, char **argv)
{
    test_dark_is_today();
    test_all_fields_filled();
    test_contrast_floors();
    test_pair_floors();
    test_icon_plate();
    test_ids();
    test_mix();
    if (argc > 1 && strcmp(argv[1], "-v") == 0) dump();
    if (failures) {
        fprintf(stderr, "test_ui_theme: %d failure(s)\n", failures);
        return 1;
    }
    printf("test_ui_theme: OK (%d themes, %d fields each)\n", cp0_ui_theme_count(), FIELD_COUNT);
    return 0;
}
