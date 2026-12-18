/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */

#include "settings_page.hpp"
#include "settings_appearance_page.hpp"
#include "settings_capabilities.hpp"
#include "settings_capabilities_model.hpp"
#include "settings_hw_profile.hpp"
#include "settings_keyboard_page.hpp"
#include "settings_pda_page.hpp"
#include "settings_screen_prefs_page.hpp"
#include "settings_pointer_page.hpp"
#include "settings_ssh_indicator_page.hpp"
#include "settings_strokes_page.hpp"
#include "settings_native_host.hpp"
#include "settings_native_mode.hpp"
#include "settings_session.hpp"
#include "settings_touch_page.hpp"
#include "settings_native_apps_page.hpp"
#include "settings_native_info_page.hpp"
#include "settings_native_timezone_page.hpp"
#include "settings_native_updates_page.hpp"

#include "cp0_ui_theme.h"

#include "cp0_backlight_profile.h"
#include "cp0_lvgl_app.h"
#include "hal_lvgl_bsp.h"
#include "settings_battery_info_page.hpp"
#include "settings_battery_calibration_page.hpp"
#include "settings_bluetooth_connected_devices_page.hpp"
#include "settings_bluetooth_scan_page.hpp"
#include "settings_brightness_page.hpp"
#include "settings_confirmation_page.hpp"
#include "settings_ethernet_controller.hpp"
#include "settings_menu_roller.hpp"
#include "settings_rtc_page.hpp"
#include "settings_screen_timeout_page.hpp"
#include "settings_submenu_page.hpp"
#include "settings_system_page.hpp"
#include "settings_adapter.hpp"
#include "settings_static_info_page.hpp"
#include "settings_value_page.hpp"
#include "settings_volume_page.hpp"
#include "settings_wifi_page.hpp"
#include "settings_tree_types.hpp"
#include "../model/setup_value_policy.hpp"

#include <atomic>
#include <charconv>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <system_error>
#include <tuple>
#include <utility>

