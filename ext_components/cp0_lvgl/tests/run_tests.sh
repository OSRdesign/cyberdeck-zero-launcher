#!/bin/sh
# SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
# SPDX-License-Identifier: MIT

set -eu
build_dir="${TMPDIR:-/tmp}/cp0-lvgl-tests"
mkdir -p "$build_dir"

root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
binary="${TMPDIR:-/tmp}/cp0_lvgl_test_async_utils.$$"
esc_state_object="${TMPDIR:-/tmp}/cp0_esc_state.$$.$$.o"
# Report 030: the run-time capabilities (and the power_supply reader they use), compiled as C once for the C++ tests too
caps_object="${TMPDIR:-/tmp}/cp0_capabilities.$$.o"
power_supply_object="${TMPDIR:-/tmp}/cp0_power_supply.$$.o"
trap 'rm -f "$binary" "$esc_state_object" "$caps_object" "$power_supply_object"' EXIT HUP INT TERM
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror -I"$root/include" \
    -c "$root/src/cp0_esc_state.c" -o "$esc_state_object"
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror -I"$root/include" \
    -c "$root/src/cp0_capabilities.c" -o "$caps_object"
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror -I"$root/include" \
    -c "$root/src/cp0_power_supply.c" -o "$power_supply_object"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/src" "$root/tests/test_c_api_boundary.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/src" "$root/tests/test_audio_runtime_lifecycle.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -pthread \
    -I"$root/include" -I"$root/src/cp0" \
    -I"$root/../Miniaudio/include" \
    -I"$root/../../SDK/github_source/eventpp/include" \
    "$root/src/cp0/cp0_audio_system_sound_player.cpp" \
    "$root/tests/test_audio_system_sound_player.cpp" -ldl -lm -o "$binary"
"$binary"

# Task c-7 (0.8.7-c7.1 died 0.6 s after start on the FZ-M1): the player's worker thread runs first, as the tablet's
# scheduler made it, and must not touch a member the constructor has not built yet (real WAV files decoded)
"${CXX:-c++}" -std=c++17 -g -Wall -Wextra -Werror -pthread \
    -I"$root/include" -I"$root/src/cp0" \
    -I"$root/../Miniaudio/include" \
    -I"$root/../../SDK/github_source/eventpp/include" \
    "$root/src/cp0/cp0_audio_system_sound_player.cpp" \
    "$root/tests/test_audio_sound_player_start.cpp" -ldl -lm -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/include" "$root/tests/test_async_testable_utils.cpp" -o "$binary"
"$binary"

"${CC:-cc}" -std=c11 -Wall -Wextra -Werror \
    -I"$root/src" "$root/tests/test_keyboard_input_lifecycle.c" -o "$binary"
"$binary"

"${CC:-cc}" -std=c11 -Wall -Wextra -Werror \
    -I"$root/src" "$root/tests/test_keyboard_thread_lifecycle.c" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/src" "$root/tests/test_sync_signal.cpp" -o "$binary"
"$binary"

# the volume: pactl when a server answers, else the local card's control through amixer (report 030 C3, fake programs)
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/src/cp0" -I"$root/include" \
    "$root/src/cp0/cp0_audio_mixer_control.cpp" \
    "$root/tests/test_audio_mixer_control.cpp" "$caps_object" "$power_supply_object" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/src" "$root/tests/test_integer_codec.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/src" \
    "$root/src/cp0_bluetooth_api_contract.cpp" \
    "$root/tests/test_bluetooth_api_contract.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/src/cp0" \
    "$root/src/cp0/cp0_bluetooth_error_policy.cpp" \
    "$root/tests/test_bluetooth_error_policy.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    "$root/tests/test_bluetooth_recovery.cpp" -o "$binary"
"$binary"

# Bluetooth audio facts: the UUID helpers of the device record (cp0_bluetooth_device_facts.hpp)
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/src" "$root/tests/test_bluetooth_device_facts.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/src" "$root/tests/test_pointer_lifecycle.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/src" "$root/tests/test_font_cache_policy.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/include" -I"$root/src/cp0" \
    "$root/tests/test_wifi_error_policy.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -pthread \
    -I"$root/include" -I"$root/../../SDK/github_source/eventpp/include" \
    "$root/src/cp0/cp0_network_policy.cpp" \
    "$root/src/cp0_network_api_contract.cpp" \
    "$root/tests/test_wifi_connection.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -pthread \
    -I"$root/include" \
    "$root/tests/test_bounded_task_registry.cpp" -o "$binary"
"$binary"

