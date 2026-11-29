/* SPDX-License-Identifier: MIT
 *
 * Render harness: shared declarations of the harness-only pieces (fake devices, fake clock,
 * service fixtures). Nothing here is linked into the launcher.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Paths the display manager opens (APPLAUNCH_FB / APPLAUNCH_TOUCH_DEV point at them). */
#define HARNESS_FB_PATH "/harness/fb"
#define HARNESS_TOUCH_PATH "/harness/touch"

/* ---- fake framebuffer + touch device (harness_fb.c) ----
 * cp0_lvgl_dpi_scaled.c is compiled unchanged; its references to open/ioctl/mmap are renamed to
 * harness_fb_open/ioctl/mmap with objcopy, so it maps this memory instead of /dev/fbN. */
void harness_fb_configure(int pw, int ph, int bpp);
/* Physical size the fake driver reports in var.width / var.height (mm, buffer orientation; 0 = unknown). */
void harness_fb_set_mm(int mm_w, int mm_h);
uint8_t *harness_fb_memory(size_t *size, int *stride);
/* Raw touch report in buffer axes (APPLAUNCH_TOUCH_ORIENT=buffer, range 0..pw-1 / 0..ph-1). */
void harness_touch_report(int pressed, int raw_x, int raw_y);

int harness_fb_open(const char *path, int flags, ...);
int harness_fb_ioctl(int fd, unsigned long request, ...);
void *harness_fb_mmap(void *addr, size_t length, int prot, int flags, int fd, long offset);

/* ---- fake keyboard backend (harness_keyboard.c): replaces the libinput/xkb reader thread ---- */
void harness_keyboard_init(void);
int harness_keyboard_inject_text(uint32_t key_code, int key_state, const char *utf8);

/* ---- fake wall clock (harness_services.cpp) ---- */
void harness_set_wall_clock(int64_t epoch_seconds);
int64_t harness_wall_clock(void);

#ifdef __cplusplus
}
#endif

#ifdef __cplusplus
#include <atomic>
#include <functional>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace harness {

/* A network the fake Wi-Fi scan finds (task 014 P3b scenes). No real network names or passwords. */
struct FixtureNetwork {
    std::string ssid;
    int signal;           /* 0..100 */
    std::string security; /* "" = open */
    bool saved;
};

/* A Bluetooth device the fake BlueZ knows (task 014 P3c scenes). Fake names, locally administered addresses. */
struct FixtureBtDevice {
    std::string address;
    std::string name;    /* "" = no name (hidden by Named Only) */
    int rssi;
    bool paired;
    bool connected;
    bool nearby;         /* found by a discovery (paired devices are known anyway) */
    std::string pairing; /* what Pair asks the agent: "" (nothing), "confirm", "pin", "passkey", "display" */
};

