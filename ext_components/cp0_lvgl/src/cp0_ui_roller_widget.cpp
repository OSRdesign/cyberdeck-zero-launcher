/*
 * SPDX-License-Identifier: MIT
 *
 * The roller list of the responsive shell (see cp0_ui_widgets.hpp; maths in cp0_ui_roller.c).
 *
 * Objects: body (the roller's rectangle, clips) > highlight bar (fixed, centre row), list (scrolls; one flex column
 * of rows padded by edge_pad above and below so every row can reach the centre; snap: centre), chevrons (fixed).
 * Row i is centred at scroll offset i * row_h. Only the rows near the centre are restyled when it moves.
 */

#include "cp0_ui_widgets.hpp"

#include "cp0_font_service.hpp"
#include "cp0_ui_metrics_lvgl.h"
#include "cp0_ui_theme.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>

namespace cp0 {
namespace ui {
namespace {

/* Colours: the active theme (cp0_ui_theme.h), read when a row is built or filled: text (labels), value (the green of
 * today's Settings hints, "ok:enter"), accent (check, switch / slider / spinner fill: the home grid's selection blue),
 * line (tracks), knob, signal_on / signal_off (the status bar's Wi-Fi bars, cp0_statusbar.c BAR_ON / BAR_OFF),
 * text_muted (lock, note, Nav chevron: the text fields' label grey), selection (the bar), chevron (the scroll chevrons). */

/* The status bar's Wi-Fi icon (cp0_statusbar.c): four bars 8 px wide on a 12 px pitch, 9 / 15 / 21 / 28 px high in a
 * 30 px block, radius 3; here scaled so the block is as high as the row's value text. */
constexpr int kBarDesignH = 30;
constexpr int kBarDesign[4] = {9, 15, 21, 28};

struct NetworkGlyphs {
    int glyph;      /* block height: the centre row's value text size */
    int bar_w, pitch, radius;
    int bar_h[4];
    int block_w;    /* the four bars */
    int lock_w, lock_h;
};

int scaled(int design, int glyph) { return (design * glyph + kBarDesignH / 2) / kBarDesignH; }

NetworkGlyphs network_glyphs(const cp0_ui_roller_page_t &l)
{
    NetworkGlyphs g{};
    g.glyph = std::max(8, l.value_px);
    g.bar_w = std::max(2, scaled(8, g.glyph));
    g.pitch = std::max(g.bar_w + 1, scaled(12, g.glyph));
    g.radius = std::max(1, scaled(3, g.glyph));
    for (int i = 0; i < 4; ++i) g.bar_h[i] = std::max(2, scaled(kBarDesign[i], g.glyph));
    g.block_w = 3 * g.pitch + g.bar_w;
    g.lock_h = std::max(8, g.glyph * 4 / 5);
    g.lock_w = std::max(6, g.lock_h * 3 / 4);
    return g;
}

int text_width(const char *text, const lv_font_t *font)
{
    if (!text || !font) return 0;
    lv_point_t size{};
    lv_text_get_size(&size, text, font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    return size.x;
}

lv_obj_t *plain(lv_obj_t *parent)
{
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    return obj;
}

/* Widgets whose class joins the default group must not: the roller's list takes the keys. */
void leave_group(lv_obj_t *obj)
{
    if (obj && lv_obj_get_group(obj)) lv_group_remove_obj(obj);
}

/* controls follow the centre row's text size */
int switch_h(const cp0_ui_roller_page_t &l) { return std::max(16, l.text_px); }
int switch_w(const cp0_ui_roller_page_t &l) { return switch_h(l) * 9 / 5; }
int slider_w(const cp0_ui_roller_page_t &l) { return l.roller_w / 3; }
int slider_h(const cp0_ui_roller_page_t &l) { return std::max(6, l.text_px / 4); }
int spinner_size(const cp0_ui_roller_page_t &l) { return std::max(12, l.value_px); }

/* Row text: Montserrat (the home grid's face), bold on the centre row; FreeType so any name renders */
const lv_font_t *row_font(int px, bool bold)
{
    return cp0_fonts().get(bold ? "Montserrat-Bold.ttf" : "Montserrat-Medium.ttf", static_cast<uint16_t>(px));
}

/* A Nav row's chevron (RowSpec::chevron): CompactList's Open / Edit chevron (cp0_ui_list.h: U+203A of Montserrat
 * Medium, the label grey, CHEVRON_PCT of the label size, its box CHEVRON_W_PCT of that), sized for the centre row's
 * text like the Network glyphs (the row fades away from the centre). */
cp0_ui_list_layout_t chevron_metrics(const cp0_ui_roller_page_t &l)
{
    cp0_ui_list_layout_t metrics{};
    metrics.text_px = l.text_px;
    return metrics;
}

int chevron_w(const cp0_ui_roller_page_t &l)
{
    const cp0_ui_list_layout_t metrics = chevron_metrics(l);
    return cp0_ui_list_chevron_w(&metrics);
}

/* The glyph right-aligned in its box, the box's right edge `inset` from the row's right edge, its ink centred on the
 * row's middle; not clickable (a tap reaches the row). */
lv_obj_t *make_chevron(lv_obj_t *row, const cp0_ui_roller_page_t &l)
{
    const cp0_ui_list_layout_t metrics = chevron_metrics(l);
    const lv_font_t *font = row_font(cp0_ui_list_chevron_px(&metrics), false);
    const int box_w = cp0_ui_list_chevron_w(&metrics);
    const char *text = CP0_UI_LIST_CHEVRON_TEXT;
    int line_h = l.row_h, ink_top = 0, ink_h = l.row_h;
    if (font) {
        lv_font_glyph_dsc_t glyph{};
        if (!lv_font_get_glyph_dsc(font, &glyph, CP0_UI_LIST_CHEVRON_CODEPOINT, 0)) {
            text = CP0_UI_LIST_CHEVRON_FALLBACK; /* a font without U+203A */
            lv_font_get_glyph_dsc(font, &glyph, static_cast<uint32_t>(CP0_UI_LIST_CHEVRON_FALLBACK[0]), 0);
        }
        line_h = lv_font_get_line_height(font);
        ink_top = (line_h - font->base_line) - glyph.box_h - glyph.ofs_y;
        ink_h = glyph.box_h;
    }
    lv_obj_t *chevron = lv_label_create(row);
    lv_obj_remove_flag(chevron, LV_OBJ_FLAG_CLICKABLE);
    lv_label_set_long_mode(chevron, LV_LABEL_LONG_MODE_CLIP);
    lv_label_set_text(chevron, text);
    if (font) lv_obj_set_style_text_font(chevron, font, 0);
    lv_obj_set_style_text_color(chevron, lv_color_hex(cp0_ui_theme()->text_muted), 0); /* CP0_UI_LIST_CHEVRON_RGB */
    lv_obj_set_style_text_align(chevron, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_size(chevron, box_w, line_h);
    lv_obj_set_pos(chevron, l.roller_w - l.inset - box_w, cp0_ui_list_chevron_y(l.row_h, ink_top, ink_h));
    return chevron;
}

} // namespace

Roller::Roller(lv_obj_t *parent, const cp0_ui_roller_page_t &layout, RollerEvents events)
    : layout_(layout), events_(std::move(events))
{
    body_ = plain(parent);
    lv_obj_set_size(body_, layout_.roller_w, layout_.body_h);
    lv_obj_set_pos(body_, layout_.roller_x, layout_.body_y);
    lv_obj_add_event_cb(body_, body_delete_cb, LV_EVENT_DELETE, this);

    bar_ = plain(body_);
    lv_obj_set_size(bar_, layout_.roller_w, layout_.row_h);
    lv_obj_set_pos(bar_, 0, layout_.edge_pad);
    lv_obj_set_style_bg_color(bar_, lv_color_hex(cp0_ui_theme()->selection), 0); /* CP0_UI_ROLLER_BAR_RGB */
    lv_obj_set_style_bg_opa(bar_, LV_OPA_COVER, 0);

    list_ = lv_obj_create(body_);
    lv_obj_remove_style_all(list_);
    lv_obj_set_size(list_, layout_.roller_w, layout_.list_h);
    lv_obj_set_pos(list_, 0, 0);
    lv_obj_set_style_pad_top(list_, layout_.edge_pad, 0);
    lv_obj_set_style_pad_bottom(list_, layout_.edge_pad, 0);
    lv_obj_set_flex_flow(list_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(list_, LV_DIR_VER);
    lv_obj_set_scroll_snap_y(list_, LV_SCROLL_SNAP_CENTER);
    lv_obj_set_scrollbar_mode(list_, LV_SCROLLBAR_MODE_OFF);
    lv_obj_remove_flag(list_, LV_OBJ_FLAG_SCROLL_WITH_ARROW);
    lv_obj_remove_flag(list_, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_add_event_cb(list_, list_event_cb, LV_EVENT_ALL, this);

    // chevrons: two strokes, chevron_px wide (0.55 x the row), half as high, centred in the roller column (the box:
    // cp0_ui_roller_chevron_size, which the status line keeps clear of)
    int box_w = 0, box_h = 0, stroke = 0;
    cp0_ui_roller_chevron_size(&layout_, &box_w, &box_h, &stroke);
    const int cw = box_w - 2 * stroke;
    const int ch = cw / 2;
    up_points_[0] = {static_cast<lv_value_precise_t>(stroke), static_cast<lv_value_precise_t>(ch + stroke)};
    up_points_[1] = {static_cast<lv_value_precise_t>(cw / 2 + stroke), static_cast<lv_value_precise_t>(stroke)};
    up_points_[2] = {static_cast<lv_value_precise_t>(cw + stroke), static_cast<lv_value_precise_t>(ch + stroke)};
    for (int i = 0; i < 3; ++i) {
        down_points_[i].x = up_points_[i].x;
        down_points_[i].y = static_cast<lv_value_precise_t>(ch + 2 * stroke) - up_points_[i].y;
    }
    up_ = lv_line_create(body_);
    lv_line_set_points(up_, up_points_, 3);
    down_ = lv_line_create(body_);
    lv_line_set_points(down_, down_points_, 3);
    for (lv_obj_t *arrow : {up_, down_}) {
        lv_obj_set_size(arrow, box_w, box_h);
        lv_obj_set_style_line_width(arrow, stroke, 0);
        lv_obj_set_style_line_color(arrow, lv_color_hex(cp0_ui_theme()->chevron), 0); /* CP0_UI_ROLLER_CHEVRON_RGB */
        lv_obj_set_style_line_rounded(arrow, true, 0);
        lv_obj_remove_flag(arrow, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_flag(arrow, LV_OBJ_FLAG_HIDDEN);
    }
    lv_obj_align(up_, LV_ALIGN_TOP_MID, 0, layout_.gap / 2);
    lv_obj_align(down_, LV_ALIGN_BOTTOM_MID, 0, -layout_.gap / 2);
}

Roller::~Roller()
{
    if (body_) {
        lv_obj_remove_event_cb_with_user_data(body_, body_delete_cb, this);
        lv_obj_delete(body_);
    }
}

void Roller::body_delete_cb(lv_event_t *event)
{
    auto *self = static_cast<Roller *>(lv_event_get_user_data(event));
    if (!self) return;
    self->body_ = self->bar_ = self->list_ = self->up_ = self->down_ = nullptr;
    self->rows_.clear();
}

void Roller::set_rows(const std::vector<RowSpec> &rows, int selected, bool wrap)
{
    if (!list_) return;
    wrap_ = wrap;
    target_ = -1;
    // Deleting the rows shrinks the list and LVGL readjusts its scroll (LV_EVENT_SCROLL): the old rows must be gone
    // from rows_ first, and scroll events are ignored until the new rows are built and styled.
    rebuilding_ = true;
    rows_.clear();
    lv_anim_delete(list_, nullptr);
    lv_obj_clean(list_);
    rows_.reserve(rows.size());
    for (const RowSpec &spec : rows) {
        rows_.push_back(Row{});
        rows_.back().spec = spec;
    }
    for (int i = 0; i < count(); ++i) build_row(i);
    selected_ = rows_.empty() ? 0 : std::clamp(selected, 0, count() - 1);
    lv_obj_update_layout(list_);
    for (int i = 0; i < count(); ++i) style_row(i, true);
    rebuilding_ = false;
    lv_obj_scroll_to_y(list_, selected_ * layout_.row_h, LV_ANIM_OFF);
    update_chevrons();
}

void Roller::build_row(int index)
{
    Row &row = rows_[static_cast<size_t>(index)];
    const cp0_ui_theme_t &theme = *cp0_ui_theme();
    row.obj = lv_obj_create(list_);
    lv_obj_remove_style_all(row.obj);
    lv_obj_set_size(row.obj, layout_.roller_w, layout_.row_h);
    lv_obj_remove_flag(row.obj, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(row.obj, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_user_data(row.obj, reinterpret_cast<void *>(static_cast<intptr_t>(index)));
    lv_obj_add_event_cb(row.obj, row_event_cb, LV_EVENT_CLICKED, this);

    row.label = lv_label_create(row.obj);
    lv_label_set_long_mode(row.label, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_remove_flag(row.label, LV_OBJ_FLAG_SCROLLABLE); /* dots: not scrollable (Page's caption, cp0_ui_page.cpp) */
    lv_obj_set_style_text_color(row.label, lv_color_hex(theme.text), 0);

    switch (row.spec.kind) {
    case RowKind::Nav:
        row.value = lv_label_create(row.obj);
        lv_obj_set_style_text_color(row.value, lv_color_hex(theme.value), 0);
        break;
    case RowKind::Choice:
        row.value = lv_label_create(row.obj);
        lv_label_set_text(row.value, LV_SYMBOL_OK);
        lv_obj_set_style_text_color(row.value, lv_color_hex(theme.accent), 0);
        row.note = lv_label_create(row.obj); /* the optional grey note (RowSpec::value); hidden while empty */
        lv_obj_set_style_text_color(row.note, lv_color_hex(theme.text_muted), 0);
        lv_obj_remove_flag(row.note, LV_OBJ_FLAG_SCROLLABLE); /* dots: not scrollable (see row.label) */
        break;
    case RowKind::Toggle:
        row.control = lv_switch_create(row.obj);
        leave_group(row.control);
        lv_obj_remove_flag(row.control, LV_OBJ_FLAG_CLICKABLE); /* a tap acts on the row, like Enter */
        lv_obj_set_size(row.control, switch_w(layout_), switch_h(layout_));
        lv_obj_set_style_bg_color(row.control, lv_color_hex(theme.line), LV_PART_MAIN);
        lv_obj_set_style_bg_color(row.control, lv_color_hex(theme.accent), static_cast<lv_style_selector_t>(LV_PART_INDICATOR) | LV_STATE_CHECKED);
        lv_obj_set_style_bg_color(row.control, lv_color_hex(theme.knob), LV_PART_KNOB);
        break;
    case RowKind::Slider:
        row.control = lv_slider_create(row.obj);
        leave_group(row.control);
        lv_obj_set_size(row.control, slider_w(layout_), slider_h(layout_));
        lv_obj_set_style_bg_color(row.control, lv_color_hex(theme.line), LV_PART_MAIN);
        lv_obj_set_style_bg_color(row.control, lv_color_hex(theme.accent), LV_PART_INDICATOR);
        lv_obj_set_style_bg_color(row.control, lv_color_hex(theme.knob), LV_PART_KNOB);
        lv_obj_set_style_pad_all(row.control, std::max(4, layout_.text_px / 4), LV_PART_KNOB);
        lv_obj_add_event_cb(row.control, slider_event_cb, LV_EVENT_ALL, this);
        lv_obj_set_user_data(row.control, reinterpret_cast<void *>(static_cast<intptr_t>(index)));
        row.value = lv_label_create(row.obj);
        lv_obj_set_style_text_color(row.value, lv_color_hex(theme.value), 0);
        break;
    case RowKind::Info:
        row.value = lv_label_create(row.obj);
        lv_obj_set_style_text_color(row.value, lv_color_hex(theme.value), 0);
        lv_obj_set_style_text_align(row.value, LV_TEXT_ALIGN_RIGHT, 0);
        lv_label_set_long_mode(row.value, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_remove_flag(row.value, LV_OBJ_FLAG_SCROLLABLE); /* dots: not scrollable (see row.label) */
        break;
    case RowKind::Network: {
        const NetworkGlyphs g = network_glyphs(layout_);
        row.value = lv_label_create(row.obj);
        lv_obj_set_style_text_color(row.value, lv_color_hex(theme.value), 0);
        row.check = lv_label_create(row.obj);
        lv_label_set_text(row.check, LV_SYMBOL_OK);
        lv_obj_set_style_text_color(row.check, lv_color_hex(theme.accent), 0);
        // the lock: a shackle (a rounded outline) over a solid body
        row.lock = plain(row.obj);
        lv_obj_set_size(row.lock, g.lock_w, g.lock_h);
        lv_obj_t *shackle = plain(row.lock);
        lv_obj_set_size(shackle, g.lock_w * 2 / 3, g.lock_h * 2 / 3);
        lv_obj_set_style_border_width(shackle, std::max(2, g.lock_w / 6), 0);
        lv_obj_set_style_border_color(shackle, lv_color_hex(theme.text_muted), 0);
        lv_obj_set_style_border_opa(shackle, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(shackle, LV_RADIUS_CIRCLE, 0);
        lv_obj_align(shackle, LV_ALIGN_TOP_MID, 0, 0);
        lv_obj_t *body = plain(row.lock);
        lv_obj_set_size(body, g.lock_w, g.lock_h * 11 / 20);
        lv_obj_set_style_bg_color(body, lv_color_hex(theme.text_muted), 0);
        lv_obj_set_style_bg_opa(body, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(body, std::max(1, g.lock_w / 6), 0);
        lv_obj_align(body, LV_ALIGN_BOTTOM_MID, 0, 0);
        for (int i = 0; i < 4; ++i) {
            row.bars[i] = plain(row.obj);
            lv_obj_set_size(row.bars[i], g.bar_w, g.bar_h[i]);
            lv_obj_set_style_radius(row.bars[i], g.radius, 0);
            lv_obj_set_style_bg_opa(row.bars[i], LV_OPA_COVER, 0);
        }
        break;
    }
    case RowKind::Busy: {
        const int size = spinner_size(layout_);
        row.control = lv_spinner_create(row.obj);
        leave_group(row.control);
        lv_obj_remove_flag(row.control, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_size(row.control, size, size);
        lv_obj_set_style_arc_width(row.control, std::max(2, size / 7), LV_PART_MAIN);
        lv_obj_set_style_arc_width(row.control, std::max(2, size / 7), LV_PART_INDICATOR);
        lv_obj_set_style_arc_color(row.control, lv_color_hex(theme.line), LV_PART_MAIN);
        lv_obj_set_style_arc_color(row.control, lv_color_hex(theme.accent), LV_PART_INDICATOR);
        break;
    }
    }
    fill_row(row);
}

void Roller::fill_row(Row &row)
{
    lv_label_set_text(row.label, row.spec.label.c_str());
    switch (row.spec.kind) {
    case RowKind::Nav:
        lv_label_set_text(row.value, row.spec.value.c_str());
        lv_obj_set_style_text_color(
            row.value,
            lv_color_hex(row.spec.value_rgb >= 0 ? static_cast<uint32_t>(row.spec.value_rgb) : cp0_ui_theme()->value), 0);
        if (row.spec.chevron && !row.chevron) row.chevron = make_chevron(row.obj, layout_);
        if (row.chevron) {
            if (row.spec.chevron) lv_obj_remove_flag(row.chevron, LV_OBJ_FLAG_HIDDEN);
            else lv_obj_add_flag(row.chevron, LV_OBJ_FLAG_HIDDEN);
        }
        break;
    case RowKind::Slider:
    case RowKind::Info:
        lv_label_set_text(row.value, row.spec.value.c_str());
        break;
    case RowKind::Network: {
        // connected: the check; otherwise the value ("Saved"), if any
        lv_label_set_text(row.value, row.spec.on ? "" : row.spec.value.c_str());
        if (row.spec.on) lv_obj_remove_flag(row.check, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(row.check, LV_OBJ_FLAG_HIDDEN);
        if (row.spec.secured) lv_obj_remove_flag(row.lock, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(row.lock, LV_OBJ_FLAG_HIDDEN);
        const cp0_ui_theme_t &theme = *cp0_ui_theme();
        for (int i = 0; i < 4; ++i)
            lv_obj_set_style_bg_color(row.bars[i], lv_color_hex(i < row.spec.bars ? theme.signal_on : theme.signal_off), 0);
        break;
    }
    case RowKind::Busy:
        break;
    case RowKind::Choice:
        if (row.spec.on) lv_obj_remove_flag(row.value, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(row.value, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(row.note, row.spec.value.c_str());
        if (row.spec.value.empty()) lv_obj_add_flag(row.note, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_remove_flag(row.note, LV_OBJ_FLAG_HIDDEN);
        break;
    case RowKind::Toggle:
        if (row.spec.on) lv_obj_add_state(row.control, LV_STATE_CHECKED);
        else lv_obj_remove_state(row.control, LV_STATE_CHECKED);
        break;
    }
    if (row.spec.kind == RowKind::Slider) {
        lv_slider_set_range(row.control, row.spec.slider_min, row.spec.slider_max);
        lv_slider_set_value(row.control, row.spec.slider_value, LV_ANIM_OFF);
    }
}

void Roller::update_row(int index, const RowSpec &spec)
{
    if (index < 0 || index >= count()) return;
    Row &row = rows_[static_cast<size_t>(index)];
    if (spec.kind != row.spec.kind) return;
    row.spec = spec;
    fill_row(row);
    style_row(index, true);
}

/* Text 8 % smaller (at least 70 %) and 20 % fainter (at least 35 %) per row away from the centre; the centre row is
 * bold; values are 0.9 x the label size. */
void Roller::style_row(int index, bool force)
{
    Row &row = rows_[static_cast<size_t>(index)];
    const int distance = std::abs(index - selected_);
    if (!force && row.distance == distance) return;
    row.distance = distance;

    const int px = cp0_ui_roller_text_px(layout_.text_px, distance);
    const int value_px = cp0_ui_roller_text_px(layout_.value_px, distance);
    /* the centre row is bold; a connected network always */
    const bool bold = distance == 0 || (row.spec.kind == RowKind::Network && row.spec.on);
    const lv_font_t *font = row_font(px, bold);
    const lv_font_t *value_font = row_font(value_px, false);
    lv_obj_set_style_opa(row.obj, static_cast<lv_opa_t>(cp0_ui_roller_opa(distance)), 0);
    lv_obj_set_style_text_font(row.label, font, 0);

    const int inset = layout_.inset;
    if (row.spec.kind == RowKind::Info) {
        style_info(row, distance, font);
        return;
    }
    int right = 0; /* room taken at the right of the row */
    switch (row.spec.kind) {
    case RowKind::Nav: {
        /* with a chevron the value ends a gap left of its box (CompactList's Edit row) */
        const int slot = row.spec.chevron ? chevron_w(layout_) + layout_.gap : 0;
        lv_obj_set_style_text_font(row.value, value_font, 0);
        int value_w = text_width(row.spec.value.c_str(), value_font);
        /* a value too long for the row (a time zone on a small screen) ends with dots, so that the label keeps its
         * whole width or at least a third of the row; a value that fits is drawn as before */
        const int content = layout_.roller_w - 2 * inset - slot;
        const int label_min = std::min(text_width(row.spec.label.c_str(), font), content / 3);
        const int cap = std::max(0, content - layout_.gap - label_min);
        if (value_w > cap) {
            lv_label_set_long_mode(row.value, LV_LABEL_LONG_MODE_DOTS);
            lv_obj_remove_flag(row.value, LV_OBJ_FLAG_SCROLLABLE); /* dots: not scrollable (see row.label) */
            lv_obj_set_size(row.value, cap, lv_font_get_line_height(value_font));
            value_w = cap;
        } else {
            lv_obj_set_size(row.value, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        }
        right = value_w + slot;
        lv_obj_align(row.value, LV_ALIGN_RIGHT_MID, -(inset + slot), 0);
        break;
    }
    case RowKind::Choice: {
        const lv_font_t *symbol = cp0_ui_font_px(value_px);
        lv_obj_set_style_text_font(row.value, symbol, 0);
        right = text_width(LV_SYMBOL_OK, symbol);
        lv_obj_align(row.value, LV_ALIGN_RIGHT_MID, -inset, 0);
        if (!row.spec.value.empty()) {
            /* the note sits left of the check mark's slot (kept whether the row is checked or not, so the notes line
             * up); too long for the row it ends with dots so that the label keeps its width or a third of the row */
            const int slot = right + layout_.gap;
            lv_obj_set_style_text_font(row.note, value_font, 0);
            int note_w = text_width(row.spec.value.c_str(), value_font);
            const int content = layout_.roller_w - 2 * inset - slot;
            const int label_min = std::min(text_width(row.spec.label.c_str(), font), content / 3);
            const int cap = std::max(0, content - layout_.gap - label_min);
            if (note_w > cap) {
                lv_label_set_long_mode(row.note, LV_LABEL_LONG_MODE_DOTS);
                lv_obj_set_size(row.note, cap, lv_font_get_line_height(value_font));
                note_w = cap;
            } else {
                lv_obj_set_size(row.note, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
            }
            lv_obj_align(row.note, LV_ALIGN_RIGHT_MID, -(inset + slot), 0);
            right = slot + note_w;
        }
        break;
    }
    case RowKind::Toggle:
        right = switch_w(layout_);
        lv_obj_align(row.control, LV_ALIGN_RIGHT_MID, -inset, 0);
        break;
    case RowKind::Slider: {
        const int slot = text_width("100%", row_font(layout_.value_px, false));
        lv_obj_set_style_text_font(row.value, value_font, 0);
        lv_obj_align(row.value, LV_ALIGN_RIGHT_MID, -inset, 0);
        lv_obj_align(row.control, LV_ALIGN_RIGHT_MID, -(inset + slot + layout_.gap), 0);
        right = slider_w(layout_) + layout_.gap + slot;
        break;
    }
    case RowKind::Network:
        right = style_network(row, distance, value_font);
        break;
    case RowKind::Busy:
        lv_obj_align(row.control, LV_ALIGN_RIGHT_MID, -inset, 0);
        right = spinner_size(layout_);
        break;
    case RowKind::Info:
        break;
    }
    const int label_w = layout_.roller_w - 2 * inset - (right > 0 ? right + layout_.gap : 0);
    lv_obj_set_width(row.label, std::max(0, label_w));
    lv_obj_set_height(row.label, lv_font_get_line_height(font)); /* one line: dots, never a wrap */
    lv_obj_align(row.label, LV_ALIGN_LEFT_MID, inset, 0);
}

/* Info row: key and value widths from cp0_ui_info_row at the centre row's sizes (the layout keeps still while the
 * text shrinks away from the centre); on Compact a long value wraps onto two lines at a smaller size. */
int Roller::style_info(Row &row, int distance, const lv_font_t *font)
{
    const int inset = layout_.inset;
    const lv_font_t *key_centre = row_font(layout_.text_px, true);
    const lv_font_t *value_centre = row_font(layout_.value_px, false);
    cp0_ui_info_row_t info{};
    const int wrap = cp0_ui_classify(layout_.w, layout_.h) == CP0_UI_COMPACT;
    if (cp0_ui_info_row(layout_.roller_w, inset, layout_.gap, text_width(row.spec.label.c_str(), key_centre),
                        layout_.text_px, text_width(row.spec.value.c_str(), value_centre), layout_.value_px,
                        layout_.row_h, wrap, &info) != 0)
        return 0;
    // a text that fits keeps its own width (no dots from a rounding pixel); one that does not gets the room the
    // layout gives it, on one or two lines, with dots past the last one
    if (info.key_px != layout_.text_px) {
        font = row_font(cp0_ui_roller_text_px(info.key_px, distance), distance == 0);
        lv_obj_set_style_text_font(row.label, font, 0);
    }
    const bool key_fits = !info.key_cut && info.key_lines == 1 && info.key_px == layout_.text_px;
    lv_obj_set_width(row.label, key_fits ? LV_SIZE_CONTENT : info.key_w);
    lv_obj_set_height(row.label, info.key_lines * lv_font_get_line_height(font));
    lv_obj_align(row.label, LV_ALIGN_LEFT_MID, inset, 0);
    if (row.spec.value.empty()) {
        lv_obj_add_flag(row.value, LV_OBJ_FLAG_HIDDEN);
        return 0;
    }
    lv_obj_remove_flag(row.value, LV_OBJ_FLAG_HIDDEN);
    const lv_font_t *value_font = row_font(cp0_ui_roller_text_px(info.value_px, distance), false);
    lv_obj_set_style_text_font(row.value, value_font, 0);
    const bool value_fits = !info.truncated && info.value_lines == 1 && info.value_px == layout_.value_px;
    lv_obj_set_width(row.value, value_fits ? LV_SIZE_CONTENT : info.value_w);
    lv_obj_set_height(row.value, info.value_lines * lv_font_get_line_height(value_font));
    lv_obj_align(row.value, LV_ALIGN_RIGHT_MID, -inset, 0);
    return info.value_w;
}

/* Network row, from the right edge: the four bars, the lock when secured, then the check (connected) or the value
 * ("Saved"). The glyphs keep the centre row's size (the row fades away from the centre). Returns the room taken. */
int Roller::style_network(Row &row, int /*distance*/, const lv_font_t *value_font)
{
    const NetworkGlyphs g = network_glyphs(layout_);
    const int step = std::max(2, layout_.gap / 2);
    int x = layout_.inset; /* from the row's right edge */
    for (int i = 0; i < 4; ++i)
        lv_obj_align(row.bars[i], LV_ALIGN_RIGHT_MID, -(x + (3 - i) * g.pitch), (g.glyph - g.bar_h[i]) / 2);
    x += g.block_w;
    if (row.spec.secured) {
        lv_obj_align(row.lock, LV_ALIGN_RIGHT_MID, -(x + step), 0);
        x += step + g.lock_w;
    }
    if (row.spec.on) {
        const lv_font_t *symbol = cp0_ui_font_px(layout_.value_px);
        lv_obj_set_style_text_font(row.check, symbol, 0);
        lv_obj_align(row.check, LV_ALIGN_RIGHT_MID, -(x + layout_.gap), 0);
        x += layout_.gap + text_width(LV_SYMBOL_OK, symbol);
    } else if (!row.spec.value.empty()) {
        lv_obj_set_style_text_font(row.value, value_font, 0);
        lv_obj_align(row.value, LV_ALIGN_RIGHT_MID, -(x + layout_.gap), 0);
        x += layout_.gap + text_width(row.spec.value.c_str(), value_font);
    }
    return x - layout_.inset;
}

/* Restyle the rows near the old and the new centre (the others are off screen and keep their faint style). */
void Roller::restyle_around(int previous)
{
    if (rows_.empty()) return;
    const int reach = layout_.body_h / std::max(1, layout_.row_h) / 2 + 2;
    const int first = std::max(0, std::min(previous, selected_) - reach);
    const int last = std::min(count() - 1, std::max(previous, selected_) + reach);
    for (int i = first; i <= last; ++i) style_row(i, false);
}

void Roller::update_chevrons()
{
    if (!up_ || !down_) return;
    if (selected_ > 0) lv_obj_remove_flag(up_, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(up_, LV_OBJ_FLAG_HIDDEN);
    if (selected_ + 1 < count()) lv_obj_remove_flag(down_, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(down_, LV_OBJ_FLAG_HIDDEN);
}

void Roller::set_selected(int index)
{
    if (rows_.empty() || index == selected_) return;
    const int previous = selected_;
    selected_ = std::clamp(index, 0, count() - 1);
    restyle_around(previous);
    update_chevrons();
}

void Roller::select(int index, bool animated)
{
    if (!list_ || rows_.empty()) return;
    index = std::clamp(index, 0, count() - 1);
    set_selected(index);
    target_ = animated ? index : -1;
    lv_obj_scroll_to_y(list_, index * layout_.row_h, animated ? LV_ANIM_ON : LV_ANIM_OFF);
    if (!animated) target_ = -1;
}

void Roller::set_hidden(bool hidden)
{
    if (!body_) return;
    if (hidden) lv_obj_add_flag(body_, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_remove_flag(body_, LV_OBJ_FLAG_HIDDEN);
}

void Roller::slide_by(int index, int steps)
{
    if (index < 0 || index >= count()) return;
    const RowSpec &spec = rows_[static_cast<size_t>(index)].spec;
    const int value = std::clamp(spec.slider_value + steps * std::max(1, spec.slider_step), spec.slider_min,
                                 spec.slider_max);
    if (value != spec.slider_value && events_.slide) events_.slide(index, value);
}

void Roller::on_key(uint32_t key)
{
    const bool on_slider = !rows_.empty() && rows_[static_cast<size_t>(selected_)].spec.kind == RowKind::Slider;
    switch (key) {
    case LV_KEY_UP:
    case LV_KEY_DOWN: {
        if (rows_.empty()) return;
        const int next = cp0_ui_roller_step(selected_, key == LV_KEY_UP ? -1 : 1, count(), wrap_);
        select(next, std::abs(next - selected_) == 1); /* a wrap jumps without the long scroll */
        break;
    }
    case LV_KEY_LEFT:
        if (on_slider) slide_by(selected_, -1);
        else if (events_.back) events_.back();
        break;
    case LV_KEY_RIGHT:
        if (on_slider) slide_by(selected_, 1);
        else if (!rows_.empty() && events_.activate) events_.activate(selected_);
        break;
    case LV_KEY_ENTER:
        if (!rows_.empty() && events_.activate) events_.activate(selected_);
        break;
    case LV_KEY_ESC:
        if (events_.back) events_.back();
        break;
    default:
        break;
    }
}

/* A finger drag moves the centre live; a programmatic scroll (select) keeps its target until it arrives. */
void Roller::on_scroll(lv_event_code_t code)
{
    if (!list_ || rows_.empty() || rebuilding_) return;
    const int centre = cp0_ui_roller_centre(lv_obj_get_scroll_y(list_), layout_.row_h, count());
    if (code == LV_EVENT_SCROLL_END && target_ >= 0) {
        if (centre == target_) target_ = -1;
        return;
    }
    if (target_ < 0) set_selected(centre);
}

void Roller::on_row_clicked(int index)
{
    if (index < 0 || index >= count()) return;
    if (index == selected_ && target_ < 0) {
        if (events_.activate) events_.activate(index); /* may rebuild the rows: nothing touched after it */
        return;
    }
    select(index, true);
}

void Roller::list_event_cb(lv_event_t *event)
{
    auto *self = static_cast<Roller *>(lv_event_get_user_data(event));
    if (!self) return;
    switch (lv_event_get_code(event)) {
    case LV_EVENT_KEY:
        lv_event_stop_processing(event);
        self->on_key(lv_event_get_key(event));
        break;
    case LV_EVENT_SCROLL_BEGIN:
        if (!lv_event_get_param(event)) self->target_ = -1; /* a finger took over */
        break;
    case LV_EVENT_SCROLL:
    case LV_EVENT_SCROLL_END:
        self->on_scroll(lv_event_get_code(event));
        break;
    default:
        break;
    }
}

void Roller::row_event_cb(lv_event_t *event)
{
    auto *self = static_cast<Roller *>(lv_event_get_user_data(event));
    auto *row = static_cast<lv_obj_t *>(lv_event_get_current_target(event));
    if (!self || !row) return;
    self->on_row_clicked(static_cast<int>(reinterpret_cast<intptr_t>(lv_obj_get_user_data(row))));
}

void Roller::slider_event_cb(lv_event_t *event)
{
    auto *self = static_cast<Roller *>(lv_event_get_user_data(event));
    auto *slider = static_cast<lv_obj_t *>(lv_event_get_current_target(event));
    if (!self || !slider) return;
    const int index = static_cast<int>(reinterpret_cast<intptr_t>(lv_obj_get_user_data(slider)));
    if (index < 0 || index >= self->count()) return;
    switch (lv_event_get_code(event)) {
    case LV_EVENT_PRESSED:
        if (index != self->selected_) self->select(index, true);
        break;
    case LV_EVENT_RELEASED: {
        const int value = lv_slider_get_value(slider);
        if (value != self->rows_[static_cast<size_t>(index)].spec.slider_value && self->events_.slide)
            self->events_.slide(index, value);
        break;
    }
    default:
        break;
    }
}

} // namespace ui
} // namespace cp0