namespace {

bool wifi_power_state   = false;
bool wifi_power_pending = false;
std::recursive_mutex wifi_state_mutex;

bool query_wifi_power(bool &enabled)
{
    auto result = std::make_shared<std::atomic<int>>(-1);
    try {
        cp0_signal_wifi_api({"RadioEnabled"},
                            [result](int code, std::string) { result->store(code, std::memory_order_release); });
    } catch (...) {
        return false;
    }

    const int code = result->load(std::memory_order_acquire);
    if (code != 0 && code != 1) return false;
    enabled = code == 1;
    return true;
}

void wifi_power_api(int cmd, void *data)
{
    if (cmd == SettingApiReadFlag && data) {
        {
            std::lock_guard<std::recursive_mutex> lock(wifi_state_mutex);
            if (wifi_power_pending) {
                *static_cast<bool *>(data) = wifi_power_state;
                return;
            }
        }

        bool enabled       = false;
        const bool success = query_wifi_power(enabled);
        std::lock_guard<std::recursive_mutex> lock(wifi_state_mutex);
        if (!wifi_power_pending && success) wifi_power_state = enabled;
        *static_cast<bool *>(data) = wifi_power_state;
    } else if (cmd == SettingApiReadFlagTimeStart && data) {
        auto *result = static_cast<SettingApiReadFlagTimeStartData *>(data);
        {
            std::lock_guard<std::recursive_mutex> lock(wifi_state_mutex);
            if (wifi_power_pending) {
                std::get<0>(*result) = wifi_power_state;
                return;
            }
        }

        bool enabled       = false;
        const bool success = query_wifi_power(enabled);
        std::lock_guard<std::recursive_mutex> lock(wifi_state_mutex);
        if (!wifi_power_pending && success) wifi_power_state = enabled;
        std::get<0>(*result) = wifi_power_state;
    } else if (cmd == SettingApiActivate) {
        bool next = false;
        {
            std::lock_guard<std::recursive_mutex> lock(wifi_state_mutex);
            if (wifi_power_pending) return;
            next               = !wifi_power_state;
            wifi_power_state   = next;
            wifi_power_pending = true;
        }

        try {
            cp0_signal_wifi_api({"RadioSetEnabled", next ? "on" : "off"}, [next](int code, std::string) {
                std::lock_guard<std::recursive_mutex> lock(wifi_state_mutex);
                wifi_power_pending = false;
                if (code != 0) wifi_power_state = !next;
            });
        } catch (...) {
            std::lock_guard<std::recursive_mutex> lock(wifi_state_mutex);
            wifi_power_pending = false;
            wifi_power_state   = !next;
        }
    }
}

settings_ethernet::CommandResult execute_ethernet_operation(settings_ethernet::Operation operation)
{
    struct Invocation {
        std::mutex mutex;
        std::condition_variable condition;
        settings_ethernet::CommandResult result;
        bool completed = false;
    };
    auto invocation = std::make_shared<Invocation>();
    try {
        cp0_signal_process_api(
            settings_ethernet::process_request(operation),
            [invocation](int code, std::string output) {
                {
                    std::lock_guard<std::mutex> lock(invocation->mutex);
                    if (invocation->completed) return;
                    invocation->result.code = code;
                    invocation->result.output = std::move(output);
                    invocation->completed = true;
                }
                invocation->condition.notify_all();
            });
    } catch (...) {
        return {};
    }
    std::unique_lock<std::mutex> lock(invocation->mutex);
    const auto callback_timeout = operation == settings_ethernet::Operation::QueryState
        ? std::chrono::seconds(7)
        : std::chrono::seconds(12);
    if (!invocation->condition.wait_for(lock, callback_timeout,
                                        [&invocation] { return invocation->completed; }))
        return {};
    return invocation->result;
}

settings_ethernet::Controller &ethernet_controller()
{
    static settings_ethernet::Controller controller(execute_ethernet_operation);
    return controller;
}

void ethernet_enabled_api(int cmd, void *data)
{
    if ((cmd == SettingApiReadFlag || cmd == SettingApiReadFlagTimeStart) && data) {
        auto &controller = ethernet_controller();
        auto state = controller.snapshot();
        if (!state.pending) {
            controller.request_refresh();
            state = controller.snapshot();
        }

        if (cmd == SettingApiReadFlag) {
            *static_cast<bool *>(data) = state.known && state.connected;
        } else {
            auto *result = static_cast<SettingApiReadFlagTimeStartData *>(data);
            std::get<0>(*result) = state.known && state.connected;
            if (auto *operation_started = std::get<1>(*result)) {
                operation_started->store(state.pending, std::memory_order_release);
            }
        }
        return;
    }
    if (cmd == SettingApiActivate) ethernet_controller().toggle();
}

Tree *&settings_tree_factory_context()
{
    static Tree *tree = nullptr;
    return tree;
}

bool query_bluetooth_status(bool &powered, bool &discoverable, std::string *alias_output = nullptr);

void refresh_bluetooth_alias(const NodeIter &page_node)
{
    bool powered = false;
    bool discoverable = false;
    std::string alias;
    if (!query_bluetooth_status(powered, discoverable, &alias) || alias.empty()) return;

    constexpr const char *prefix = "Alias: ";
    for (auto child = page_node.begin(); child != page_node.end(); ++child) {
        if (child->label.rfind(prefix, 0) == 0) {
            child->label = std::string(prefix) + alias;
            break;
        }
    }
}

// The refresh a section needs right before it is shown, for both renderers (settings_prepare_section).
void prepare_section(const NodeIter &page_node)
{
#ifdef LAUNCHER_BUILD
    if (page_node->label == "Launcher") {
        Tree *tree = settings_tree_factory_context();
        if (tree) {
            settings_t12b::populate_launcher_children(*tree, page_node);
            // the home grid's order (study 046 D8): its Dialog is the native host's, so native Settings only
            if (settings_ui::native_selected()) settings_t12b::append_launcher_reset_order(*tree, page_node);
        }
    }
#endif
#if APPLAUNCH_SETTINGS_TOUCH
    if (page_node->label == "Touch") {
        // the list follows the installed apps: rebuilt every time the section is opened
        Tree *tree = settings_tree_factory_context();
        if (tree) settings_t12b::populate_touch_children(*tree, page_node);
    }
#endif
    if (page_node->label == "Date & Time") {
        // Refresh before the page is built: the constructor's own status read
        // then sees initialized=true and returns, so one visit costs one D-Bus
        // read instead of two.  The status icon and the Set Manually gate both
        // read the value this leaves behind.
        settings_rtc_refresh_ntp();
    }
    if (page_node->label == "Bluetooth") {
        system("/usr/sbin/rfkill unblock bluetooth");
        refresh_bluetooth_alias(page_node);
    }
}

static std::unique_ptr<DComponens::LvglComponensBase> bluetooth_roller_page_factory(lv_obj_t *parent,
                                                                                    const NodeIter &page_node,
                                                                                    std::function<void()> on_back)
{
    prepare_section(page_node);
    return std::make_unique<LvSettingRollerPage2>(parent, page_node, std::move(on_back));
}

static std::unique_ptr<DComponens::LvglComponensBase> roller_page_factory(lv_obj_t *parent, const NodeIter &page_node,
                                                                          std::function<void()> on_back)
{
    prepare_section(page_node);
    auto page = std::make_unique<LvSettingRollerPage2>(parent, page_node, std::move(on_back));
    if (page_node->label == "Date & Time") {
        // Manual time edits belong to a single visit to Date & Time; leaving the
        // submenu abandons them so a later visit cannot write a stale time.
        page->set_on_destroy([] { settings_rtc_discard_edits(); });
    }
    return page;
}

static std::unique_ptr<DComponens::LvglComponensBase> roller_page3_factory(lv_obj_t *parent, const NodeIter &page_node,
                                                                           std::function<void()> on_back)
{
    return std::make_unique<LvSettingRollerPage3>(parent, page_node, std::move(on_back));
}

static std::unique_ptr<DComponens::LvglComponensBase> brightness_page3_factory(lv_obj_t *parent,
                                                                               const NodeIter &page_node,
                                                                               std::function<void()> on_back)
{
    return std::make_unique<LvSettingBrightnessPage3>(parent, page_node, std::move(on_back));
}

static std::unique_ptr<DComponens::LvglComponensBase> dark_time_page3_factory(lv_obj_t *parent,
                                                                              const NodeIter &page_node,
                                                                              std::function<void()> on_back)
{
    return std::make_unique<LvSettingDarkTimePage3>(parent, page_node, std::move(on_back));
}

static std::unique_ptr<DComponens::LvglComponensBase> volume_page3_factory(lv_obj_t *parent, const NodeIter &page_node,
                                                                           std::function<void()> on_back)
{
    return std::make_unique<LvSettingVolumePage3>(parent, page_node, std::move(on_back));
}

static std::unique_ptr<DComponens::LvglComponensBase> bq_calibrate_page3_factory(lv_obj_t *parent,
                                                                                 const NodeIter &page_node,
                                                                                 std::function<void()> on_back)
{
    return std::make_unique<LvSettingBQCalibratePage3>(parent, page_node, std::move(on_back));
}

static std::unique_ptr<DComponens::LvglComponensBase> rtc_page3_factory(lv_obj_t *parent, const NodeIter &page_node,
                                                                        std::function<void()> on_back)
{
    // "Day" is declared with a static 1..31 option list, but the model clamps
    // the day to the month that is actually selected.  Rebuild the options from
    // the model so the page can never offer a date that would be rejected on
    // commit.  This runs before the page object is constructed and after the
    // previous third-level page (with its per-entry action backups) has been
    // destroyed, so nothing holds an iterator into the children being replaced.
    if (page_node->label == "Day") {
        if (Tree *tree = settings_tree_factory_context()) {
            // Safe to replace the children here: LoadNextPage() returns early
            // while roller3_ is set, so the previous third-level page has been
            // destroyed - and its restore_actions() has run - before this
            // factory is called.  No live SettingEntry* points into these
            // children; dropping that guard would turn this into a
            // use-after-free.
            tree->erase_children(page_node);
            const int days = settings_rtc_days_in_current_month();
            // The model keeps the month within 1..12, so this is 28..31; clamp
            // so a bad value cannot build a page with no rows at all.
            const int last_day = days >= 1 ? days : 31;
            for (int day = 1; day <= last_day; ++day) {
                tree->append_child(page_node, SettingEntry{std::to_string(day)});
            }
        }
    }
    return std::make_unique<LvSettingRtcPage3>(parent, page_node, std::move(on_back));
}

static std::unique_ptr<DComponens::LvglComponensBase> confirm_page3_factory(lv_obj_t *parent, const NodeIter &page_node,
                                                                            std::function<void()> on_back)
{
    return std::make_unique<LvSettingConfirmPage3>(parent, page_node, std::move(on_back));
}

static std::unique_ptr<DComponens::LvglComponensBase> wifi_scan_page3_factory(lv_obj_t *parent,
                                                                              const NodeIter &page_node,
                                                                              std::function<void()> on_back)
{
    bool enabled = false;
    query_wifi_power(enabled);
    return std::make_unique<LvSettingWifiScanPage3>(parent, page_node, std::move(on_back), false, enabled);
}

static std::unique_ptr<DComponens::LvglComponensBase> wifi_add_hidden_page_factory(lv_obj_t *parent,
                                                                                   const NodeIter &page_node,
                                                                                   std::function<void()> on_back)
{
    bool enabled = false;
    query_wifi_power(enabled);
    return std::make_unique<LvSettingWifiScanPage3>(parent, page_node, std::move(on_back), true, enabled);
}

static std::unique_ptr<DComponens::LvglComponensBase> bluetooth_connected_page_factory(lv_obj_t *parent,
                                                                                       const NodeIter &page_node,
                                                                                       std::function<void()> on_back)
{
    return std::make_unique<LvSettingBluetoothConnectedPage3>(parent, page_node, std::move(on_back));
}

static std::unique_ptr<DComponens::LvglComponensBase> bluetooth_scan_page_factory(lv_obj_t *parent,
                                                                                  const NodeIter &page_node,
                                                                                  std::function<void()> on_back)
{
    return std::make_unique<LvSettingBluetoothScanPage3>(parent, page_node, std::move(on_back));
}

static std::unique_ptr<DComponens::LvglComponensBase> bluetooth_alias_page_factory(lv_obj_t *parent,
                                                                                   const NodeIter &page_node,
                                                                                   std::function<void()> on_back)
{
    std::string alias            = page_node->label;
    constexpr const char *prefix = "Alias: ";
    if (alias.rfind(prefix, 0) == 0) alias.erase(0, std::strlen(prefix));
    return std::make_unique<LvSettingBluetoothAliasPage3>(
        parent, page_node, std::move(on_back), std::move(alias),
        [page_node](std::string value) { page_node->label = "Alias: " + std::move(value); });
}

bool bluetooth_power_state          = false;
bool bluetooth_discoverable_state   = false;
bool bluetooth_named_only_state     = true;
bool bluetooth_power_pending        = false;
bool bluetooth_discoverable_pending = false;
std::recursive_mutex bluetooth_state_mutex;

constexpr const char *kBluetoothNamedOnlyConfigKey = "bt_named_only";

bool read_bluetooth_named_only_config(bool fallback)
{
    int value = fallback ? 1 : 0;
    try {
        cp0_signal_config_api(
            {"GetInt", kBluetoothNamedOnlyConfigKey, "1"},
            [&](int code, std::string data) {
                int parsed = 0;
                const char *begin = data.data();
                const char *end = begin + data.size();
                const auto result = std::from_chars(begin, end, parsed);
                if (code == 0 && result.ec == std::errc{} && result.ptr == end &&
                    (parsed == 0 || parsed == 1))
                    value = parsed != 0 ? 1 : 0;
            });
    } catch (...) {
    }
    return value != 0;
}

bool write_bluetooth_named_only_config(int value)
{
    bool succeeded = false;
    try {
        cp0_signal_config_api(
            {"SetInt", kBluetoothNamedOnlyConfigKey, value != 0 ? "1" : "0"},
            [&](int code, std::string) { succeeded = code == 0; });
    } catch (...) {
    }
    return succeeded;
}

bool save_bluetooth_config()
{
    bool succeeded = false;
    try {
        cp0_signal_config_api({"Save"}, [&](int code, std::string) { succeeded = code == 0; });
    } catch (...) {
    }
    return succeeded;
}

bool query_bluetooth_status(bool &powered, bool &discoverable, std::string *alias_output)
{
    bool success = false;
    try {
        cp0_signal_bt_api({"BtStatus"}, [&](int code, std::string data) {
            std::istringstream input(data);
            std::string powered_text;
            std::string address;
            std::string discoverable_text;
            std::string alias;
            if (code != 0 || !std::getline(input, powered_text, '\t') || !std::getline(input, address, '\t') ||
                !std::getline(input, discoverable_text, '\t') || !std::getline(input, alias, '\t'))
                return;
            if ((powered_text != "0" && powered_text != "1") || (discoverable_text != "0" && discoverable_text != "1"))
                return;
            powered      = powered_text == "1";
            discoverable = discoverable_text == "1";
            if (alias_output) *alias_output = alias;
            success      = true;
        });
    } catch (...) {
    }
    return success;
}

void bluetooth_toggle_api(int cmd, void *data, bool &state, const char *command)
{
    std::lock_guard<std::recursive_mutex> state_lock(bluetooth_state_mutex);
    if (cmd == SettingApiReadFlag && data) {
        bool powered      = bluetooth_power_state;
        bool discoverable = bluetooth_discoverable_state;
        if (command &&
            !((std::strcmp(command, "BtPower") == 0 && bluetooth_power_pending) ||
              (std::strcmp(command, "BtDiscoverable") == 0 && bluetooth_discoverable_pending)) &&
            query_bluetooth_status(powered, discoverable)) {
            state = std::strcmp(command, "BtDiscoverable") == 0 ? discoverable : powered;
            if (std::strcmp(command, "BtPower") == 0)
                bluetooth_power_state = powered;
            else if (std::strcmp(command, "BtDiscoverable") == 0)
                bluetooth_discoverable_state = discoverable;
        }
        *static_cast<bool *>(data) = state;
    } else if (cmd == SettingApiReadFlagTimeStart && data) {
        auto *result      = static_cast<SettingApiReadFlagTimeStartData *>(data);
        bool powered      = bluetooth_power_state;
        bool discoverable = bluetooth_discoverable_state;
        if (command &&
            !((std::strcmp(command, "BtPower") == 0 && bluetooth_power_pending) ||
              (std::strcmp(command, "BtDiscoverable") == 0 && bluetooth_discoverable_pending)) &&
            query_bluetooth_status(powered, discoverable)) {
            state = std::strcmp(command, "BtDiscoverable") == 0 ? discoverable : powered;
            if (std::strcmp(command, "BtPower") == 0)
                bluetooth_power_state = powered;
            else if (std::strcmp(command, "BtDiscoverable") == 0)
                bluetooth_discoverable_state = discoverable;
        }
        std::get<0>(*result) = state;
    } else if (cmd == SettingApiActivate) {
        if (command && ((std::strcmp(command, "BtPower") == 0 && bluetooth_power_pending) ||
                        (std::strcmp(command, "BtDiscoverable") == 0 && bluetooth_discoverable_pending)))
            return;

        const bool next = !state;
        if (command) {
            try {
                if (std::strcmp(command, "BtPower") == 0) bluetooth_power_pending = true;
                if (std::strcmp(command, "BtDiscoverable") == 0) bluetooth_discoverable_pending = true;

                state = next;
                cp0_signal_bt_api({command, next ? "1" : "0"}, [command, next](int code, std::string) {
                    std::lock_guard<std::recursive_mutex> state_lock(bluetooth_state_mutex);
                    if (std::strcmp(command, "BtPower") == 0) {
                        bluetooth_power_pending = false;
                        if (code != 0) bluetooth_power_state = !next;
                    } else if (std::strcmp(command, "BtDiscoverable") == 0) {
                        bluetooth_discoverable_pending = false;
                        if (code != 0) bluetooth_discoverable_state = !next;
                    }
                });
            } catch (...) {
                if (std::strcmp(command, "BtPower") == 0) {
                    bluetooth_power_pending = false;
                    bluetooth_power_state   = !next;
                } else if (std::strcmp(command, "BtDiscoverable") == 0) {
                    bluetooth_discoverable_pending = false;
                    bluetooth_discoverable_state   = !next;
                }
            }
        } else {
            state = next;
        }
    }
}

void bluetooth_power_api(int cmd, void *data)
{
    bluetooth_toggle_api(cmd, data, bluetooth_power_state, "BtPower");
}

void bluetooth_discoverable_api(int cmd, void *data)
{
    if (cmd == SettingApiActivate) {
        auto *page = static_cast<LvSettingRollerPage2 *>(data);
        std::lock_guard<std::recursive_mutex> state_lock(bluetooth_state_mutex);
        if (bluetooth_discoverable_pending) return;

        bool powered              = bluetooth_power_state;
        bool status_powered       = powered;
        bool ignored_discoverable = false;
        if (!bluetooth_power_pending && query_bluetooth_status(status_powered, ignored_discoverable)) {
            powered = status_powered;
        }
        if (bluetooth_power_pending || !powered) {
            if (page) page->show_power_warning();
            return;
        }
    }
    bluetooth_toggle_api(cmd, data, bluetooth_discoverable_state, "BtDiscoverable");
}

void bluetooth_named_only_api(int cmd, void *data)
{
    std::lock_guard<std::recursive_mutex> state_lock(bluetooth_state_mutex);
    if ((cmd == SettingApiReadFlag || cmd == SettingApiReadFlagTimeStart) && data) {
        bluetooth_named_only_state =
            read_bluetooth_named_only_config(bluetooth_named_only_state);
        if (cmd == SettingApiReadFlag)
            *static_cast<bool *>(data) = bluetooth_named_only_state;
        else
            std::get<0>(*static_cast<SettingApiReadFlagTimeStartData *>(data)) =
                bluetooth_named_only_state;
        return;
    }
    if (cmd != SettingApiActivate) return;

    const bool previous =
        read_bluetooth_named_only_config(bluetooth_named_only_state);
    const bool desired = !previous;
    if (!write_bluetooth_named_only_config(desired ? 1 : 0)) {
        bluetooth_named_only_state = previous;
        return;
    }
    if (save_bluetooth_config()) {
        bluetooth_named_only_state = desired;
        return;
    }

    // SetInt mutates the live config immediately. Restore it when Save fails
    // so a later page rebuild cannot observe an unpersisted value.
    if (write_bluetooth_named_only_config(previous ? 1 : 0))
        (void)save_bluetooth_config();
    bluetooth_named_only_state = previous;
}

static void append_numeric_options(Tree &tree, const NodeIter &parent, int first, int last)
{
    for (int value = first; value <= last; ++value) tree.append_child(parent, SettingEntry{std::to_string(value)});
}

static void append_brightness_options(Tree &tree, const NodeIter &parent)
{
    if (cp0_backlight_profile_kind() == CP0_BACKLIGHT_KIND_GPIO_ONOFF) {
        // On/off backlight (board profile gpio:<dir>): no levels. "Off" switches the panel dark
        // for LvSettingBrightnessPage3::kOffSeconds only, then back on (a dark touch screen
        // cannot be tapped back on).
        tree.append_child(parent, SettingEntry{"On"});
        tree.append_child(parent, SettingEntry{
            "Off " + std::to_string(LvSettingBrightnessPage3::kOffSeconds) + " s"});
        return;
    }
    for (int index = 0; index < setup_values::kBrightnessStepCount; ++index) {
        tree.append_child(parent, SettingEntry{
            std::to_string(setup_values::brightness_step_percent(index)) + "%"});
    }
}

using PageFactoryFn = std::unique_ptr<DComponens::LvglComponensBase> (*)(lv_obj_t *, const NodeIter &,
                                                                         std::function<void()>);

bool factory_is(const SettingPageFactory &factory, PageFactoryFn function)
{
    const PageFactoryFn *target = factory.target<PageFactoryFn>();
    return target && *target == function;
}

}  // namespace

