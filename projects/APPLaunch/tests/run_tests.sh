#!/bin/sh
# SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
# SPDX-License-Identifier: MIT

set -eu
test_root=$(CDPATH= cd -- "$(dirname "$0")" && pwd)
settings_ui_root=$(CDPATH= cd -- "$test_root/../main/ui/settings" && pwd)
python3 "$test_root/test_carousel_border_contract.py"
python3 "$test_root/test_external_framebuffer_ownership.py"
python3 "$test_root/test_settings_input_font_contract.py"
python3 "$test_root/test_settings_menu_order.py"
python3 "$test_root/test_settings_native_coverage.py"
python3 "$test_root/test_settings_wifi_enable_copy_contract.py"
python3 "$test_root/test_settings_ethernet_layout_contract.py"
python3 "$test_root/test_settings_rtc_layout_contract.py"
python3 "$test_root/test_settings_storage_build_contract.py"
python3 "$test_root/test_static_resource_staging.py"
python3 "$test_root/test_lockscreen_contract.py"
python3 "$test_root/test_home_icon_fallback_contract.py"
PYTHONPATH="$test_root/..${PYTHONPATH:+:$PYTHONPATH}" \
    python3 "$test_root/test_config_default_file.py"
build_dir="${TMPDIR:-/tmp}/applaunch-tests"
mkdir -p "$build_dir"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    "$test_root/test_low_battery_flow.cpp" \
    -o "$build_dir/test_low_battery_flow"
"$build_dir/test_low_battery_flow"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror -pthread \
    "$test_root/test_async_operation_lifecycle.cpp" \
    "$test_root/../main/ui/model/async_operation_lifecycle.cpp" \
    -o "$build_dir/test_async_operation_lifecycle"
"$build_dir/test_async_operation_lifecycle"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror -pthread \
    "$test_root/test_page_timer_lifecycle.cpp" \
    -o "$build_dir/test_page_timer_lifecycle"
"$build_dir/test_page_timer_lifecycle"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    -I"$test_root/../main/include" \
    -I"$test_root/../../../ext_components/cp0_lvgl/include" \
    -I"$test_root/../../../SDK/github_source/eventpp/include" \
    "$test_root/test_launcher_platform.cpp" \
    -o "$build_dir/test_launcher_platform"
"$build_dir/test_launcher_platform"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    -I"$test_root/../main/ui" \
    "$test_root/test_desktop_entry.cpp" \
    "$test_root/../main/ui/desktop_entry.cpp" \
    -o "$build_dir/test_desktop_entry"
"$build_dir/test_desktop_entry"
# Report 032: when the status feed rewrites status.state (the SDL branch of status_feed.cpp: the device thread needs the
# launcher's services)
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror -DHAL_PLATFORM_SDL=1 \
    -I"$test_root/../main/ui" \
    -I"$test_root/../../../ext_components/cp0_lvgl/include" \
    "$test_root/test_status_feed.cpp" \
    "$test_root/../main/ui/status_feed.cpp" \
    -o "$build_dir/test_status_feed"
"$build_dir/test_status_feed"
# The SSH indicator (2026-10-30): the feed's samples with the setting On and Off on a fake /proc tree, what the
# launcher's own strip shows (Off, locked), the setting's config value (absent = On)
${CC:-cc} -std=c11 -Wall -Wextra -Werror -I"$test_root/../../../ext_components/cp0_lvgl/include" \
    -c "$test_root/../../../ext_components/cp0_lvgl/src/cp0_ssh_watch.c" -o "$build_dir/cp0_ssh_watch.o"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    -I"$test_root/../main/ui" \
    -I"$test_root/../../../ext_components/cp0_lvgl/include" \
    "$test_root/test_ssh_indicator_model.cpp" \
    "$test_root/../main/ui/model/ssh_indicator_model.cpp" \
    "$build_dir/cp0_ssh_watch.o" \
    -o "$build_dir/test_ssh_indicator_model"
"$build_dir/test_ssh_indicator_model"
# Report 067 T5: Settings > Theme's config value (absent or unknown = Dark), its ids and names against the theme
# table (cp0_ui_theme.h)
${CC:-cc} -std=c99 -Wall -Wextra -Werror -I"$test_root/../../../ext_components/cp0_lvgl/include" \
    -c "$test_root/../../../ext_components/cp0_lvgl/src/cp0_ui_theme.c" -o "$build_dir/theme_mode_cp0_ui_theme.o"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    -I"$test_root/../main/ui" \
    -I"$test_root/../../../ext_components/cp0_lvgl/include" \
    "$test_root/test_theme_mode_model.cpp" \
    "$test_root/../main/ui/model/theme_mode_model.cpp" \
    "$build_dir/theme_mode_cp0_ui_theme.o" \
    -o "$build_dir/test_theme_mode_model"