# The Settings menu tree (cp0_tree.hpp): child walks, handles stable across appends, erase_children, destruction
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/include" "$root/tests/test_cp0_tree.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -pthread \
    -I"$root/src" "$root/tests/test_runner_contract.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/src" "$root/tests/test_runner_resume_callback.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -pthread \
    -I"$root/src" "$root/tests/test_init_once.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -pthread \
    -I"$root/src" -I"$root/../../SDK/github_source/eventpp/include" \
    "$root/tests/test_signal_registration.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/src" \
    "$root/src/cp0_init_plan.c" \
    "$root/tests/test_init_plan.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/src" \
    "$root/src/cp0_display_screenshot_contract.cpp" \
    "$root/tests/test_display_screenshot_contract.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/src" \
    "$root/src/cp0_audio_api_contract.cpp" \
    "$root/tests/test_audio_api_contract.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/src" \
    "$root/src/cp0_camera_api_contract.cpp" \
    "$root/tests/test_camera_api_contract.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -pthread \
    -I"$root/include" -I"$root/src" \
    -I"$root/../../SDK/github_source/eventpp/include" \
    "$root/src/cp0_camera_api_contract.cpp" \
    "$root/src/cp0/cp0_camera_viewport.cpp" \
    "$root/src/sdl/sdl_lvgl_camera.cpp" \
    "$root/tests/test_sdl_camera_shutdown.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/src/cp0" \
    "$root/src/cp0/cp0_framebuffer_codec.cpp" \
    "$root/tests/test_framebuffer_codec.cpp" -o "$binary"
"$binary"

"${CC:-cc}" -std=c11 -O2 -Wall -Wextra -Werror \
    -I"$root/src/cp0" \
    "$root/src/cp0/cp0_fb_output.c" \
    "$root/tests/test_fb_output.c" -o "$binary"
"$binary"

"${CC:-cc}" -std=c11 -Wall -Wextra -Werror -pthread \
    -I"$root/include" \
    "$root/src/cp0_backlight_profile.c" \
    "$root/tests/test_backlight_profile.c" "$caps_object" "$power_supply_object" -o "$binary"
"$binary"

# Report 030 (c-1): the run-time capabilities on fake trees and fake programs (backlight: none, on/off at max 1, levels,
# the kernel's preference, the profile; sound: HDMI only, the tablet's HDA card, the Pi 3A+ jack, a server's sinks,
# a server that does not answer; the board hints; the program runner)
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror \
    -I"$root/include" \
    "$root/tests/test_capabilities.c" "$caps_object" "$power_supply_object" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/src" "$root/src/cp0_alsa_parser.cpp" \
    "$root/tests/test_alsa_parser.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/src" \
    "$root/src/cp0_alsa_parser.cpp" \
    "$root/src/cp0_soundcard_contract.cpp" \
    "$root/tests/test_soundcard_contract.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/src/cp0" \
    "$root/src/cp0/cp0_camera_viewport.cpp" \
    "$root/tests/test_camera_viewport.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/src/cp0" \
    "$root/src/cp0/cp0_desktop_exec_policy.cpp" \
    "$root/tests/test_desktop_exec_policy.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/src" \
    "$root/tests/test_process_api_contract.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/src/cp0" \
    "$root/src/cp0/cp0_network_policy.cpp" \
    "$root/tests/test_network_policy.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/include" -I"$root/src" \
    "$root/src/cp0_network_api_contract.cpp" \
    "$root/tests/test_network_api_contract.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -pthread \
    -ffunction-sections -fdata-sections -Wl,--gc-sections \
    -I"$root/include" -I"$root/src" -I"$root/src/cp0" \
    -I"$root/../../SDK/github_source/eventpp/include" \
    "$root/src/cp0/cp0_process_commands.cpp" \
    "$root/tests/test_process_command_timeout.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/src" "$root/tests/test_callback_result.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/src" "$root/tests/test_callback_contract.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/src" "$root/tests/test_callback_owner_contract.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/src" "$root/tests/test_lvgl_callback_boundary.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/src" "$root/tests/test_sudo_timer_callback_boundary.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -pthread \
    -I"$root/src" "$root/tests/test_external_process_group.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/include" "$root/tests/test_esc_exit_policy.cpp" -o "$binary"
"$binary"

# Esc-hold watcher of external apps: every keyboard, hotplug, unplug while held, no fd leak; task c-7: the media-key
# devices (their media keys only, never Esc nor Super) and one press seen by two sources counted once
media_keys_object="${TMPDIR:-/tmp}/cp0_media_keys.$$.o"
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror -I"$root/src/cp0" \
    -c "$root/src/cp0/cp0_media_keys.c" -o "$media_keys_object"
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/src/cp0" \
    "$root/src/cp0/cp0_esc_key_watch.cpp" "$media_keys_object" \
    "$root/tests/test_esc_key_watch.cpp" -o "$binary"
"$binary"
rm -f "$media_keys_object"