SettingsNativePage settings_native_page(const NodeIter &node)
{
    const SettingPageFactory &factory = node->page_factory;
    if (!factory) return SettingsNativePage::None;
    if (factory_is(factory, settings_keyboard_test_factory)) return SettingsNativePage::KeyboardTest;
    // report 042: the PDA writing zone's training
    if (factory_is(factory, settings_strokes_training_factory)) return SettingsNativePage::StrokesTraining;
    // task 014 P3a: the read-only pages
    if (factory_is(factory, settings_t12b_about_page_factory)) return SettingsNativePage::About;
    if (factory_is(factory, settings_account_page_factory)) return SettingsNativePage::User;
    if (factory_is(factory, settings_storage_page_factory)) return SettingsNativePage::Storage;
    if (factory_is(factory, settings_credit_page_factory)) return SettingsNativePage::Licenses;
    if (factory_is(factory, settings_rtc_info_page_factory)) return SettingsNativePage::DateTimeInfo;
    // task 014 P3c: the Bluetooth pages (the section itself, its toggles, stay the host's)
    if (factory_is(factory, bluetooth_connected_page_factory)) return SettingsNativePage::BluetoothPaired;
    if (factory_is(factory, bluetooth_scan_page_factory)) return SettingsNativePage::BluetoothScan;
    if (factory_is(factory, bluetooth_alias_page_factory)) return SettingsNativePage::BluetoothAlias;
    // task 014 P3d: Apps (its Apps and Sources tabs, the sudo password through the shared prompt)
    if (factory_is(factory, settings_apps_page_factory)) return SettingsNativePage::Apps;
    // Date & Time > Time zone: the zone picker
    if (factory_is(factory, settings_timezone_page_factory)) return SettingsNativePage::TimeZone;
    // Battery (a power_supply battery, decision X12): its read-only page
    if (factory_is(factory, settings_battery_page_factory)) return SettingsNativePage::Battery;
    // Updates (report 047 P1): the launcher's release check and notes
    if (factory_is(factory, settings_updates_page_factory)) return SettingsNativePage::Updates;
    // task 014 P3b: the Wi-Fi section is one native page (its Enable toggle, Networks and Join Hidden Network)
    if (factory_is(factory, roller_page_factory))
        for (auto child = node.begin(); child != node.end(); ++child)
            if (child->page_factory && factory_is(child->page_factory, wifi_scan_page3_factory))
                return SettingsNativePage::Wifi;
    return SettingsNativePage::None;
}