"$build_dir/test_theme_mode_model"
# Report 035: requests from apps (launcher.sock: the protocol, the rate limits, the server against the real client) and
# the facts of board.state on fake trees
cp0_root="$test_root/../../../ext_components/cp0_lvgl"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    -I"$test_root/../main/ui" \
    "$test_root/test_app_request.cpp" \
    "$test_root/../main/ui/app_request.cpp" \
    -o "$build_dir/test_app_request"
"$build_dir/test_app_request"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror -pthread \
    -I"$test_root/../main/ui" \
    "$test_root/test_screen_gate.cpp" \
    "$test_root/../main/ui/screen_gate.cpp" \
    -o "$build_dir/test_screen_gate"
"$build_dir/test_screen_gate"
${CC:-cc} -std=c99 -Wall -Wextra -Werror -I"$cp0_root/include" \
    -c "$cp0_root/src/cp0_app_client.c" -o "$build_dir/cp0_app_client.o"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror -pthread \
    -I"$test_root/../main/ui" -I"$cp0_root/include" \
    "$test_root/test_app_request_server.cpp" \
    "$test_root/../main/ui/app_request.cpp" \
    "$test_root/../main/ui/app_request_server.cpp" \
    "$build_dir/cp0_app_client.o" \
    -o "$build_dir/test_app_request_server"
"$build_dir/test_app_request_server"
for unit in cp0_capabilities cp0_power_supply cp0_app_contract cp0_ui_metrics; do
    ${CC:-cc} -std=c11 -Wall -Wextra -Werror -I"$cp0_root/include" \
        -c "$cp0_root/src/$unit.c" -o "$build_dir/$unit.o"
done
for unit in cp0_board_state cp0_ui_state; do
    ${CC:-cc} -std=c11 -Wall -Wextra -Werror -I"$cp0_root/include" \
        -c "$cp0_root/src/cp0/$unit.c" -o "$build_dir/$unit.o"
done
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror -pthread \
    -I"$test_root/../main/ui" -I"$cp0_root/include" \
    "$test_root/test_board_facts.cpp" \
    "$test_root/../main/ui/board_facts.cpp" \
    "$build_dir/cp0_capabilities.o" "$build_dir/cp0_power_supply.o" "$build_dir/cp0_app_contract.o" \
    "$build_dir/cp0_ui_metrics.o" "$build_dir/cp0_board_state.o" "$build_dir/cp0_ui_state.o" \
    -o "$build_dir/test_board_facts"
"$build_dir/test_board_facts"
# Bluetooth audio facts for apps: the device kind from BlueZ's Icon / Class / UUIDs and the status.state bt_audio_dev value
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    -I"$test_root/../main/ui" \
    "$test_root/test_bt_audio.cpp" \
    "$test_root/../main/ui/bt_audio.cpp" \
    -o "$build_dir/test_bt_audio"
"$build_dir/test_bt_audio"
# Multitasking P-b (task 015): the pure lifecycle model, the Alt+Tab key session and the control protocol, under
# AddressSanitizer + UndefinedBehaviorSanitizer when the compiler has them (plain build otherwise, with a note)
mt_san="-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all"
if ! printf 'int main(void){return 0;}\n' | ${CXX:-g++} -x c++ $mt_san - -o "$build_dir/mt_san_probe" 2>/dev/null; then
    echo "NOTE multitask tests without sanitizers (the compiler has no ASan/UBSan runtime)"
    mt_san=""
fi
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror $mt_san \
    -I"$test_root/../main/ui" \
    "$test_root/test_multitask_model.cpp" \
    "$test_root/../main/ui/multitask/multitask_model.cpp" \
    -o "$build_dir/test_multitask_model"
"$build_dir/test_multitask_model"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror $mt_san \
    -I"$test_root/../main/ui" \
    "$test_root/test_switch_keys.cpp" \
    "$test_root/../main/ui/multitask/switch_keys.cpp" \
    -o "$build_dir/test_switch_keys"
"$build_dir/test_switch_keys"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror $mt_san \
    -I"$test_root/../main/ui" \
    "$test_root/test_lifecycle_protocol.cpp" \
    "$test_root/../main/ui/multitask/lifecycle_protocol.cpp" \
    -o "$build_dir/test_lifecycle_protocol"
"$build_dir/test_lifecycle_protocol"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror $mt_san \
    -I"$test_root/../main/ui" \
    "$test_root/test_notice_queue.cpp" \
    "$test_root/../main/ui/multitask/notice_queue.cpp" \
    -o "$build_dir/test_notice_queue"
"$build_dir/test_notice_queue"
# P-d: the switcher screen's pure rules (card states, keyboard selection, the session's selection, sizes, the hint)
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror $mt_san \
    -I"$test_root/../main/ui" \
    "$test_root/test_switcher_model.cpp" \
    "$test_root/../main/ui/multitask/switcher_model.cpp" \
    -o "$build_dir/test_switcher_model"