# Task c-7: the keys a media-key device delivers and the dedupe across devices, on a fake clock (ASan + UBSan when the
# compiler has them)
media_san="-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all"
if ! printf 'int main(void){return 0;}\n' | "${CC:-cc}" -x c $media_san - -o "$binary" 2>/dev/null; then
    echo "NOTE media keys test without sanitizers (no ASan/UBSan runtime)"
    media_san=""
fi
"${CC:-cc}" -std=c11 -g -Wall -Wextra -Werror $media_san \
    -I"$root/src/cp0" \
    "$root/src/cp0/cp0_media_keys.c" \
    "$root/tests/test_media_keys.c" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -pthread \
    -I"$root/include" -I"$root/src" \
    "$esc_state_object" \
    "$root/src/sdl/sdl_external_app_runner.cpp" \
    "$root/tests/test_sdl_external_app_runner.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/include" -I"$root/src" \
    "$root/src/cp0_filesystem_api.cpp" \
    "$root/src/cp0_posix_filesystem.cpp" \
    "$root/tests/test_posix_filesystem.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/src" \
    "$root/src/cp0_resource_path_policy.cpp" \
    "$root/tests/test_resource_path_policy.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -pthread \
    -I"$root/include" -I"$root/src" \
    -I"$root/../../SDK/github_source/eventpp/include" \
    "$root/src/cp0_filesystem_api.cpp" \
    "$root/src/cp0_posix_filesystem.cpp" \
    "$root/src/cp0_resource_path_policy.cpp" \
    "$root/src/sdl/sdl_lvgl_filesystem.cpp" \
    "$root/tests/test_sdl_filesystem_api.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/include" "$root/tests/test_dispatch_testable.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/include" "$root/tests/test_dispatch_fallback.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/include" "$root/tests/test_battery_testable.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/include" -I"$root/src" \
    "$root/src/cp0_battery_codec.cpp" \
    "$root/tests/test_battery_codec.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -pthread \
    -I"$root/include" -I"$root/src" \
    "$root/tests/test_battery_snapshot_cache.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -pthread \
    -I"$root/src" \
    "$root/src/cp0_battery_lifecycle.cpp" \
    "$root/tests/test_battery_lifecycle.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/src" "$root/tests/test_battery_timer_release.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/src" "$root/tests/test_battery_runtime_shutdown.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/src" "$root/tests/test_runner_service_shutdown.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/src" "$root/tests/test_rpc_runtime_contract.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -pthread \
    -I"$root/src" "$root/tests/test_dispatch_shutdown_gate.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -pthread \
    -I"$root/src" "$root/src/cp0_battery_lifecycle.cpp" \
    "$root/tests/test_battery_init_failure.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -pthread \
    -I"$root/src" \
    "$root/src/cp0_status_lifecycle.cpp" \
    "$root/tests/test_status_lifecycle.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/src" "$root/tests/test_status_component_contract.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/src" "$root/tests/test_owned_component_lifecycle.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/src" "$root/tests/test_status_mount_rollback.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/src" "$root/tests/test_component_delete_callback.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/src" "$root/tests/test_screen_component_detach.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/src" "$root/tests/test_screen_delete_cleanup.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/include" -I"$root/src" \
    "$root/src/cp0_battery_codec.cpp" \
    "$root/src/cp0_battery_api_contract.cpp" \
    "$root/tests/test_battery_api_contract.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -pthread \
    -I"$root/include" -I"$root/src" \
    -I"$root/../../SDK/github_source/eventpp/include" \
    "$root/src/cp0_battery_codec.cpp" \
    "$root/src/cp0_battery_api_contract.cpp" \
    "$root/src/cp0_battery_lifecycle.cpp" \
    "$root/src/sdl/sdl_lvgl_bq27220.cpp" \
    "$root/tests/test_sdl_bq27220_api.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/include" -I"$root/src" \
    "$root/src/cp0_osinfo_codec.cpp" \
    "$root/tests/test_osinfo_codec.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/include" -I"$root/src" \
    "$root/src/cp0_osinfo_codec.cpp" \
    "$root/src/cp0_osinfo_contract.cpp" \
    "$root/tests/test_osinfo_contract.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/src" \
    "$root/src/cp0_settings_policy.cpp" \
    "$root/tests/test_settings_policy.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/src" \
    "$root/src/cp0_pty_contract.cpp" \
    "$root/tests/test_pty_contract.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -pthread \
    -I"$root/include" -I"$root/src" \
    -I"$root/../../SDK/github_source/eventpp/include" \
    "$root/src/cp0_pty_contract.cpp" \
    "$root/src/sdl/sdl_lvgl_pty.cpp" \
    "$root/tests/test_pty_runtime.cpp" -lutil -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -pthread \
    -I"$root/include" -I"$root/src" \
    "$root/src/cp0_config_service.cpp" \
    "$root/tests/test_config_service.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -pthread \
    -I"$root/include" -I"$root/src" "$root/src/cp0_sudo_coordinator.cpp" \
    "$root/tests/test_sudo_coordinator.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/src" "$root/tests/test_sudo_prompt_key_policy.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -pthread \
    -I"$root/include" -I"$root/src" \
    "$root/src/cp0_sudo_request_factory.cpp" \
    "$root/tests/test_sudo_request_factory.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -pthread \
    -I"$root/src" \
    "$root/tests/test_sudo_worker_registry.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/src" "$root/tests/test_sudo_command.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/src" "$root/tests/test_sudo_c_api_boundary.cpp" -o "$binary"
