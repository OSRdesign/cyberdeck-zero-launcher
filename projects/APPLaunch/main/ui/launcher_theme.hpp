/*
 * SPDX-License-Identifier: MIT
 *
 * The launcher's colour theme (report 067, launcher themes step 1): the stored choice applied once at start.
 *
 *   Settings > Theme: Dark (the default) / Light / High contrast / Green terminal; config key "theme" (the
 *   cp0_ui_theme.h id), absent or unknown = Dark (model/theme_mode_model.hpp). Written with SetManyAndSave (one
 *   transaction: a full config store, 64 keys, refuses it and the page says so).
 *
 *   apply_at_start() runs in main.cpp's setup, after the services exist and before launcher_ui::init() builds any
 *   screen: every widget reads cp0_ui_theme() as it is created, so the theme is the one this launcher started with
 *   until it ends. A change is stored, then the launcher restarts (exit status 76, as PDA mode); no live switching.
 *
 * LVGL thread (start-up and Settings).
 */
#pragma once

namespace launcher_theme {

/* Read the stored choice and make it the active theme (cp0_ui_theme_set). Returns the id applied. */
int apply_at_start();

/* The theme this launcher started with (the active theme's id). */
int mode();

/* Store a choice for the next start (nothing changes on screen). False when it is not a theme id or could not be
 * saved. */
bool store(int mode);

} // namespace launcher_theme