SettingsNativeRowLook settings_native_row_look(const NodeIter &node)
{
    SettingsNativeRowLook look;
    if (settings_native_page(node) == SettingsNativePage::TimeZone) {
        look.value = settings_timezone_row_value();
        look.chevron = true;
    } else if (settings_native_page(node) == SettingsNativePage::Updates) {
        look.value = settings_updates_row_value(look.value_rgb); /* the saved state: no network here */
        look.chevron = true;
    }
    return look;
}

SettingsWifiSection settings_wifi_section(const NodeIter &wifi)
{
    SettingsWifiSection section;
    for (auto child = wifi.begin(); child != wifi.end(); ++child) {
        if (!section.has_enable && !child->page_factory && child->icon_enabled && child->has_api()) {
            section.has_enable = true;
            section.enable = child;
        } else if (child->page_factory && factory_is(child->page_factory, wifi_add_hidden_page_factory)) {
            section.has_hidden = true;
            section.hidden_label = child->label;
        }
    }
    return section;
}

SettingsNodeKind settings_node_kind(const NodeIter &node)
{
    const SettingEntry &entry = *node;
    if (entry.page_factory) {
        if (settings_native_page(node) != SettingsNativePage::None) return SettingsNodeKind::Native;
        if (entry.page_type == PageType::FullCustom) return SettingsNodeKind::Custom;
        if (factory_is(entry.page_factory, roller_page_factory) ||
            factory_is(entry.page_factory, bluetooth_roller_page_factory))
            return SettingsNodeKind::Section;
        // value pages: LvSettingValuePage3Base subclasses (SettingsChoiceBinding); the volume (Speaker) is a slider
        for (PageFactoryFn value_page : {brightness_page3_factory, dark_time_page3_factory, rtc_page3_factory,
                                         confirm_page3_factory, roller_page3_factory, settings_touch_choice_page_factory,
                                         settings_keyboard_choice_page_factory, settings_pointer_choice_page_factory,
                                         settings_ssh_indicator_choice_page_factory,
                                         settings_pda_mode_choice_page_factory, // its restart question: a host Dialog
                                         settings_appearance_choice_page_factory, // the same restart question
                                         settings_idle_dim_choice_page_factory,
                                         settings_terminal_font_choice_page_factory,
                                         settings_panel_size_choice_page_factory,
                                         settings_rtc_confirm_page_factory, // Save?: its warning is a host Dialog
                                         volume_page3_factory})
            if (factory_is(entry.page_factory, value_page)) return SettingsNodeKind::Choice;
        // any other page of its own: not migrated (the Pi boards have none left; the other boards' pages are
        // hidden in a release build)
        return SettingsNodeKind::Custom;
    }
    if (entry.action_confirm) return SettingsNodeKind::Action; /* asks first (Settings > Launcher > Reset app order) */
    if (entry.icon_enabled && entry.has_api()) return SettingsNodeKind::Toggle;
    if (entry.has_api()) return SettingsNodeKind::Action;
    return SettingsNodeKind::Plain;
}