/* Fixture state the stubbed services answer from (set by scene commands). */
struct Fixtures {
    std::string resource_root;         /* <repo>/projects/APPLaunch/APPLaunch (= /usr/share/APPLaunch) */
    std::string fixture_root;          /* tests/render/fixtures */
    bool wifi_connected = true;
    int wifi_signal = 70;              /* 0..100 */
    std::string wifi_ssid = "deck-lab";
    std::string wifi_ip = "192.168.1.42";
    bool wifi_radio = true;
    /* Quick controls: the power requests the fake process service received ("Shutdown" / "Reboot", never run; scene
     * command expect_power), and which requests it refuses (scene command quickctl fail wifi|bt|power|none) */
    std::mutex power_mutex;
    std::vector<std::string> power_calls;
    bool qc_wifi_set_fails = false;
    bool qc_bt_set_fails = false;
    bool qc_power_fails = false;
    /* the scan: the connected network (deck-lab, saved), a saved one, open ones, a new secured one, a weak one */
    std::vector<FixtureNetwork> wifi_networks = {
        {"deck-lab", 70, "WPA2", true},     {"Workshop", 84, "WPA2", true}, {"Cafe Libre", 62, "", false},
        {"Neighbour-5G", 55, "WPA2", false}, {"Garage", 12, "WPA2", false},  {"Guest", 33, "", false},
    };
    std::string wifi_password = "harness-pass"; /* a new secured network accepts only this (fake) password */
    std::string wifi_hidden_ssid = "Hidden-Lab"; /* Join Hidden Network finds only this one */
    bool bt_powered = false;
    bool bt_connected = false;         /* the status strip's connected icon (BtConnectedList) */
    std::string bt_alias = "zero7";    /* the adapter's name (BtStatus, BtAlias) */
    bool bt_discovered = false;        /* a discovery ran: BtList shows the nearby devices too */
    /* paired: a keyboard (connected), headphones with a long name, a car kit; nearby: a phone (numeric comparison),
     * a keyboard (passkey shown here, typed there: "btkeytyped" completes it), an old headset (PIN), a tablet (passkey
     * shown there, typed here), two unnamed ones (Named Only hides them), a speaker with a very long name (no prompt) */
    std::vector<FixtureBtDevice> bt_devices = {
        {"02:5A:00:00:00:01", "M4 keyboard", -52, true, true, true, ""},
        {"02:5A:00:00:00:02", "Studio headphones with a rather long name", -61, true, false, true, ""},
        {"02:5A:00:00:00:03", "Car kit", -77, true, false, false, ""},
        {"02:5A:00:00:00:10", "Field phone", -48, false, false, true, "confirm"},
        {"02:5A:00:00:00:11", "Pocket keyboard", -55, false, false, true, "display"},
        {"02:5A:00:00:00:12", "Old headset", -66, false, false, true, "pin"},
        {"02:5A:00:00:00:13", "Tablet", -70, false, false, true, "passkey"},
        {"02:5A:00:00:00:14", "", -81, false, false, true, ""},
        {"02:5A:00:00:00:15", "02-5A-00-00-00-15", -84, false, false, true, ""},
        {"02:5A:00:00:00:16", "Garden speaker with an extremely long Bluetooth name", -73, false, false, true, ""},
    };
    std::string bt_confirm_code = "482913"; /* the phone's numeric comparison */
    std::string bt_display_code = "731904"; /* the passkey shown for the keyboard */
    std::string bt_pin = "0000";            /* the only PIN the old headset takes (fake) */
    std::string bt_passkey = "246810";      /* the passkey the tablet shows (fake) */
    int backlight_max = 255;
    int backlight = 200;
    int volume = 50;                   /* the audio service's VolumeRead / VolumeWrite (Settings > Speaker) */
    unsigned keyboards = 0;            /* physical keyboards present (on-screen keyboard policy) */
    bool config_full = false;          /* "configfull on": SetManyAndSave refuses as the real store does at 64 entries */
    /* Network Time (NtpGet answers 1 when on, 0 off); scene command "ntp on|off"; the Network Time toggle sets it
     * (cp0_timedate_set_ntp, a worker thread) */
    std::atomic<bool> ntp_on{false};
    /* Date & Time > Time zone: the zone in use (cp0_timedate_get_timezone; scene command "tz ZONE", "tz none": it
     * cannot be read), what setting one answers ("tzset ok|fail|denied": 0 and the zone changes, -1, -13 PolicyKit
     * refused), the list (cp0_timedate_list_timezones: fixtures/timezones.txt, a real `timedatectl list-timezones`;
     * "tzlist off": none, as without timedated and zoneinfo files). A zone set becomes the process's TZ when the page
     * reports the change (cp0_timedate_zone_changed), so the clocks follow it. */
    std::mutex tz_mutex;
    std::string timezone = "Etc/UTC";
    int timezone_set_result = 0;
    bool timezone_list = true;
    bool time_settable = false;        /* cp0_timedate_set_time (Date & Time > Set Manually > Save?) succeeds; "timeset ok|fail" */
    std::atomic<int64_t> time_set_epoch{-1}; /* the time it was last set to (LocalTime answers it from then on), -1: none */
    std::string vkb = "(none)"; /* the on-screen keyboard rule launcher_osk last published (input.state vkb=) */
    int hand = -1;              /* what launcher_osk last published as input.state hand= (report 044), -1: nothing */
    /* Settings > Updates (report 047 P1, harness_update.cpp instead of settings_update_platform.cpp; scene command
     * "update ..."): the running build, whether there is a default route and network time, what "curl" gets (a file of
     * projects/APPLaunch/tests/fixtures/update, or pending / ratelimit / error / dns / notjson), and the state file and
     * the cached answer the launcher finds at its start (written into out/<WxH>/runtime/update, emptied first). Off
     * line by default, so no other scene ever checks. */
    std::mutex update_mutex;
    std::string update_version = "0.8.12";
    std::string update_channel = "release";
    std::string update_arch = "arm64";
    bool update_network = false;
    bool update_clock = true;
    std::string update_answer = "releases-real.json";
    std::vector<std::pair<std::string, std::string>> update_seed_state; /* key, value ("now-3600": the scene clock) */
    std::string update_seed_cache;                                       /* a fixture file name, "" none */
    /* P2 (report 047, the download and the root helper): what the download's curl does ("done", "fail", "pending" or a
     * percent: the worker waits), the checksum ("ok", "bad"), the bundle's size the download reports (the arm64 0.8.13
     * asset of releases-0.8.13.json), the helper's status file (its key=value lines in order, "now-N" values allowed;
     * empty: no file), whether its helper runs and is installed, the battery (-1 none) and the free space, the log
     * Show log reads (a fixture file name) */
    std::string update_download = "done";
    std::string update_checksum = "ok";
    long long update_asset_size = 57332103;
    std::string update_digest = "ffd7c4972546fe32fbd480e39054dcd772f53b5cbd30e5fd8990e6700b133202";
    std::vector<std::pair<std::string, std::string>> update_helper;
    bool update_helper_alive = true;
    bool update_helper_installed = true;
    int update_battery = -1;
    bool update_charging = false;
    long long update_space_mb = 4096;
    std::string update_log;
    /* Settings > Updates > System packages (report 047 P3, harness_apt.cpp instead of settings_apt_platform.cpp; scene
     * command "apt ..."): the board whose P0 captures the fake apt-get answers with (tests/fixtures/apt/<board>; "empty",
     * "error", "none", "pending"), the lists' age in days (-1 never), the holds, the automatic-update setting ("" the
     * board's own, "on", "off") and the helper's apt-status lines. */
    std::mutex apt_mutex;
    std::string apt_board = "pending"; /* the scan waits: a scene that does not look at the packages never races it */
    long long apt_lists_days = 1;
    int apt_holds = 0;
    std::string apt_auto;
    std::vector<std::pair<std::string, std::string>> apt_refresh;
    /* P4 (the upgrade): the helper's apt-upgrade-status lines ("apt upgrade KEY VALUE"; its helper alive: "update
     * helper-alive"), under-voltage now, dpkg --audit not empty, the free space for the run (MB), whether the launcher wrote
     * the cancel flag, a slow board (the waiting box's reassurance), and the scan stage the fake holds ("apt hold reading|
     * listing|checking|none": the scan blocks there until the scene moves on or the launcher cancels it). */
    bool apt_slow = false;
    std::string apt_hold;
    std::vector<std::pair<std::string, std::string>> apt_upgrade;
    bool apt_undervoltage = false;
    bool apt_audit = false;
    long long apt_space_mb = 4096;
    bool apt_cancelled = false;
    /* Settings > Apps, the fake Store backend's re-read of a source (--edit-registry, harness_apps.cpp; scene command
     * "appsrefresh"): "ok" (as before: a source that was fine is fine and saved now), "newer" (also: deck-lab/apps then
     * offers Field Notes 0.9.3; the broken field-kit/tools still fails), "mend" (newer, and field-kit/tools answers again),
     * "fail" (every source keeps its cached list: the download failed), "hold" (the call waits until the scene names
     * another mode, which it then follows). */
    std::mutex apps_mutex;
    std::string apps_refresh = "ok";
};