"$binary"

# time zone names (Settings > Date & Time > Time zone, the sudo admin command TimezoneSet)
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/include" "$root/src/cp0_timezone.cpp" "$root/tests/test_timezone.cpp" -o "$binary"
"$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -pthread \
    -I"$root/include" -I"$root/src" "$root/src/cp0_process_runner.cpp" \
    "$root/tests/test_process_runner.cpp" -o "$binary"
"$binary"

# The keymap test links libxkbcommon (apt: libxkbcommon-dev). Without it: SKIP with a clear message, unless CI=1 or
# REQUIRE_XKBCOMMON=1, where a missing library stays a hard failure (the compile below fails as before).
if printf '#include <xkbcommon/xkbcommon.h>\n' | "${CC:-cc}" -E -x c - >/dev/null 2>&1 \
    || [ "${CI:-}" = 1 ] || [ "${REQUIRE_XKBCOMMON:-}" = 1 ]; then
    "${CC:-cc}" -std=c11 -Wall -Wextra -Werror \
        -I"$root/include" -I"$root/src/cp0" \
        "$root/src/cp0/cp0_keyboard_keymap.c" \
        "$root/tests/test_keyboard_keymap.c" -lxkbcommon -o "$binary"
    "$binary"
else
    echo "SKIP test_keyboard_keymap (libxkbcommon-dev missing: sudo apt install libxkbcommon-dev)"
fi

"${CC:-cc}" -std=c11 -Wall -Wextra -Werror -pthread \
    -I"$root/include" -I"$root/src" \
    "$root/src/cp0_keyboard_text.c" \
    "$root/src/cp0_esc_state.c" \
    "$root/src/cp0_keyboard_queue.c" \
    "$root/tests/test_keyboard_contract.c" -o "$binary"
"$binary"

"${CC:-cc}" -std=c11 -Wall -Wextra -Werror -pthread -fsanitize=thread -g \
    -I"$root/include" "$root/src/cp0_esc_state.c" \
    "$root/tests/test_esc_state_tsan.c" -o "$binary"
TSAN_OPTIONS="halt_on_error=1" "$binary"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/include" "$root/tests/test_keyboard_input_context.cpp" -o "$binary"
"$binary"

# F1 phase 0: keyboard presence (parser against every device seen on the boards, rescan timing, inotify
# watcher), the keyboard thread's source bookkeeping (no duplicated keys), the input policy file
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror -pthread \
    -I"$root/include" \
    "$root/src/cp0/cp0_keyboard_presence.c" \
    "$root/tests/test_keyboard_presence.c" -o "$binary"
"$binary" "$root/tests/fixtures/proc_bus_input_devices_all_boards.txt" "$root/tests/fixtures/proc_bus_input_devices_fzm1.txt" \
    "$root/tests/fixtures/proc_bus_input_devices_fzm1_full.txt"

"${CC:-cc}" -std=c11 -Wall -Wextra -Werror -pthread -fsanitize=thread -g \
    -I"$root/include" \
    "$root/src/cp0/cp0_keyboard_presence.c" \
    "$root/tests/test_keyboard_presence.c" -o "$binary"
TSAN_OPTIONS="halt_on_error=1" "$binary" "$root/tests/fixtures/proc_bus_input_devices_all_boards.txt" "$root/tests/fixtures/proc_bus_input_devices_fzm1.txt" \
    "$root/tests/fixtures/proc_bus_input_devices_fzm1_full.txt"

"${CC:-cc}" -std=c11 -Wall -Wextra -Werror \
    -I"$root/src/cp0" \
    "$root/src/cp0/cp0_keyboard_sources.c" \
    "$root/tests/test_keyboard_sources.c" -o "$binary"
"$binary"

# Pointer navigation core (dead zone, axis, step rate and its cap, release, tap / hold / drag / click guard, the tap
# filter (min_click_ms) and its per-device table, wheel,
# the APPLAUNCH_POINTER_* overrides, the process-wide switch) against traces of the measured HackBerry pad; the
# pointer classifier is in test_keyboard_presence above
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror \
    -I"$root/include" \
    "$root/src/cp0_pointer_nav.c" \
    "$root/tests/test_pointer_nav.c" -o "$binary"
