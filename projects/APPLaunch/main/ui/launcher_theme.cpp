/*
 * SPDX-License-Identifier: MIT
 *
 * The launcher's colour theme (see launcher_theme.hpp).
 */

#include "launcher_theme.hpp"

#include "model/theme_mode_model.hpp"

#include "cp0_ui_theme.h"
#include "hal_lvgl_bsp.h"
#include "sample_log.h"

#include <list>
#include <string>
#include <utility>

namespace launcher_theme {
namespace {

bool call_config(std::list<std::string> arguments, std::string *data = nullptr)
{
    bool ok = false;
    try {
        cp0_signal_config_api(std::move(arguments), [&](int code, std::string reply) {
            ok = code == 0;
            if (data) *data = std::move(reply);
        });
    } catch (...) {
        return false;
    }
    return ok;
}

} // namespace

int apply_at_start()
{
    std::string text;
    int id = theme_mode::kDark;
    if (call_config({"GetInt", theme_mode::kConfigKey, std::to_string(theme_mode::kDark)}, &text))
        id = theme_mode::parse_mode(text);
    id = cp0_ui_theme_set(id);
    const char *name = cp0_ui_theme_name(id);
    SLOGI("[THEME] Settings > Theme: %s", name ? name : "?");
    return id;
}

int mode()
{
    return cp0_ui_theme_id();
}

bool store(int value)
{
    if (!theme_mode::valid(value)) return false;
    if (!call_config({"SetManyAndSave", theme_mode::kConfigKey, std::to_string(value)})) {
        SLOGW("[THEME] Settings > Theme: the choice could not be saved");
        return false;
    }
    return true;
}

} // namespace launcher_theme
