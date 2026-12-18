// SPDX-License-Identifier: MIT
//
// The launcher's colour theme setting (model/theme_mode_model.hpp, report 067 T5): the config value (absent or
// unknown = Dark), and the ids and names against the theme table of cp0_lvgl (cp0_ui_theme.h).
#include "model/theme_mode_model.hpp"

#include "cp0_ui_theme.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#define CHECK(cond)                                                                   \
    do {                                                                              \
        if (!(cond)) {                                                                \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            std::exit(1);                                                             \
        }                                                                             \
    } while (0)

namespace {

void test_parse()
{
    CHECK(theme_mode::parse_mode("0") == theme_mode::kDark);
    CHECK(theme_mode::parse_mode("1") == theme_mode::kLight);
    CHECK(theme_mode::parse_mode("2") == theme_mode::kHighContrast);
    CHECK(theme_mode::parse_mode("3") == theme_mode::kGreenTerminal);
    CHECK(theme_mode::parse_mode(" 3\n") == theme_mode::kGreenTerminal);
    CHECK(theme_mode::parse_mode("") == theme_mode::kDark); // no reply: the default
    CHECK(theme_mode::parse_mode("4") == theme_mode::kDark); // unknown id
    CHECK(theme_mode::parse_mode("-1") == theme_mode::kDark);
    CHECK(theme_mode::parse_mode("12") == theme_mode::kDark);
    CHECK(theme_mode::parse_mode("Light") == theme_mode::kDark);
    CHECK(std::string(theme_mode::kConfigKey) == "theme");
}

void test_valid()
{
    for (int id = 0; id < theme_mode::kCount; ++id) CHECK(theme_mode::valid(id));
    CHECK(!theme_mode::valid(-1));
    CHECK(!theme_mode::valid(theme_mode::kCount));
}

void test_matches_theme_table()
{
    CHECK(theme_mode::kCount == cp0_ui_theme_count());
    CHECK(theme_mode::kDark == CP0_UI_THEME_DARK);
    CHECK(theme_mode::kLight == CP0_UI_THEME_LIGHT);
    CHECK(theme_mode::kHighContrast == CP0_UI_THEME_HIGH_CONTRAST);
    CHECK(theme_mode::kGreenTerminal == CP0_UI_THEME_GREEN_TERMINAL);
    // the page's rows, in this order
    CHECK(std::strcmp(cp0_ui_theme_name(theme_mode::kDark), "Dark") == 0);
    CHECK(std::strcmp(cp0_ui_theme_name(theme_mode::kLight), "Light") == 0);
    CHECK(std::strcmp(cp0_ui_theme_name(theme_mode::kHighContrast), "High contrast") == 0);
    CHECK(std::strcmp(cp0_ui_theme_name(theme_mode::kGreenTerminal), "Green terminal") == 0);
    // every parsed value is one the theme table applies as it is
    for (int id = 0; id < theme_mode::kCount; ++id)
        CHECK(cp0_ui_theme_set(theme_mode::parse_mode(std::to_string(id))) == id);
    CHECK(cp0_ui_theme_set(theme_mode::kDark) == theme_mode::kDark);
}

} // namespace

int main()
{
    test_parse();
    test_valid();
    test_matches_theme_table();
    std::printf("theme mode model OK\n");
    return 0;
}