"$binary"

# Multitasking P-c: the slot-aware touch tracker (single touch unchanged against the reader of before), the
# three-finger hold G1 (study 026 section 5.3 cases in both touch orientations) and the status strip long-press G2, then
# G1 replayed over the P-a recordings of the deck and the Pi 3A+ (the analyser's numbers: deck 9 + 0 + 8 of 20 holds,
# Pi 3A+ 9 of 10, no false positive); AddressSanitizer + UndefinedBehaviorSanitizer when the compiler has them
mt_san="-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all"
if ! printf 'int main(void){return 0;}\n' | "${CC:-cc}" -x c $mt_san - -o "$binary" 2>/dev/null; then
    echo "NOTE touch tracker / gesture tests without sanitizers (no ASan/UBSan runtime)"
    mt_san=""
fi
"${CC:-cc}" -std=c11 -g -Wall -Wextra -Werror $mt_san \
    -I"$root/include" \
    "$root/src/cp0_touch_slots.c" \
    "$root/tests/test_touch_slots.c" -o "$binary"
"$binary"
"${CC:-cc}" -std=c11 -g -Wall -Wextra -Werror $mt_san \
    -I"$root/include" \
    "$root/src/cp0_touch_slots.c" "$root/src/cp0_gesture_g1.c" "$root/src/cp0_gesture_g2.c" \
    "$root/tests/test_gesture_g1.c" -lm -o "$binary"
"$binary" > /dev/null || "$binary"
"${CC:-cc}" -std=c11 -g -Wall -Wextra -Werror $mt_san \
    -I"$root/include" \
    "$root/src/cp0_touch_slots.c" "$root/src/cp0_gesture_g1.c" "$root/src/cp0_ui_metrics.c" \
    "$root/tests/test_g1_replay.c" -lm -o "$binary"
fx="$root/tests/fixtures/mta"
gzip -dc "$fx/mtrec-zero7-20261020-000203.csv.gz" | "$binary" - 640x480 9/10 0
gzip -dc "$fx/mtrec-zero7-20261020-000730.csv.gz" | "$binary" - 640x480 0/0 0
gzip -dc "$fx/mtrec-zero7-20261020-000753.csv.gz" | "$binary" - 640x480 8/10 0
gzip -dc "$fx/mtrec-PI3A-20261020-002544.csv.gz" | "$binary" - 800x480 9/10 0

# Multitasking P-e: the app side of the lifecycle protocol (parse, environment, hide / show / close over a socketpair,
# the answer, the launcher going away, the key rule); AddressSanitizer + UndefinedBehaviorSanitizer as above
"${CC:-cc}" -std=c11 -g -Wall -Wextra -Werror $mt_san \
    -I"$root/include" \
    "$root/src/cp0_app_lifecycle.c" \
    "$root/tests/test_app_lifecycle.c" -o "$binary"
"$binary"

"${CC:-cc}" -std=c11 -Wall -Wextra -Werror \
    -I"$root/include" \
    "$root/src/cp0/cp0_input_state.c" \
    "$root/src/cp0_app_contract.c" \
    "$root/src/cp0_ui_metrics.c" \
    "$root/tests/test_input_state.c" -o "$binary"
"$binary"

# Task 014 P5: the app contract (environment, screen.state and input.state read back as the launcher writes them,
# the token fallback, the on-screen keyboard rule shared with the launcher's keyboard)
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror \
    -I"$root/include" \
    "$root/src/cp0_app_contract.c" \
    "$root/src/cp0_ui_metrics.c" \
    "$root/src/cp0_ui_osk.c" \
    "$root/src/cp0/cp0_ui_state.c" \
    "$root/src/cp0/cp0_input_state.c" \
    "$root/tests/test_app_contract.c" -o "$binary"
"$binary"

# Report 032: the status feed (status.state: the exact text, the round trip, the atomic write, a missing file, a launcher
# that is gone) and the sysfs fallback's Wi-Fi interface under any name (wlan0, wlp2s0, a USB dongle), on fake trees
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror \
    -I"$root/include" \
    "$root/src/cp0_app_contract.c" \
    "$root/src/cp0_ui_metrics.c" \
    "$root/src/cp0/cp0_ui_state.c" \
    "$root/src/cp0/cp0_status_state.c" \
    "$root/tests/test_status_state.c" -o "$binary"
"$binary"

# Report 035: board.state (the exact text, the round trip, absent keys, the atomic write, a launcher that is gone) and the
# app side of launcher.sock (the path, no service at once, ok / err, a silent server costs the timeout at most)
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror \
    -I"$root/include" \
    "$root/src/cp0_app_contract.c" \
    "$root/src/cp0_ui_metrics.c" \
    "$root/src/cp0/cp0_ui_state.c" \
    "$root/src/cp0/cp0_board_state.c" \
    "$root/tests/test_board_state.c" -o "$binary"
