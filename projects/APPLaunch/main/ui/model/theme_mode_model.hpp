/*
 * SPDX-License-Identifier: MIT
 *
 * The launcher's colour theme setting without a service (report 067, launcher themes step 1, task T5):
 *
 *   Settings > Theme   Dark / Light / High contrast / Green terminal: the ids of cp0_ui_theme.h
 *                           (CP0_UI_THEME_DARK .. CP0_UI_THEME_GREEN_TERMINAL), in that order.
 *   config "theme"          the id as an int; absent = Dark (0), the default, today's look.
 *   parse_mode()            GetInt's reply text -> an id; anything that is not one of the ids reads as Dark.
 *
 * Plain C++, no LVGL, no service call (tests/test_theme_mode_model.cpp, which also checks the ids against
 * cp0_ui_theme.h).
 */
#pragma once

#include <string>

namespace theme_mode {

constexpr int kDark = 0; /* the default: no config key */
constexpr int kLight = 1;
constexpr int kHighContrast = 2;
constexpr int kGreenTerminal = 3;
constexpr int kCount = 4;
constexpr const char *kConfigKey = "theme";

/* id in kDark .. kCount - 1 */
bool valid(int id);

/* GetInt's reply text -> an id ("0" .. "3", surrounding white space allowed); anything else, or nothing, kDark. */
int parse_mode(const std::string &text);

} // namespace theme_mode