"$build_dir/test_switcher_model"
# ... and the host process tests: the real supervisor runs the spike's fake app on a file-backed framebuffer (~40 s)
sh "$test_root/multitask/run_supervisor_host.sh"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    -I"$test_root/../main/ui" \
    "$test_root/test_preinstalled_app_manifest.cpp" \
    "$test_root/../main/ui/model/preinstalled_app_manifest.cpp" \
    "$test_root/../main/ui/desktop_entry.cpp" \
    -o "$build_dir/test_preinstalled_app_manifest"
"$build_dir/test_preinstalled_app_manifest"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    -I"$test_root/../main/ui" \
    "$test_root/test_app_display_order.cpp" \
    "$test_root/../main/ui/app_display_order.cpp" \
    -o "$build_dir/test_app_display_order"
"$build_dir/test_app_display_order"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    "$test_root/test_icon_file_signature.cpp" \
    -o "$build_dir/test_icon_file_signature"
"$build_dir/test_icon_file_signature"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    -I"$test_root/../../../ext_components/cp0_lvgl/include" \
    "$test_root/test_ssh_connection_model.cpp" \
    "$test_root/../main/ui/model/ssh_connection_model.cpp" \
    "$test_root/../main/ui/keyboard_text_input.cpp" \
    -o "$build_dir/test_ssh_connection_model"
"$build_dir/test_ssh_connection_model"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    -I"$test_root/../../../ext_components/cp0_lvgl/include" \
    "$test_root/test_ssh_native_form_model.cpp" \
    "$test_root/../main/ui/model/ssh_native_form_model.cpp" \
    "$test_root/../main/ui/model/ssh_connection_model.cpp" \
    "$test_root/../main/ui/keyboard_text_input.cpp" \
    -o "$build_dir/test_ssh_native_form_model"
"$build_dir/test_ssh_native_form_model"