"$binary"
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror \
    -I"$root/include" \
    "$root/src/cp0_app_client.c" \
    "$root/tests/test_app_client.c" -o "$binary"
"$binary"
# the shared TextField's text and selection model (cp0_ui_text_edit.hpp, header only): UTF-8 boundaries, the selection,
# the maximum length, what a paste may carry
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
    -I"$root/include" "$root/tests/test_ui_text_edit.cpp" -o "$binary"
"$binary"

# The renderer file needs FreeType's headers (apt: libfreetype-dev); without them: SKIP, unless CI=1
ft_flags=$(pkg-config --cflags freetype2 2>/dev/null || true)
if printf '#include <ft2build.h>\n' | "${CC:-cc}" -E $ft_flags -x c - >/dev/null 2>&1 \
    || [ "${CI:-}" = 1 ] || [ "${REQUIRE_FREETYPE:-}" = 1 ]; then
    "${CC:-cc}" -std=c11 -Wall -Wextra -Werror \
        -I"$root/include" $ft_flags \
        "$root/src/cp0/cp0_statusbar.c" \
        "$root/tests/test_statusbar_wifi.c" -lfreetype -lm -o "$binary"
    "$binary"
    # the SSH indicator in the renderer, with the shipped fonts: no session draws as before, the slot's width at 100 %
    # and 72 % (how far the header's Esc moves), nothing else moves, the colours, the battery's percentage yielding
    "${CC:-cc}" -std=c11 -Wall -Wextra -Werror \
        -I"$root/include" $ft_flags \
        "$root/src/cp0/cp0_statusbar.c" \
        "$root/tests/test_statusbar_ssh.c" -lfreetype -lm -o "$binary"
    "$binary" "$root/../../projects/APPLaunch/APPLaunch/share/font"
else
    echo "SKIP test_statusbar_wifi, test_statusbar_ssh (libfreetype-dev missing: sudo apt install libfreetype-dev)"
fi

# Task 014 P1b: layout service (classes, density, tokens, pinned deck / Pi 3A+ presets, compat placement,
# screen.state)
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror \
    -I"$root/include" \
    "$root/src/cp0_ui_metrics.c" \
    "$root/src/cp0/cp0_ui_state.c" \
    "$root/tests/test_ui_metrics.c" -o "$binary"
"$binary"

# Task 014 P2a: roller maths and the native Settings page layout (centre row, falloff, snap, width cap, tokens)
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror \
    -I"$root/include" \
    "$root/src/cp0_ui_metrics.c" \
    "$root/src/cp0_ui_roller.c" \
    "$root/tests/test_ui_roller.c" -o "$binary"
"$binary"

# CompactList (the apps' list): layout from the tokens in both densities, row tops, scroll-to-visible with one row of
# context, item stepping, keys, the tap rule, the live refresh rule (selection and scroll kept)
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror \
    -I"$root/include" \
    "$root/src/cp0_ui_metrics.c" \
    "$root/src/cp0_ui_roller.c" \
    "$root/src/cp0_ui_list.c" \
    "$root/src/cp0_ui_theme.c" \
    "$root/tests/test_ui_list.c" -o "$binary"
"$binary"

# Task L1: the shared status strip's place from the shell tokens, the Wi-Fi signal rule, the leftmost drawn column
# (X12: and the battery rule; 2026-10-30: the SSH indicator's rule and blink tick)
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror \
    -I"$root/include" \
    "$root/src/cp0_ui_metrics.c" \
    "$root/src/cp0_ui_status_strip.c" \
    "$root/tests/test_ui_status_strip.c" -o "$binary"
"$binary"

# Decision X12 (report 028): the power_supply battery reader on fake sysfs trees (absent, AC only, discharging,
# charging, full, the device choice, $APPLAUNCH_POWER_SUPPLY_ROOT)
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror \
    -I"$root/include" \
    "$root/src/cp0_power_supply.c" \
    "$root/tests/test_power_supply.c" -o "$binary"
"$binary"

# SSH indicator P1: the incoming SSH watch (cp0_ssh_watch.h) on fake trees (/proc/net/tcp(6) lines, sshd's ports from
# Port / ListenAddress / Include and $APPLAUNCH_SSH_PORTS, the LISTEN filter, the two-sample confirmation, activity from
# byte counters and the queue fallback, malformed files) and on real loopback sockets (count, activity through
# NETLINK_SOCK_DIAG: SKIP when the kernel refuses it, REQUIRE_SOCK_DIAG=1 makes that a failure); AddressSanitizer +
# UndefinedBehaviorSanitizer when the compiler has them (mt_san above)
"${CC:-cc}" -std=c11 -g -Wall -Wextra -Werror $mt_san \
    -I"$root/include" \
    "$root/src/cp0_ssh_watch.c" \
    "$root/tests/test_ssh_watch.c" -o "$binary"
