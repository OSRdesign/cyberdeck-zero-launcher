/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */

#include "cp0_lvgl_app_runner.hpp"
#include "sample_log.h"
#include "ui/input_presence.hpp"
#include "ui/app_requests.hpp"
#include "ui/launcher_media_controls.h"
#include "ui/launcher_theme.hpp"
#include "ui/pda_mode.hpp"
#include "ui/screen_prefs.hpp"
#include "ui/settings/settings_session_model.hpp"
#include "ui/status_feed.hpp"
#include "ui/ui.h"
#include "ui/ui_screensaver.h"

#include <cstdlib>
#include <string>
#include <utility>

#if CONFIG_BACKWARD_CPP_ENABLED
#define BACKWARD_HAS_DW 1
#include "backward.hpp"
#include "backward.h"
#endif

int main(void)
{
    // Settings > Screen > Screen size and Idle dim level (screen_prefs.hpp): the stored panel size sets
    // APPLAUNCH_PANEL_MM before anything reads it (the display, PDA mode below, every app the launcher starts), the
    // stored idle dim level overrides the board profile's. Nothing stored: board.conf as it is.
    launcher_media_controls::set_idle_dim_override(screen_prefs::apply_at_start().stored.dim);
    // Settings > Screen > PDA mode (pda_mode.hpp): the stored choice turns board.conf's canvas before the display opens
    // (APPLAUNCH_LOGICAL, APPLAUNCH_ROTATE, APPLAUNCH_PDA); nothing stored, the board's values as they are.
    pda_mode::apply_at_start();
    Cp0LvglRunOptions options;
    options.after_resource_init = []() {
        // Once per launcher start (never on a wake from the screensaver or a return from an app): the saved
        // brightness, or full when nothing is saved and the board came up below half (systemd-backlight brings
        // back the level the last session ended with). No backlight, or an on/off one: left as the board set it.
        const int restored = launcher_media_controls::restore_startup_backlight(cp0_backlight_profile_kind());
        if (restored > 0)
            SLOGI("[BOOT] restored working backlight brightness");
        else if (restored < 0)
            SLOGE("[BOOT] failed to restore working backlight brightness");
    };
    options.setup = []() {
        SLOGI("[BOOT] cp0_lvgl initialized");
        // Settings > Theme (launcher_theme.hpp): the stored colour theme, before any screen is built (every widget
        // reads it as it is created); a change restarts the launcher
        launcher_theme::apply_at_start();
        launcher_ui::init();
        ui_screensaver_init();
        // The Wi-Fi, Bluetooth and battery values the home grid shows, published for the status strip of apps.
        status_feed::start();
        // board.state, launcher.sock (requests from apps) and the volume and brightness keys while an app is in front
        app_requests::start();
        return true;
    };
    options.teardown = []() {
        app_requests::stop();
        status_feed::stop();
        launcher_ui::deinit();
    };
    // Settings > System > Quit to desktop (desktop boards) ends the main loop: teardown, then exit status 0, and
    // applaunch-desktop.service gives the screen back to the desktop (settings_session_model.hpp). A change of PDA mode
    // or of Theme ends it the same way with exit status 76, on which both units start the launcher again.
    launcher_session::set_wake(&cp0_lvgl_wake);
    options.should_quit = []() { return launcher_session::quit_requested(); };
    // Every keyboard (USB, Bluetooth) types in the launcher; its presence is published for apps. Before
    // cp0_lvgl_run(): the keyboard thread starts inside it.
    input_presence::configure();
    input_presence::start();
    const int rc = cp0_lvgl_run(std::move(options));
    input_presence::stop();
    return launcher_session::restart_requested() ? launcher_session::kRestartExitStatus : rc;
}