${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    "$test_root/test_ssh_view_build_contract.cpp" \
    -o "$build_dir/test_ssh_view_build_contract"
"$build_dir/test_ssh_view_build_contract"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    -I"$test_root/../../../ext_components/cp0_lvgl/include" \
    "$test_root/test_ssh_shortcut_action.cpp" \
    -o "$build_dir/test_ssh_shortcut_action"
"$build_dir/test_ssh_shortcut_action"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    -I"$test_root/../../../ext_components/cp0_lvgl/include" \
    "$test_root/test_keyboard_text_input.cpp" \
    "$test_root/../main/ui/keyboard_text_input.cpp" \
    -o "$build_dir/test_keyboard_text_input"
"$build_dir/test_keyboard_text_input"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    "$test_root/test_setup_value_policy.cpp" \
    "$test_root/../main/ui/model/setup_value_policy.cpp" \
    -o "$build_dir/test_setup_value_policy"
"$build_dir/test_setup_value_policy"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    -I"$settings_ui_root" \
    "$test_root/test_settings_models.cpp" \
    "$settings_ui_root/settings_about_help_model.cpp" \
    "$settings_ui_root/settings_boot_action_policy.cpp" \
    -o "$build_dir/test_settings_models"
"$build_dir/test_settings_models"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror -pthread \
    -I"$settings_ui_root" \
    "$test_root/test_settings_session_model.cpp" \
    "$settings_ui_root/settings_session_model.cpp" \
    -o "$build_dir/test_settings_session_model"
"$build_dir/test_settings_session_model"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror -pthread \
    -I"$settings_ui_root" \
    "$test_root/test_settings_ethernet_controller.cpp" \
    "$settings_ui_root/settings_ethernet_controller.cpp" \
    -o "$build_dir/test_settings_ethernet_controller"
"$build_dir/test_settings_ethernet_controller"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    "$test_root/test_settings_storage_model.cpp" \
    "$settings_ui_root/settings_storage_model.cpp" \
    -o "$build_dir/test_settings_storage_model"
"$build_dir/test_settings_storage_model"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    -I"$settings_ui_root" \
    -I"$test_root/../../../ext_components/cp0_lvgl/include" \
    "$test_root/test_settings_wifi_model.cpp" \
    "$settings_ui_root/settings_wifi_model.cpp" \
    -o "$build_dir/test_settings_wifi_model"
"$build_dir/test_settings_wifi_model"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    -I"$settings_ui_root" \
    -I"$test_root/../../../ext_components/cp0_lvgl/include" \
    "$test_root/test_settings_timezone_model.cpp" \
    "$settings_ui_root/settings_timezone_model.cpp" \
    "$test_root/../../../ext_components/cp0_lvgl/src/cp0_timezone.cpp" \
    -o "$build_dir/test_settings_timezone_model"
"$build_dir/test_settings_timezone_model"
# Report 047 P1, Settings > Updates: the model (versions, the release list through the SDK's cJSON, the choice, the
# outcome map, the notes converter on every docs/dev/release-notes-*.md, What's new, the state file), then the real check
# with curl against the local fake release server (APPLAUNCH_UPDATE_URL)
cjson_root=$(sh "$test_root/ensure_cjson.sh")
${CC:-cc} -std=c99 -O1 -w -c "$cjson_root/cJSON.c" -o "$build_dir/cJSON.o"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    -I"$settings_ui_root" -I"$cjson_root" \
    "$test_root/test_settings_update_model.cpp" \
    "$settings_ui_root/settings_update_model.cpp" \
    "$build_dir/cJSON.o" \
    -o "$build_dir/test_settings_update_model"
"$build_dir/test_settings_update_model" "$test_root/fixtures/update" "$test_root/../../../docs/dev"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror -pthread \
    -DLAUNCHER_VERSION_RAW=0.8.12 -DLAUNCHER_CHANNEL_RAW=release \
    -I"$settings_ui_root" -I"$cjson_root" -I"$cp0_root/include" \
    "$test_root/test_settings_update_fetch.cpp" \
    "$settings_ui_root/settings_update_check.cpp" \
    "$settings_ui_root/settings_update_platform.cpp" \
    "$settings_ui_root/settings_update_model.cpp" \
    "$settings_ui_root/settings_update_install_model.cpp" \
    "$settings_ui_root/apps_backend.cpp" \
    "$settings_ui_root/apps_status_model.cpp" \
    "$build_dir/cJSON.o" "$build_dir/cp0_app_contract.o" "$build_dir/cp0_ui_metrics.o" -lm \
    -o "$build_dir/test_settings_update_fetch"
"$build_dir/test_settings_update_fetch" "$test_root/fixtures/update"
# Report 047 P2: the download and the install's rules (the bundle, the checksums, the guards, the one root command and
# what it refuses, the helper's status file, the exit-76 request, the progress steps, the rollback toast), then the
# real download with curl and sha256sum against the fake release server's bundle mode (a real small tarball). The root
# helper itself: projects/APPLaunch/pizero2w/tests/test-update-helper.sh (a fake root).
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    -I"$settings_ui_root" -I"$cjson_root" \
    "$test_root/test_settings_update_install_model.cpp" \
    "$settings_ui_root/settings_update_install_model.cpp" \
    "$settings_ui_root/settings_update_model.cpp" \
    "$build_dir/cJSON.o" \
    -o "$build_dir/test_settings_update_install_model"
"$build_dir/test_settings_update_install_model" "$test_root/fixtures/update"
# Report 047 P3, Settings > Updates > System packages (apt, list only): the simulation parser, the classifier (safe,
# launcher libraries, boot chain, the terminal, the Store's apps left out) on the P0 captures of the six boards
# (tests/fixtures/apt), the owner / ldd / installed.json parsers, detection and the page's texts
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    -I"$settings_ui_root" \
    "$test_root/test_settings_apt_model.cpp" \
    "$settings_ui_root/settings_apt_model.cpp" \
    -o "$build_dir/test_settings_apt_model"
"$build_dir/test_settings_apt_model" "$test_root/fixtures/apt"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    -I"$settings_ui_root" \
    "$test_root/test_settings_apt_upgrade_model.cpp" \
    "$settings_ui_root/settings_apt_upgrade_model.cpp" \
    "$settings_ui_root/settings_apt_model.cpp" \
    -o "$build_dir/test_settings_apt_upgrade_model"
"$build_dir/test_settings_apt_upgrade_model" "$test_root/fixtures/apt"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    -I"$settings_ui_root" \
    "$test_root/test_settings_wait_model.cpp" \
    "$settings_ui_root/settings_wait_model.cpp" \
    -o "$build_dir/test_settings_wait_model"
"$build_dir/test_settings_wait_model"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror -pthread \
    -DLAUNCHER_VERSION_RAW=0.8.12 -DLAUNCHER_CHANNEL_RAW=release \
    -I"$settings_ui_root" -I"$cjson_root" -I"$cp0_root/include" \
    "$test_root/test_settings_update_download.cpp" \
    "$settings_ui_root/settings_update_check.cpp" \
    "$settings_ui_root/settings_update_download.cpp" \
    "$settings_ui_root/settings_update_platform.cpp" \
    "$settings_ui_root/settings_update_model.cpp" \
    "$settings_ui_root/settings_update_install_model.cpp" \
    "$settings_ui_root/apps_backend.cpp" \
    "$settings_ui_root/apps_status_model.cpp" \
    "$build_dir/cJSON.o" "$build_dir/cp0_app_contract.o" "$build_dir/cp0_ui_metrics.o" -lm \
    -o "$build_dir/test_settings_update_download"
"$build_dir/test_settings_update_download" "$test_root/fixtures/update"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    -I"$settings_ui_root" \
    -I"$test_root/../../../ext_components/cp0_lvgl/include" \
    "$test_root/test_settings_bluetooth_model.cpp" \
    "$settings_ui_root/settings_bluetooth_model.cpp" \
    -o "$build_dir/test_settings_bluetooth_model"
"$build_dir/test_settings_bluetooth_model"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    -I"$settings_ui_root" \
    "$test_root/test_settings_battery_info_model.cpp" \
    "$settings_ui_root/settings_page_battery_info_model.cpp" \
    -o "$build_dir/test_settings_battery_info_model"
"$build_dir/test_settings_battery_info_model"
# Decision X12: Settings > Battery from a power_supply battery (fake sysfs trees, the cp0_lvgl reader)
${CC:-gcc} -std=c11 -Wall -Wextra -Werror \
    -I"$test_root/../../../ext_components/cp0_lvgl/include" \
    -c "$test_root/../../../ext_components/cp0_lvgl/src/cp0_power_supply.c" \
    -o "$build_dir/cp0_power_supply.o"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    -I"$settings_ui_root" \
    -I"$test_root/../../../ext_components/cp0_lvgl/include" \
    "$test_root/test_settings_battery_model.cpp" \
    "$settings_ui_root/settings_battery_model.cpp" \
    "$build_dir/cp0_power_supply.o" \
    -o "$build_dir/test_settings_battery_model"
"$build_dir/test_settings_battery_model"
# Report 030 (c-1): the Settings rows of each board (Battery, Brightness, Speaker) from fake trees and fake programs
# through the run-time capabilities (cp0_capabilities.c) and the row rules
${CC:-gcc} -std=c11 -Wall -Wextra -Werror \
    -I"$test_root/../../../ext_components/cp0_lvgl/include" \
    -c "$test_root/../../../ext_components/cp0_lvgl/src/cp0_capabilities.c" \
    -o "$build_dir/cp0_capabilities.o"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    -I"$settings_ui_root" \
    -I"$test_root/../../../ext_components/cp0_lvgl/include" \
    "$test_root/test_settings_capabilities.cpp" \
    "$settings_ui_root/settings_capabilities_model.cpp" \
    "$build_dir/cp0_capabilities.o" "$build_dir/cp0_power_supply.o" \
    -o "$build_dir/test_settings_capabilities"
"$build_dir/test_settings_capabilities"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    -I"$settings_ui_root" \
    "$test_root/test_settings_about_info_model.cpp" \
    "$settings_ui_root/settings_about_info_model.cpp" \
    -o "$build_dir/test_settings_about_info_model"
"$build_dir/test_settings_about_info_model"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    -I"$settings_ui_root" \
    "$test_root/test_settings_system_model.cpp" \
    "$settings_ui_root/settings_system_model.cpp" \
    -o "$build_dir/test_settings_system_model"
"$build_dir/test_settings_system_model"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror -pthread \
    -I"$settings_ui_root" \
    -I"$test_root/../../../ext_components/cp0_lvgl/include" \
    -I"$test_root/../../../SDK/github_source/eventpp/include" \
    "$test_root/test_settings_adapter.cpp" \
    "$settings_ui_root/settings_adapter.cpp" \
    "$settings_ui_root/settings_boot_action_policy.cpp" \
    -o "$build_dir/test_settings_adapter"
"$build_dir/test_settings_adapter"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    -I"$test_root/../../../ext_components/cp0_lvgl/include" \
    "$test_root/test_screensaver_model.cpp" \
    "$test_root/../main/ui/model/screensaver_model.cpp" \
    -o "$build_dir/test_screensaver_model"
"$build_dir/test_screensaver_model"
# P4: Calculator and dimmed clock layouts (pure, header-only; the Calculator test links the real layout service)
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    "$test_root/test_screensaver_clock_layout.cpp" \
    -o "$build_dir/test_screensaver_clock_layout"
"$build_dir/test_screensaver_clock_layout"
# A system suspend is told from the clocks only (CLOCK_BOOTTIME minus CLOCK_MONOTONIC), never from a stalled thread
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    "$test_root/test_resume_detector.cpp" \
    -o "$build_dir/test_resume_detector"
"$build_dir/test_resume_detector"
${CC:-gcc} -std=c11 -Wall -Wextra -Werror \
    -I"$test_root/../../../ext_components/cp0_lvgl/include" \
    -c "$test_root/../../../ext_components/cp0_lvgl/src/cp0_ui_metrics.c" \
    -o "$build_dir/calculator_layout_metrics.o"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    -I"$test_root/../../../ext_components/cp0_lvgl/include" \
    "$test_root/test_calculator_layout.cpp" \
    "$build_dir/calculator_layout_metrics.o" \
    -o "$build_dir/test_calculator_layout"
"$build_dir/test_calculator_layout"
# Quick controls: the model (state replies, texts, decisions, adapters, focus, the Controller acting only on
# activate()) and the layout (from the real layout service, at the scene sizes)
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror -pthread \
    "$test_root/test_quick_controls_model.cpp" \
    "$test_root/../main/ui/model/quick_controls_model.cpp" \
    -o "$build_dir/test_quick_controls_model"
"$build_dir/test_quick_controls_model"
${CC:-gcc} -std=c11 -Wall -Wextra -Werror \
    -I"$test_root/../../../ext_components/cp0_lvgl/include" \
    -c "$test_root/../../../ext_components/cp0_lvgl/src/cp0_ui_roller.c" \
    -o "$build_dir/quick_controls_layout_roller.o"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    -I"$test_root/../../../ext_components/cp0_lvgl/include" \
    "$test_root/test_quick_controls_layout.cpp" \
    "$build_dir/calculator_layout_metrics.o" \
    "$build_dir/quick_controls_layout_roller.o" -lm \
    -o "$build_dir/test_quick_controls_layout"
"$build_dir/test_quick_controls_layout"
# P5: the app contract's per-launch environment (the real layout service and the contract's reader)
${CC:-gcc} -std=c11 -Wall -Wextra -Werror \
    -I"$test_root/../../../ext_components/cp0_lvgl/include" \
    -c "$test_root/../../../ext_components/cp0_lvgl/src/cp0_app_contract.c" \
    -o "$build_dir/app_launch_env_contract.o"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    -I"$test_root/../../../ext_components/cp0_lvgl/include" \
    -I"$test_root/../main/ui" \
    "$test_root/test_app_launch_env.cpp" \
    "$test_root/../main/ui/app_launch_env.cpp" \
    "$build_dir/calculator_layout_metrics.o" \
    "$build_dir/app_launch_env_contract.o" \
    -o "$build_dir/test_app_launch_env"
"$build_dir/test_app_launch_env"
# Report 043 (PDA S7b): Settings > Screen > PDA mode, the canvases of each value from the board profile, where it is
# offered (the real layout service and writing zone), the stored value and the environment set at start
for unit in cp0_zone cp0_ui_osk; do
    ${CC:-gcc} -std=c11 -Wall -Wextra -Werror \
        -I"$test_root/../../../ext_components/cp0_lvgl/include" -I"$test_root/../../../ext_components/cp0_lvgl/src" \
        -c "$test_root/../../../ext_components/cp0_lvgl/src/$unit.c" -o "$build_dir/pda_mode_$unit.o"
done
for source in "$test_root"/../../../ext_components/cp0_lvgl/src/strokes/strokes_*.c; do
    ${CC:-gcc} -std=c11 -Wall -Wextra -Werror -I"$test_root/../../../ext_components/cp0_lvgl/include" \
        -c "$source" -o "$build_dir/pda_mode_$(basename "$source" .c).o"
done
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    -I"$test_root/../../../ext_components/cp0_lvgl/include" \
    -I"$test_root/../main/ui" \
    "$test_root/test_pda_mode.cpp" \
    "$test_root/../main/ui/pda_mode.cpp" \
    "$test_root/../main/ui/app_launch_env.cpp" \
    "$build_dir/calculator_layout_metrics.o" \
    "$build_dir/app_launch_env_contract.o" \
    "$build_dir"/pda_mode_*.o -lm \
    -o "$build_dir/test_pda_mode"
"$build_dir/test_pda_mode"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    -I"$test_root/../../../ext_components/cp0_lvgl/include" \
    "$test_root/test_lockscreen_state_model.cpp" \
    -o "$build_dir/test_lockscreen_state_model"
"$build_dir/test_lockscreen_state_model"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    -I"$test_root/../../../ext_components/cp0_lvgl/include" \
    "$test_root/test_esc_hold_lifecycle_model.cpp" \
    "$test_root/../main/ui/model/esc_hold_lifecycle_model.cpp" \
    -o "$build_dir/test_esc_hold_lifecycle_model"
"$build_dir/test_esc_hold_lifecycle_model"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    "$(dirname "$0")/test_esc_ui_watchdog.cpp" \
    -o "$build_dir/test_esc_ui_watchdog"
"$build_dir/test_esc_ui_watchdog"
${CC:-cc} -std=c11 -Wall -Wextra -Werror \
    -I"$(dirname "$0")/../../../ext_components/cp0_lvgl/include" \
    -c "$(dirname "$0")/../../../ext_components/cp0_lvgl/src/cp0_esc_state.c" \
    -o "$build_dir/cp0_esc_state.o"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror -pthread \
    -I"$(dirname "$0")/../../../ext_components/cp0_lvgl/include" \
    "$(dirname "$0")/test_esc_ui_watchdog_recovery.cpp" \
    "$build_dir/cp0_esc_state.o" \
    "$(dirname "$0")/../main/ui/esc_ui_watchdog.cpp" \
    -o "$build_dir/test_esc_ui_watchdog_recovery"
"$build_dir/test_esc_ui_watchdog_recovery"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    "$(dirname "$0")/test_launcher_navigation_model.cpp" \
    "$(dirname "$0")/../main/ui/model/launcher_navigation_model.cpp" \
    -o "$build_dir/test_launcher_navigation_model"
"$build_dir/test_launcher_navigation_model"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror -pthread \
    "$(dirname "$0")/test_app_registry_callback.cpp" \
    -o "$build_dir/test_app_registry_callback"
"$build_dir/test_app_registry_callback"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    "$(dirname "$0")/test_tile_default_policy.cpp" \
    -o "$build_dir/test_tile_default_policy"
"$build_dir/test_tile_default_policy"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    -I"$settings_ui_root" \
    "$test_root/test_settings_apps_model.cpp" \
    "$settings_ui_root/apps_backend.cpp" \
    "$settings_ui_root/apps_status_model.cpp" \
    "$settings_ui_root/settings_apps_model.cpp" \
    "$settings_ui_root/settings_apps_compat.cpp" \
    "$settings_ui_root/../desktop_entry.cpp" \
    -o "$build_dir/test_settings_apps_model"
"$build_dir/test_settings_apps_model"
# Settings > Apps shows only the apps that fit the board's screen (the launcher's own X-MinSize / X-Portrait rule, the
# registry reader on the backend's cache records, the Available list)
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    -I"$settings_ui_root" -I"$cjson_root" \
    "$test_root/test_settings_apps_compat.cpp" \
    "$settings_ui_root/apps_backend.cpp" \
    "$settings_ui_root/apps_status_model.cpp" \
    "$settings_ui_root/settings_apps_model.cpp" \
    "$settings_ui_root/settings_apps_compat.cpp" \
    "$settings_ui_root/settings_apps_registry_needs.cpp" \
    "$settings_ui_root/../desktop_entry.cpp" \
    "$build_dir/cJSON.o" \
    -o "$build_dir/test_settings_apps_compat"
"$build_dir/test_settings_apps_compat"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    -I"$settings_ui_root" \
    -I"$test_root/../../AppStore/main/interface" \
    "$test_root/test_settings_apps_registry_mirror.cpp" \
    "$settings_ui_root/settings_apps_registry_mirror.cpp" \
    "$test_root/../../AppStore/main/interface/shared_registry_store.cpp" \
    -o "$build_dir/test_settings_apps_registry_mirror"
"$build_dir/test_settings_apps_registry_mirror"
# Settings > Apps checks for app updates when it opens: the setting, the backend's saved time, which sources are due (TTL,
# disabled sources, attempts of this run), offline, the forced sync, the status lines
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    -I"$settings_ui_root" \
    "$test_root/test_settings_apps_autocheck.cpp" \
    "$settings_ui_root/settings_apps_autocheck.cpp" \
    "$settings_ui_root/apps_backend.cpp" \
    -o "$build_dir/test_settings_apps_autocheck"
"$build_dir/test_settings_apps_autocheck"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    "$test_root/test_dynamic_app_registry.cpp" \
    -o "$build_dir/test_dynamic_app_registry"
"$build_dir/test_dynamic_app_registry" "$test_root/../main/ui/desktop_app_loader.cpp"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    "$test_root/test_desktop_app_order.cpp" \
    "$test_root/../main/ui/model/desktop_app_order.cpp" \
    -o "$build_dir/test_desktop_app_order"
"$build_dir/test_desktop_app_order"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    -I"$test_root/../../../ext_components/cp0_lvgl/src" \
    "$test_root/test_home_order.cpp" \
    "$test_root/../main/ui/model/home_order.cpp" \
    "$test_root/../main/ui/model/desktop_app_order.cpp" \
    "$test_root/../../../ext_components/cp0_lvgl/src/cp0_config_service.cpp" \
    -o "$build_dir/test_home_order"
"$build_dir/test_home_order"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    "$test_root/test_home_move.cpp" \
    "$test_root/../main/ui/model/home_move.cpp" \
    "$test_root/../main/ui/model/home_order.cpp" \
    "$test_root/../main/ui/model/desktop_app_order.cpp" \
    -o "$build_dir/test_home_move"
"$build_dir/test_home_move"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    "$(dirname "$0")/test_launcher_media_model.cpp" \
    "$(dirname "$0")/../main/ui/model/launcher_media_model.cpp" \
    -o "$build_dir/test_launcher_media_model"
"$build_dir/test_launcher_media_model"

${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    -I"$(dirname "$0")/../../../ext_components/cp0_lvgl/include" \
    -I"$(dirname "$0")/../../../SDK/github_source/eventpp/include" \
    "$(dirname "$0")/test_launcher_media_controls.cpp" \
    "$(dirname "$0")/../main/ui/launcher_media_controls.cpp" \
    "$(dirname "$0")/../main/ui/model/launcher_media_model.cpp" \
    "$(dirname "$0")/../main/ui/model/setup_value_policy.cpp" \
    -o "$build_dir/test_launcher_media_controls"
"$build_dir/test_launcher_media_controls"

${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    -I"$(dirname "$0")/../../../ext_components/cp0_lvgl/include" \
    "$(dirname "$0")/test_global_hint_policy.cpp" \
    "$(dirname "$0")/../main/ui/model/global_hint_policy.cpp" \
    -o "$build_dir/test_global_hint_policy"
"$build_dir/test_global_hint_policy"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    "$(dirname "$0")/test_global_overlay_model.cpp" \
    -o "$build_dir/test_global_overlay_model"
"$build_dir/test_global_overlay_model"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    -I"$(dirname "$0")/../../../ext_components/cp0_lvgl/include" \
    "$(dirname "$0")/test_st_key_encoder.cpp" \
    "$(dirname "$0")/../main/ui/model/st_key_encoder.cpp" \
    -o "$build_dir/test_st_key_encoder"
"$build_dir/test_st_key_encoder"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    -I"$(dirname "$0")/../../../ext_components/cp0_lvgl/include" \
    "$(dirname "$0")/test_st_viewport_model.cpp" \
    -o "$build_dir/test_st_viewport_model"
"$build_dir/test_st_viewport_model"
# Settings > Screen > Idle dim level, Terminal text size, Screen size (2026-11-18): the stored values, the precedence rules,
# the panel size from a diagonal, and install.sh's own screen_mm() / valid_size / valid_mm against the launcher's
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    -I"$test_root/../../../ext_components/cp0_lvgl/include" \
    "$test_root/test_screen_prefs_model.cpp" \
    -o "$build_dir/test_screen_prefs_model"
"$build_dir/test_screen_prefs_model" "$test_root/../pizero2w/install.sh"
${CXX:-g++} -std=c++17 -Wall -Wextra -Werror \
    "$(dirname "$0")/test_terminal_unicode.cpp" \
    "$(dirname "$0")/../main/ui/model/terminal_unicode.cpp" \
    -o "$build_dir/test_terminal_unicode"
"$build_dir/test_terminal_unicode"

# Exercise the real Bluetooth page and LVGL event dispatch on the host.
# Needs libsdl2-dev (pkg-config sdl2). Without it: SKIP with a clear message, unless CI=1 or REQUIRE_SDL2=1.
if pkg-config --exists sdl2 || [ "${CI:-}" = 1 ] || [ "${REQUIRE_SDL2:-}" = 1 ]; then
    repo_root=$(CDPATH= cd -- "$test_root/../../.." && pwd)
    lvgl_root="$repo_root/SDK/github_source/lvgl/lvgl_9_5/lvgl"
    bluetooth_build_dir="$build_dir/bluetooth_ui"
    mkdir -p "$bluetooth_build_dir"
    sdl_cflags=$(pkg-config --cflags sdl2)
    sdl_libs=$(pkg-config --libs sdl2)
    find "$lvgl_root/src" -type f -name '*.c' -print > "$bluetooth_build_dir/lvgl_sources"
    set --
    while IFS= read -r source; do
        object="$bluetooth_build_dir/${source#"$lvgl_root/"}.o"
        mkdir -p "$(dirname "$object")"
        ${CC:-gcc} -DLV_CONF_INCLUDE_SIMPLE -DLV_KCONFIG_IGNORE \
            -I"$test_root/low_battery_ui" -I"$lvgl_root/.." -I"$lvgl_root" \
            $sdl_cflags -c "$source" -o "$object"
        set -- "$@" "$object"
    done < "$bluetooth_build_dir/lvgl_sources"
    ${CXX:-g++} -std=c++17 -fno-access-control -pthread \
        -DLV_CONF_INCLUDE_SIMPLE -DLV_KCONFIG_IGNORE \
        -I"$test_root/low_battery_ui" -I"$lvgl_root/.." -I"$lvgl_root" \
        -I"$repo_root/ext_components/cp0_lvgl/include" \
        -I"$test_root/../main/include" -I"$test_root/../main/ui" \
        -I"$repo_root/SDK/github_source/eventpp/include" \
        -I"$repo_root/SDK/components/utilities/include" \
        $sdl_cflags \
        "$repo_root/ext_components/cp0_lvgl/src/cp0_font_service.cpp" \
        "$test_root/../main/ui/keyboard_text_input.cpp" \
        "$settings_ui_root/settings_bluetooth_page.cpp" \
        "$settings_ui_root/settings_bluetooth_model.cpp" \
        "$test_root/bluetooth_ui/test_bluetooth_ui.cpp" \
        "$@" -lm $sdl_libs -o "$bluetooth_build_dir/test_bluetooth_ui"
    "$bluetooth_build_dir/test_bluetooth_ui"
else
    echo "SKIP test_bluetooth_ui (libsdl2-dev missing: sudo apt install libsdl2-dev)"
fi