void settings_prepare_section(const NodeIter &node)
{
    prepare_section(node);
}

void settings_leave_section(const NodeIter &node)
{
    // what the legacy Date & Time submenu does when it is destroyed (roller_page_factory)
    if (node->label == "Date & Time") settings_rtc_discard_edits();
}

bool settings_bluetooth_named_only_enabled()
{
    std::lock_guard<std::recursive_mutex> state_lock(bluetooth_state_mutex);
    bluetooth_named_only_state =
        read_bluetooth_named_only_config(bluetooth_named_only_state);
    return bluetooth_named_only_state;
}

void UISettingTreePage::create_page_detail()
{
    Tree &mode_tree                 = mode_tree_;
    settings_tree_factory_context() = &mode_tree;
    NodeIter root                   = mode_tree.set_head(SettingEntry{"Settings"});

#if defined(APPLAUNCH_HW_PIZERO2W)
    // our boards: Brightness, Speaker and Battery follow what the board has as Settings opens (report 030, decisions
    // C1-C4: cp0_capabilities.h, settings_capabilities_model.hpp); hardware that is absent has no row
    const settings_caps::Rows hardware = settings_caps::rows_for(settings_caps::probe_for_settings());
    constexpr PageType kSpeakerPage = PageType::NextPageNeeded; // a value page: the native host's slider
#else
    // the default (simulator) profile: Brightness always, Speaker by its switch (the legacy full-screen volume page)
    settings_caps::Rows hardware;
    hardware.brightness = settings_caps::RowShow::Row;
#if defined(APPLAUNCH_SETTINGS_SPEAKER) && APPLAUNCH_SETTINGS_SPEAKER
    hardware.speaker = settings_caps::RowShow::Row;
#endif
    constexpr PageType kSpeakerPage = PageType::FullCustom;
#endif

    {
        NodeIter screen = mode_tree.append_child(root, SettingEntry{"Screen", roller_page_factory});
        if (hardware.brightness == settings_caps::RowShow::Row) {
            NodeIter brightness = mode_tree.append_child(screen, SettingEntry{"Brightness", brightness_page3_factory});
            append_brightness_options(mode_tree, brightness);
        } else if (hardware.brightness == settings_caps::RowShow::Info) {
            mode_tree.append_child(screen, SettingEntry{hardware.brightness_info}); // a read-only Info row
        }
        {
            NodeIter dark_time = mode_tree.append_child(screen, SettingEntry{"DarkTime", dark_time_page3_factory});
            mode_tree.append_child(dark_time, SettingEntry{"Never"});
            mode_tree.append_child(dark_time, SettingEntry{"10S"});
            mode_tree.append_child(dark_time, SettingEntry{"30S"});
            mode_tree.append_child(dark_time, SettingEntry{"60S"});
            mode_tree.append_child(dark_time, SettingEntry{"300S"});
        }
        // PDA mode (report 043): where a portrait canvas with the writing zone fits; native Settings only
        if (settings_ui::native_selected()) settings_pda::append_entry(mode_tree, screen);
        // Idle dim level (where the backlight has levels), Terminal text size, Screen size (where a board profile
        // exists): 2026-11-18, native Settings only (settings_screen_prefs_page.hpp)
        if (settings_ui::native_selected())
            settings_screen_prefs::append_entries(
                mode_tree, screen,
                hardware.brightness == settings_caps::RowShow::Row &&
                    cp0_backlight_profile_kind() != CP0_BACKLIGHT_KIND_GPIO_ONOFF);
    }

    // Theme (report 067): the launcher's colour theme, applied by a restart; native Settings only
    if (settings_ui::native_selected()) {
        NodeIter appearance =
            mode_tree.append_child(root, SettingEntry{"Theme", settings_appearance_choice_page_factory});
        settings_appearance::append_options(mode_tree, appearance);
    }

    // Speaker (the volume, 100 % to 0 %): our boards when they have a sound output (a non-HDMI card, a sound server's
    // sink: report 030 C2); an Info row when the board profile expects one that is not set up
    if (hardware.speaker == settings_caps::RowShow::Row) {
        NodeIter speaker = mode_tree.append_child(root, SettingEntry{"Speaker", volume_page3_factory, kSpeakerPage});
        for (int index = 0; index < setup_values::volume_metric(setup_values::VolumeMetric::OptionCount); ++index) {
            mode_tree.append_child(
                speaker, SettingEntry{std::to_string(setup_values::volume_percent(index)) + "%"});
        }
    } else if (hardware.speaker == settings_caps::RowShow::Info) {
        mode_tree.append_child(root, SettingEntry{hardware.speaker_info});
    }

    {
        NodeIter wifi = mode_tree.append_child(root, SettingEntry{"Wi-Fi", roller_page_factory});
        mode_tree.append_child(wifi, SettingEntry{"Enable", wifi_power_api, true});
        mode_tree.append_child(wifi, SettingEntry{"Networks", wifi_scan_page3_factory, PageType::FullCustom});
        mode_tree.append_child(wifi,
                               SettingEntry{"Join Hidden Network", wifi_add_hidden_page_factory, PageType::FullCustom});
    }

#if APPLAUNCH_SETTINGS_ETHERNET  // no wired Ethernet port
    {
        NodeIter ethernet = mode_tree.append_child(root, SettingEntry{"Ethernet", roller_page_factory});
        NodeIter ethernet_enable =
            mode_tree.append_child(ethernet, SettingEntry{"Enable", ethernet_enabled_api, true});
        ethernet_enable->status_read_policy = SettingStatusReadPolicy::Direct;
        mode_tree.append_child(
            ethernet, SettingEntry{"Info", settings_ethernet_page_factory, PageType::FullCustom});
    }
#endif  // APPLAUNCH_SETTINGS_ETHERNET

    {
        NodeIter bluetooth = mode_tree.append_child(root, SettingEntry{"Bluetooth", bluetooth_roller_page_factory});
        mode_tree.append_child(bluetooth, SettingEntry{"Power", bluetooth_power_api, true});
        mode_tree.append_child(bluetooth, SettingEntry{"Alias: ", bluetooth_alias_page_factory});
        mode_tree.append_child(bluetooth, SettingEntry{"Discoverable", bluetooth_discoverable_api, true});
        mode_tree.append_child(bluetooth, SettingEntry{"Named Only", bluetooth_named_only_api, true});
        NodeIter paired = mode_tree.append_child(
            bluetooth, SettingEntry{"Paired Devices", bluetooth_connected_page_factory, PageType::FullCustom});
        paired->page_title = "Paired"; /* the native page header: whole beside the strip's reserved slot (2026-10-30) */
        mode_tree.append_child(bluetooth, SettingEntry{"Scan", bluetooth_scan_page_factory, PageType::FullCustom});
    }

#if defined(APPLAUNCH_SETTINGS_BATTERY) && APPLAUNCH_SETTINGS_BATTERY  // bq27220 gauge (the default profile only)
    {
        NodeIter info = mode_tree.append_child(root, SettingEntry{"Battery", roller_page_factory});
        mode_tree.append_child(info, SettingEntry{"Info", settings_battery_info_page_factory, PageType::FullCustom});
#if 0
        NodeIter bq_calibrate = mode_tree.append_child(info, SettingEntry{"BQ Calibrate", bq_calibrate_page3_factory});
        mode_tree.append_child(bq_calibrate, SettingEntry{"Enter CAL"});
        mode_tree.append_child(bq_calibrate, SettingEntry{"CC Offset"});
        mode_tree.append_child(bq_calibrate, SettingEntry{"Board Offset"});
        mode_tree.append_child(bq_calibrate, SettingEntry{"Exit CAL"});
#endif
    }
#else
    // our boards: Battery when the board has a power_supply battery as Settings opens (a PC's ACPI battery, a gauge
    // driver's), native Settings only; the Pi boards have none, so no row (decision X12, report 030 C1); an Info row
    // when the board profile expects one that is not set up
    if (hardware.battery == settings_caps::RowShow::Row && settings_ui::native_selected())
        settings_battery::append_entry(mode_tree, root);
    else if (hardware.battery == settings_caps::RowShow::Info)
        mode_tree.append_child(root, SettingEntry{hardware.battery_info});
#endif  // APPLAUNCH_SETTINGS_BATTERY

#ifdef LAUNCHER_BUILD
    mode_tree.append_child(root, SettingEntry{"Launcher", roller_page_factory});
#endif
#if APPLAUNCH_SETTINGS_TOUCH  // per-app swipe/tap behaviour (touch panel)
    mode_tree.append_child(root, SettingEntry{"Touch", roller_page_factory});
#endif
#if APPLAUNCH_SETTINGS_APPS  // install / remove apps from GitHub sources
    mode_tree.append_child(root, SettingEntry{"Apps", settings_apps_page_factory, PageType::FullCustom});
#endif
    // Updates (report 047 P1, D2: the row after Apps): a newer launcher release and its notes; native Settings only
    // (its page has no legacy version)
    if (settings_ui::native_selected())
        mode_tree.append_child(root, SettingEntry{"Updates", settings_updates_page_factory, PageType::FullCustom});

    {
        mode_tree.append_child(root, SettingEntry{"User", settings_account_page_factory, PageType::FullCustom});
    }
    {
        NodeIter date_time = mode_tree.append_child(root, SettingEntry{"Date & Time", roller_page_factory});
        mode_tree.append_child(date_time,
                               SettingEntry{"Info", settings_rtc_info_page_factory, PageType::FullCustom});
        SettingEntry ntp_entry{"Network Time", settings_rtc_ntp_api, true};
        ntp_entry.status_read_policy = SettingStatusReadPolicy::Direct;
        mode_tree.append_child(date_time, std::move(ntp_entry));
        SettingEntry manual_entry{"Set Manually", roller_page_factory};
        // While Network Time keeps the clock there is nothing to set by hand, so
        // refuse the page up front and say why instead of letting every edit
        // fail one by one.
        manual_entry.activation_gate = [] { return settings_rtc_manual_edit_block(); };
        NodeIter manual = mode_tree.append_child(date_time, std::move(manual_entry));
        {
            NodeIter year = mode_tree.append_child(manual, SettingEntry{"Year", rtc_page3_factory});
            append_numeric_options(mode_tree, year, 2000, 2099);
        }
        {
            NodeIter month = mode_tree.append_child(manual, SettingEntry{"Month", rtc_page3_factory});
            append_numeric_options(mode_tree, month, 1, 12);
        }
        {
            NodeIter day = mode_tree.append_child(manual, SettingEntry{"Day", rtc_page3_factory});
            append_numeric_options(mode_tree, day, 1, 31);
        }
        {
            NodeIter hour = mode_tree.append_child(manual, SettingEntry{"Hour", rtc_page3_factory});
            append_numeric_options(mode_tree, hour, 0, 23);
        }
        {
            NodeIter minute = mode_tree.append_child(manual, SettingEntry{"Minute", rtc_page3_factory});
            append_numeric_options(mode_tree, minute, 0, 59);
        }
        {
            NodeIter write_rtc = mode_tree.append_child(
                manual, SettingEntry{APPLAUNCH_TXT_RTC_WRITE_PROMPT, settings_rtc_confirm_page_factory});
            mode_tree.append_child(write_rtc, SettingEntry{"Yes"});
            mode_tree.append_child(write_rtc, SettingEntry{"No"});
        }
        // the time zone, independent of Network Time; native Settings only (its picker has no legacy page)
        if (settings_ui::native_selected()) settings_timezone::append_entry(mode_tree, date_time);
    }

    {
        NodeIter system = mode_tree.append_child(root, SettingEntry{"System", roller_page_factory});
        mode_tree.append_child(system,
                               SettingEntry{"Storage", settings_storage_page_factory, PageType::FullCustom});
        mode_tree.append_child(system,
                               SettingEntry{"Licenses", settings_credit_page_factory, PageType::FullCustom});
        // About (version, build, channel, commit) on every board: its "Board:" line only when a board profile
        // (APPLAUNCH_BOARD) is set (settings_about_content())
        mode_tree.append_child(system, SettingEntry{"About", settings_t12b_about_page_factory, PageType::FullCustom});
        // the fallback on-screen keyboard's entries: native Settings only (the compat Settings stays as it is)
        // pointer navigation (a mouse or trackpoint as arrows / Enter): native Settings only, like the keyboard's;
        // before them, so the rows counted from the end of the section (Shutdown, Reboot, Keyboard test, On-screen
        // keyboard) stay where they were
        if (settings_ui::native_selected()) settings_pointer::append_entries(mode_tree, system);
        // the SSH indicator (the status strip's terminal glyph, 2026-10-30): native Settings only, after Pointer
        // navigation, for the same reason
        if (settings_ui::native_selected()) settings_ssh_indicator::append_entries(mode_tree, system);
        if (settings_ui::native_selected()) settings_keyboard::append_entries(mode_tree, system);
        // Quit to desktop: a launcher started by the desktop boards' unit only (settings_session_model.hpp)
        settings_session::append_quit_to_desktop(mode_tree, system, confirm_page3_factory);
        settings_t12b::append_boot_action_child(
            mode_tree, system, settings_t12b::boot_actions::Action::Reboot, confirm_page3_factory);
#if APPLAUNCH_SETTINGS_SHUTDOWN
        settings_t12b::append_boot_action_child(
            mode_tree, system, settings_t12b::boot_actions::Action::Shutdown, confirm_page3_factory);
#endif
    }

}