Fixtures &fixtures();
void install_services();
/* Bluetooth scene commands: a BlueZ agent request as the backend sends it (reply logged), and the remote keyboard
 * having typed the passkey shown for it (a pending "display" pairing completes). */
void bt_agent_request(const std::string &method, const std::string &address, const std::string &value);
void bt_key_typed();
/* The fake PTY (task 014 P4b: the terminal pages, cp0_signal_pty_api): no process. What the scene prints is what the
 * terminal reads next ("\n" = CR LF, "\e" = Esc); what the terminal writes is echoed as a cooked tty and a shell would
 * (text, Backspace, Enter = a new prompt, ^C = "^C" and a new prompt, ^D = "exit" and the end; escape sequences, Tab:
 * nothing) and logged with every Open / Resize / Close. pty_exit(): the child has exited (Read reports the end,
 * CheckChild 1). */
void pty_output(const std::string &text);
void pty_set_prompt(const std::string &prompt);
void pty_exit();
std::vector<std::string> pty_log();
void config_set(const std::string &key, const std::string &value);
std::string resolve_resource(const std::string &name);
/* A sudo request of the launcher (cp0_sudo_run_argv_async_ex, harness_stubs.cpp, with `env HARNESS_SUDO prompt`): the
 * responsive prompt opens on the next cycle as cp0_sudo_async shows it (harness_main.cpp, the sudoprompt demo; the
 * scene's sudoprompt busy / wrong / close drive it as well). Cancel / Esc calls `cancelled` (the request ends as
 * cancelled); OK / Enter leaves it authenticating. False when a prompt is already open. LVGL thread. */
bool sudo_prompt_request(std::function<void()> cancelled);