"$binary"

# Task 014 P2b: on-screen keyboard core (layout from the tokens, pages, Shift / Ctrl state machine, key event
# sequences, presence policy gate, dialog placement) and its injection path (press + release with text through the
# real queue, Ctrl+C, the Esc state and the release owed when the keyboard goes away mid-press, the text hint)
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror \
    -I"$root/include" -I"$root/src" \
    "$root/src/cp0_ui_metrics.c" \
    "$root/src/cp0_ui_osk.c" \
    "$root/src/cp0_app_contract.c" \
    "$root/tests/test_ui_osk.c" -o "$binary"
"$binary"

# Report 041 (PDA S3): the writing zone's pure core (the band's geometry, the hit test, the touch router, the strip's
# sticky modifiers, what a recogniser result types, the mode line) and the whole path through the real recogniser with
# the shipped tables; AddressSanitizer + UndefinedBehaviorSanitizer when the compiler has them (mt_san above)
"${CC:-cc}" -std=c11 -g -Wall -Wextra -Werror $mt_san \
    -I"$root/include" -I"$root/src" \
    -DZONE_TABLE_DIR="\"$root/../../projects/APPLaunch/APPLaunch/strokes\"" \
    "$root/src/cp0_zone.c" \
    "$root/src/cp0_ui_osk.c" \
    "$root/src/cp0_ui_metrics.c" \
    "$root/src/cp0_app_contract.c" \
    "$root"/src/strokes/strokes_*.c \
    "$root/tests/test_zone.c" -lm -o "$binary"
"$binary"

# Task 014 P3a / P3b: info row layout (key / value, key cap, dots, the two-line wrap on Compact) and the dialog layout
# (tokens, centred above the on-screen keyboard, buttons / padding / header / scrolling steps at the five sizes)
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror \
    -I"$root/include" \
    "$root/src/cp0_ui_metrics.c" \
    "$root/src/cp0_ui_roller.c" \
    "$root/src/cp0_ui_info.c" \
    "$root/tests/test_ui_info.c" -o "$binary"
"$binary"

"${CC:-cc}" -std=c11 -Wall -Wextra -Werror \
    -I"$root/include" \
    "$root/src/cp0_ui_metrics.c" \
    "$root/src/cp0_ui_osk.c" \
    "$root/src/cp0_app_contract.c" \
    "$root/src/cp0_ui_dialog.c" \
    "$root/tests/test_ui_dialog.c" -o "$binary"
"$binary"

# Task 014 P4: overlay sizes (toast, media OSD, loading): the compat branch and the pinned DECK / COMPACT tables equal
# today's numbers, computed sizes come from the tokens
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror \
    -I"$root/include" \
    "$root/src/cp0_ui_metrics.c" \
    "$root/src/cp0_ui_overlay.c" \
    "$root/tests/test_ui_overlay.c" -o "$binary"
"$binary"

# Report 067 T1: the colour themes (Dark = today's values and the CP0_*_RGB macros, every field filled in every
# theme, the WCAG contrast floors, ids / names / the active theme, the derivation rule); the header and source stay C99
"${CC:-cc}" -std=c99 -pedantic -Wall -Wextra -Werror -fsyntax-only \
    -I"$root/include" "$root/src/cp0_ui_theme.c"
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror \
    -I"$root/include" \
    "$root/src/cp0_ui_theme.c" \
    "$root/tests/test_ui_theme.c" -lm -o "$binary"
"$binary"

"${CC:-cc}" -std=c11 -Wall -Wextra -Werror -pthread \
    -I"$root/include" -I"$root/src" \
    "$root/src/cp0_ui_metrics.c" \
    "$root/src/cp0_ui_osk.c" \
    "$root/src/cp0_app_contract.c" \
    "$root/src/cp0_keyboard_inject_key.c" \
    "$root/src/cp0_keyboard_text.c" \
    "$root/src/cp0_esc_state.c" \
    "$root/src/cp0_keyboard_queue.c" \
    "$root/tests/test_osk_inject.c" -o "$binary"
"$binary"