void UISettingTreePage::back_home(void *data)
{
    auto *page = static_cast<UISettingTreePage *>(data);
    if (!page) return;

    page->AnimateNextOut(nullptr);
    page->roller_.reset();
    if (page->navigate_home) page->navigate_home();
}

void UISettingTreePage::LeaveNextPage()
{
    if (lv_async_call(back_home, this) != LV_RESULT_OK) back_home(this);
}

void UISettingTreePage::AnimateNextIn(std::function<void()> animate_over_func)
{
    if (animate_over_func) animate_over_func();
}

void UISettingTreePage::AnimateNextOut(std::function<void()> animate_over_func)
{
    if (animate_over_func) animate_over_func();
}

void UISettingTreePage::LoadNextPage()
{
    roller_ = std::make_unique<LvSettingRoller>(ui_APP_Container, mode_tree_.begin(),
                                                std::bind(&UISettingTreePage::LeaveNextPage, this));
    AnimateNextIn([this]() {
        if (!roller_) return;
        lv_group_add_obj(input_group(), roller_->Get());
        lv_group_focus_obj(roller_->Get());
    });
}

bool UISettingTreePage::native_display_now()
{
    return settings_ui::native_selected();
}

UISettingTreePage::UISettingTreePage() : AppPage()
{
    set_page_title("Settings");
    lv_obj_set_style_bg_color(screen(), lv_color_hex(cp0_ui_theme()->bg), LV_PART_MAIN); /* the screen ground */
    create_page_detail();
    if (native_display_now()) {
        build_native();
        return;
    }
    LoadNextPage();
}

// The native Settings host (task 014 P2a): the whole screen, no 320 px top bar, the same tree.
void UISettingTreePage::build_native()
{
    lv_display_t *display = root_screen_ ? lv_obj_get_display(root_screen_) : lv_display_get_default();
    const int width = static_cast<int>(display ? lv_display_get_horizontal_resolution(display) : 640);
    const int height = static_cast<int>(display ? lv_display_get_vertical_resolution(display) : 480);
    disable_top_bar();
    if (ui_APP_Container) {
        lv_obj_set_size(ui_APP_Container, width, height);
        lv_obj_set_pos(ui_APP_Container, 0, 0);
    }
    native_host_ = std::make_unique<SettingsNativeHost>(*this, ui_APP_Container ? ui_APP_Container : root_screen_,
                                                        mode_tree_, [this] {
                                                            if (navigate_home) navigate_home();
                                                        });
}

UISettingTreePage::~UISettingTreePage()
{
    lv_async_call_cancel(back_home, this);
    native_host_.reset();
    roller_.reset();
    if (settings_tree_factory_context() == &mode_tree_) settings_tree_factory_context() = nullptr;
}