/* ---- worker threads (harness_threads.cpp) ----
 * Every thread the launcher code starts (std::thread, std::async, pthread_create: the link wraps pthread_create) is
 * tracked from its start to its end. wait_workers() returns when none is at work, so what a scene shows never depends
 * on how fast the host scheduled a worker: the apt scan and its plans, the update check, the Apps catalogue read.
 * A worker is not at work while the scene deliberately holds it (apt board pending, an answer "pending", a hold):
 * it says so with BlockedWhile, whose predicate tells whether the scene still holds it right now. A thread that
 * neither ends nor says so within kWorkerGraceMs of real time (a poll loop that lives as long as its page) stops
 * being waited for. Threads started inside an IgnoreNewThreads scope are never waited for (the launch's own
 * background threads, such as the Store mirror's 3 s sleep). Call wait_workers() on the LVGL thread, holding no lock. */
constexpr int kWorkerGraceMs = 2000;
void wait_workers();
class BlockedWhile {
public:
    explicit BlockedWhile(std::function<bool()> still_held);
    ~BlockedWhile();
    BlockedWhile(const BlockedWhile &) = delete;
    BlockedWhile &operator=(const BlockedWhile &) = delete;
};
/* ---- the map widget demo (harness_map.cpp): "mapdemo ..." scene commands over synthetic tiles in dir (out/<WxH>/runtime/
 * maps). False with *err set on a bad command or a failure. */
bool map_demo(const std::vector<std::string> &words, const std::string &dir, std::string *err);
/* The demo's map widget, or nullptr (mapdemo tapctl / doubletap in harness_main.cpp tap it through the touch path). */
void *map_demo_widget(); /* an lv_obj_t * */
/* ---- the shared TextField, its selection and the clipboard service (harness_fields.cpp): "fielddemo", "clipboard ...",
 * "tapchar", "expect_field", "expect_caret", "expect_selection" scene commands. */
void field_demo_open();
struct FieldState {
    std::string text;
    bool editing = false;
    bool selecting = false;     /* the field's own model */
    int caret = 0;              /* the text area's cursor, in characters */
    int sel_start = -1, sel_end = -1; /* what the label draws as selected (characters; -1: no selection) */
    int box_x1 = 0, box_y1 = 0, box_x2 = 0, box_y2 = 0;
    int label_x1 = 0, label_y1 = 0, label_y2 = 0;
    int span_x1 = 0, span_x2 = 0; /* the selected span in screen x */
};
/* touch under a handle (docs/dev/clipboard.md step 2): see harness_fields.cpp's header comment */
void field_dialog_open();
bool underlay(const std::string &kind, const std::string &label, const std::string &role, std::string *err);
bool handle_point(const std::string &label, const std::string &role, const std::string &spot, int *x, int *y, std::string *err);
bool expect_clicks(const std::string &name, int count, std::string *err);
bool handle_report(const std::string &label, const std::string &role, std::string *err);
bool field_state(const std::string &label, FieldState *out, std::string *err);
/* a point just inside the left edge of character `index` of the field's text, on its line (screen coordinates) */
bool field_char_point(const std::string &label, int index, int *x, int *y, std::string *err);
/* the touch bubble and handles of a field (docs/dev/clipboard.md step 2). what: "bubble:TEXT" (the centre of that button),
 * "caret" / "start" / "end" (the centre of that handle's drawn dot), "edge:caret|start|end" (the x of the caret or selection
 * edge it holds). */
bool touch_point(const std::string &label, const std::string &what, int *x, int *y, std::string *err);
/* what: "none" (no bubble), "ITEM|ITEM" (the bubble's buttons, left to right, and its geometry), "handles none|caret|range"
 * (which handles are shown, and their geometry). Geometry: inside the screen, under the header, above the keyboard, off the
 * field, every touch area at least the TARGET token, the range handles apart. */
bool touch_expect(const std::string &label, const std::string &what, const std::string &arg, std::string *err);
bool field_editing(const std::string &label, bool *editing, std::string *err);
bool touch_pressed(const std::string &label, const std::string &text, bool *pressed, std::string *err);
bool clipboard_command(const std::vector<std::string> &words, std::string *err);
void clipboard_reset(); /* stops the fake launcher side and removes its socket */

class IgnoreNewThreads {
public:
    IgnoreNewThreads();
    ~IgnoreNewThreads();
    IgnoreNewThreads(const IgnoreNewThreads &) = delete;
    IgnoreNewThreads &operator=(const IgnoreNewThreads &) = delete;
};

} // namespace harness
#endif