# Report 054 3.7 (Deck Atlas 0.1, task 1): the map engine of src/map (include/cp0_map*.h; in a build only with
# CONFIG_CP0_LVGL_MAP). Web Mercator, the scale bar and the display scale; PNG / JPEG decode, the 2x / 1.5x scalers
# against their reference, the RAM tile cache (again under ThreadSanitizer for its threads, and once without sanitizers
# to compare VmRSS with the budget); the MBTiles / PMTiles readers on generated and reference fixtures
# (tests/fixtures/map), truncated and mutated files, "archive missing"; the store and its imports (folders converted
# into one MBTiles, a resumed conversion); MBTiles on a system without SQLite. ASan + UBSan when the compiler has them
# (mt_san above). The readers load libsqlite3.so.0 at run time (apt: libsqlite3-0): without it the archive and store
# tests SKIP, unless CI=1 or REQUIRE_SQLITE=1.
# Task 2: the widget's pure core (view, tiles in load order, the controls' layout and hit test at the target canvases,
# track simplification, labels) and its tile-load thread (order, cancellation, the store fetch; under ThreadSanitizer
# too). The LVGL widget itself (cp0_map_widget.c) is drawn by the render harness's map scenes
# (projects/APPLaunch/tests/render/scenes/map_widget.scene, p320_map.scene, pda_map.scene).
# Task 3: online sources. test_map_source (no network at all): HTTPS-only and OSMF-host rules, URL filling, the
# User-Agent rule, shipped records and the record rules, keys (0600, never listed), switches, area download refused,
# HTTP header parsing and freshness, the cap rule. test_map_vcache (SQLite): batched commits, LRU eviction across the
# viewing caches, cap shrink, imported archives never touched, one writer per file, a writer killed mid-commit, cache
# full (again under ThreadSanitizer, without its fork parts). test_map_fetch: the fetch pool against
# tests/fake_tile_server.py on 127.0.0.1 (Python stdlib, plain http: the local-host exception; no real server is ever
# contacted): User-Agent, parallel caps, the view only, cancel, de-duplication, caching and revalidation, stale tiles
# offline, back-off, the three guards, keys never logged, redirects, libcurl missing (again under ThreadSanitizer).
# It needs python3 and libcurl.so.4 (apt: libcurl4t64): without them it SKIPs, unless CI=1 or REQUIRE_CURL=1.
map_srcs=""
for map_src in "$root"/src/map/*.c; do
    case $map_src in */cp0_map_widget.c) ;; *) map_srcs="$map_srcs $map_src" ;; esac
done
map_build() { # map_build TEST [FLAGS...]: tests/TEST.c with the map engine (without the LVGL widget) into $binary
    map_test=$1
    shift
    "${CC:-cc}" -std=c11 -g -O2 -Wall -Wextra -Werror -pthread "$@" \
        -I"$root/include" -I"$root/src/map" \
        -DMAP_FIXTURES="\"$root/tests/fixtures/map\"" \
        -DMAP_FAKE_SERVER="\"$root/tests/fake_tile_server.py\"" \
        $map_srcs \
        "$root/src/cp0_app_contract.c" \
        "$root/src/cp0_ui_metrics.c" \
        "$root/tests/$map_test.c" -ldl -lm -o "$binary"
}
map_build test_map_view $mt_san
"$binary"
map_build test_map_geo $mt_san
"$binary"
map_build test_map_tile $mt_san
"$binary"
map_build test_map_tile -DMAP_TILE_RSS=1
"$binary"
map_build test_map_tile -fsanitize=thread
"$binary"
printf '#include <dlfcn.h>\nint main(void) { return dlopen("libsqlite3.so.0", RTLD_NOW) ? 0 : 1; }\n' |
    "${CC:-cc}" -x c - -ldl -o "$binary"
if "$binary" || [ "${CI:-}" = 1 ] || [ "${REQUIRE_SQLITE:-}" = 1 ]; then
    map_build test_map_archive $mt_san
    "$binary"
    map_build test_map_store $mt_san
    "$binary"
    map_build test_map_loader $mt_san
    "$binary"
    map_build test_map_loader -fsanitize=thread
    "$binary"
    map_build test_map_vcache $mt_san
    "$binary"
    map_build test_map_vcache -fsanitize=thread
    "$binary"
    printf '#include <dlfcn.h>\nint main(void) { return dlopen("libcurl.so.4", RTLD_NOW) ? 0 : 1; }\n' |
        "${CC:-cc}" -x c - -ldl -o "$binary"
    if { "$binary" && command -v python3 >/dev/null 2>&1; } || [ "${CI:-}" = 1 ] || [ "${REQUIRE_CURL:-}" = 1 ]; then
        map_build test_map_fetch $mt_san
        "$binary"
        map_build test_map_fetch -fsanitize=thread
        "$binary"
    else
        echo "SKIP test_map_fetch (libcurl.so.4 or python3 missing: sudo apt install libcurl4t64 python3)"
    fi
else
    echo "SKIP test_map_archive, test_map_store, test_map_vcache, test_map_fetch (libsqlite3.so.0 missing: sudo apt install libsqlite3-0)"
fi
map_build test_map_nosqlite $mt_san
"$binary"
map_build test_map_source $mt_san
"$binary"
