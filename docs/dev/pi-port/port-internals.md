# Pi port: internals

Moved here from the user guides on 2026-11-30 (release v0.10.12), so that the user pages stay short. File names without a folder are in `projects/APPLaunch/pizero2w/`. The user guide is [the Pi port README](../../../projects/APPLaunch/pizero2w/README.md).

## Build and run-time switches

Since phase x-b of the x86 port (report 028) the same launcher also installs on **PCs** (x86_64, the amd64 bundle; the Panasonic FZ-M1 tablet first): see
[Install on a PC](install-internals.md#install-on-a-pc-amd64-detail). The port is selected at run time with
`APPLAUNCH_DISPLAY=dpi-scaled` and at build time with `APPLAUNCH_HW=pizero2w` (every bundle sets both); without them
the code keeps the behaviour it was inherited with (the SDL simulator uses that). See [`NAMING.md`](../../../NAMING.md) for the product and technical names.

## Names and migration (v0.7.0)

The launcher's own names changed with the rename to CyberdeckZero Launcher. Paths, environment variables and config
locations did not (`/usr/share/APPLaunch`, `APPLAUNCH_*`, `~/.config/cardputerzero`, the Store's folders).

| Item | New name | Replaces |
| --- | --- | --- |
| Binary | `/usr/share/APPLaunch/bin/cyberdeckzero` (`pkill -x cyberdeckzero` works) | the old binary name, kept as a symlink for one release |
| User service (appliance boards) | `cyberdeckzero.service` | `APPLaunch.service` |
| Console unit | `cyberdeckzero-console.service` | `applaunch-console.service` |
| Desktop unit (desktop boards) | `cyberdeckzero-desktop.service` | `applaunch-desktop.service` |
| PolicyKit rule (desktop boards) | renamed to match the desktop unit | `52-applaunch-desktop.rules` |
| Menu entry (desktop boards) | `cyberdeckzero.desktop`, "CyberdeckZero Launcher" | `applaunch.desktop` |
| Release asset | `cyberdeckzero-launcher-<version>-arm64.tar.gz` (the first release after the rename also carries it as `pizero2w-bundle.tar.gz`); PCs: `cyberdeckzero-launcher-<version>-amd64.tar.gz` | `pizero2w-bundle.tar.gz` |

`install.sh` migrates a board installed with the old names: it disables and removes the old user unit (also when
lingering keeps it running), removes the retired unit, rule and menu files, installs the new ones and keeps the old
binary name as a symlink. `uninstall.sh` knows both the old and the new names. Rolling back to v0.6.0:
`systemctl --user disable --now cyberdeckzero.service` before installing v0.6.0.

## What the port adds (detail)

| Area | What it does |
| --- | --- |
| Display | Two LVGL displays share `/dev/fb0`: a **native 640x480** one (home grid, terminal, Calculator) and the legacy **320x170** one drawn 2x into a window at the top (`cp0_lvgl_dpi_scaled.c`, `cp0_display.h`). |
| Home | Touch-friendly app grid with clock, Wi-Fi bars and Bluetooth state (`native_ui.cpp`). A tile's name is one line (v0.9.3): a long name gets a smaller font, down to 80 % of the normal size, then ends in dots; it never runs over the icon. **Move mode** (v0.8.12): hold a tile 3 s (a bar shows the hold) or press Ctrl+O on the selected tile, then the arrows move it, a tap on another place puts it there, Enter drops it and Esc cancels; the order is saved (`home_order` in `config.json`) and **Settings > Launcher > Reset app order** puts the default back. |
| Terminal | CLI, Python and SSH use a full-screen terminal with touch scrolling (`ui_app_st*.cpp`). The grid fills the screen (v0.10.6: columns = width / text cell, rows = height / text cell, 20 x 8 to 255 x 255; covered by unit tests and renders, not yet tried on a board); F6 switches to an 80 x 24 view. The text size is **Settings > Screen > Terminal text size** (v0.10.5): Auto (`APPLAUNCH_TERM_FONT` of `board.conf`, else 20 px, 14 px on a portrait screen under 480 px wide), 14, 17, 20 or 24 px, each with its grid as a grey note; it applies the next time the terminal opens. |
| Calculator | Native touch + keyboard calculator (the only one: the external 320x170 calculator program of the inherited code is gone). |
| Quick controls | A built-in tile (`app_QuickControls`, hide it in Settings > Launcher or with `APPLAUNCH_HIDE_TILES`) opening a page of four big buttons: Shutdown, Reboot, Wi-Fi, Bluetooth. No confirmation: a tap or Enter acts at once. Wi-Fi and Bluetooth switch the radio and show On / Off (dot and word); a board without that adapter shows Not available (adapters found in sysfs, no process started). Shutdown and Reboot are the same `systemctl poweroff -i` / `reboot -i` as Settings > System, run as the launcher's user (logind, no password). Page: `ui_app_quickctl.cpp`, logic `model/quick_controls_model.*`, services `quick_controls_backend.cpp`; board tests: `docs/dev/tests/quick-controls-board-tests.md`. |
| Legacy apps | Fullscreen 320x170 framebuffer apps (the older apps, installed from a source in Settings > Apps) run unmodified, scaled 2x: an `LD_PRELOAD` shim (`vfb/`) gives them a virtual 320x170 framebuffer and a virtual keyboard (`native_vkbd.cpp`, uinput) that carries both the physical keys and the on-screen toolbar. |
| Touch | Toolbar (Esc, arrows, Enter) under the scaled window; Settings (native, full screen) takes taps and drags directly, and games are driven by swipe/tap gestures; **Settings > Touch** chooses the behaviour per app. |
| Screensaver | After the DarkTime timeout the backlight dims to the idle dim level (**Settings > Screen > Idle dim level**, v0.10.5: Default, the board profile's `APPLAUNCH_DIM_PERCENT`, else 10 %; or 5, 10, 20, 30, 50 %; an on/off backlight stays on and has no such row) and a big HH:MM clock with the date is shown; any touch or key wakes it (`native_screensaver.cpp`). |
| SSH indicator | While someone is connected to the board over SSH (an incoming connection to its sshd; `ssh localhost` counts), the status strip shows a terminal glyph (`>_`) in its leftmost place: blue, alternating blue and white once a second while data flows (typing, output, a copy). Nothing without a session; the place stays reserved, so the page headers do not move when one starts. On a board with a battery its percentage hides while the glyph shows. **Settings > System > SSH indicator** Off stops it (On by default); the clock screensaver covers it. Apps show it once rebuilt with a toolkit of v0.8.12 or later (`status.state` `ssh=`, `docs/APP-CONTRACT.md` section 5b). The launcher reads `/proc/net/tcp*` and `/etc/ssh/sshd_config` (ports; `APPLAUNCH_SSH_PORTS=22,2222` in `board.conf` overrides them) as the launcher user: no root, no new permission (`cp0_ssh_watch.h`). |
| Settings | **Speaker, Battery and Screen > Brightness are detected at run time** each time Settings opens (`cp0_capabilities`, report 030): a row shows only when the board has that hardware, see [Sound, battery and brightness per board](#sound-battery-and-brightness-per-board). The hardware profile (`settings_hw_profile.hpp`) still hides Ethernet and the upstream bq27220 battery pages and adds Shutdown (the upstream device's ExtPort, ADB and software-update pages were removed, report 029); Wi-Fi, Bluetooth, Date & Time work without sudo prompts. **Date & Time > Time zone** picks the zone (region, then city; independent of Network Time) through timedated: the clock follows at once, no restart (when PolicyKit refuses, the sudo password prompt asks first). **Battery** (after Bluetooth) shows only on a board with a Linux `power_supply` battery (a PC's ACPI `BAT0`/`BAT1`, a gauge driver's; read when Settings opens): charge, status, time left or to full, power, voltage, health, device, refreshed every 2 s; the status strip then shows the battery's level and percentage left of the Bluetooth icon (green while charging). The Pi boards have none: no row, nothing in the strip. **Settings > Screen** also has **PDA mode** (v0.8.9, where portrait fits; `docs/PDA-PROFILE.md`), **Idle dim level** (v0.10.5, where the backlight has levels; see Screensaver), **Terminal text size** (v0.10.5; see Terminal) and **Screen size** (v0.10.5, on a board with a profile; [Screen size](boards.md#screen-size)). **Settings > Updates** updates the launcher and the apt packages ([Settings > Updates](updates.md#settings--updates)). |
| Responsive shell | One code base for several screens: `cp0_ui_metrics` computes the layout (screen class, density, tokens) from the logical size and the panel size in mm (`APPLAUNCH_PANEL_MM=WxH`, written by `install.sh` for known panels); the home grid, status bar, toolbar and the native Settings (the default on the Pi boards since task 014 P3e; no switch) use it. A fallback on-screen keyboard (`APPLAUNCH_OSK=force|auto|off`) shows only when no physical keyboard is present (a keyboard listed in `APPLAUNCH_KBD_IGNORE` does not count); in a terminal it has an **Alt** key next to Ctrl (one-shot, double tap locks: Alt then Tab is Alt+Tab). Developer notes: `docs/dev/tasks/014-responsive-shell.md`. |
| Apps | **Settings > Apps** installs/removes apps from GitHub sources (`settings_native_apps_page.cpp`). `install.sh` adds the project's apps repo (`OSRdesign/cyberdeck-zero-apps`) once for a user who has no source yet, so **Settings > Apps > Available** lists its apps out of the box; add your own under Sources. Available lists only the apps whose registry `min_size` fits the screen (v0.9.2; a portrait screen is judged turned, installed apps always stay listed), and an app's page shows Screen and Minimum size. Opening the page checks the sources for app updates in the background (v0.10.0; **Auto-check updates** at the end of Sources, On by default). Libraries an app needs that are missing are installed without apt's recommended packages (v0.10.2, the bundled Store fork's one change). See `docs/HOSTING-APPS.md`. |
| App contract | Every app the launcher starts learns its mode (`compat` / `fullscreen`), window, canvas and scale, the panel's size, rotation, density, framebuffer and touch device, the design tokens and the on-screen keyboard rule (environment, `$XDG_RUNTIME_DIR/applaunch/screen.state` and `input.state`); `X-MinSize=WxH` in a `.desktop` hides an app on a smaller screen. See `docs/APP-CONTRACT.md`; test app `tools/dev/app-contract-probe`. |
| Launcher | **Settings > Launcher** shows or hides the built-in tiles, and **Reset app order** (v0.8.12) puts back the default order of the home grid after tiles were moved. The Store has no tile any more (its program still ships, as the back end of Settings > Apps). |
| Keyboard | A standard keyboard is supported (`APPLAUNCH_STD_KEYBOARD=1` disables the inherited matrix keymap); the Bluetooth keyboard re-attaches after sleep. Volume, mute and brightness keys work from any device that has them, a keyboard or not (a tablet's buttons, the ACPI video bus, a headset's buttons: media-key devices, `docs/APP-CONTRACT.md` section 14), on the launcher's pages and inside apps; such a device never counts as a keyboard. Pointer navigation (Settings > System, off by default) turns a mouse or trackpoint into arrows, Enter and the options key; on the HackBerry a quick tap on the pad does not select, press the pad's button (`APPLAUNCH_POINTER_MIN_CLICK_MS`, see `docs/APP-CONTRACT.md` section 10b). |
| Multitasking | Since v0.8.0: up to 4 apps stay open; three fingers held 1 s, a 0.5 s long-press on the status strip, Alt+Tab, Super tapped twice (within 0.45 s) or held 0.6 s open "Open apps", Super tapped once goes home; apps opt in with `X-Background=run\|freeze` (`docs/APP-CONTRACT.md` section 13). On by default on canvases whose short side is 480 or more; see [Multitasking](#multitasking-rules-and-limits). Code: `main/ui/multitask/`. |

## Multitasking: rules and limits

New in v0.8.0 (task 015, `docs/dev/reports/026-multitasking-study.md`). Nothing to install or configure: it comes
with the bundle and is **on by default** when the short side of the launcher's logical canvas is 480 or more (the
deck, the Pi 3A+ DSI at 800x480 or turned to 480x800 by the PDA profile, the Pi 4 B DSI, the Pi 5 with the HyperPixel
or the 7" DSI panel at 800x480, the HackBerry CM5 at 720x720, the FZ-M1 tablet). On smaller canvases (the Pi 3A+ SPI panel at 480x320, 320x170) it is off and the launcher
behaves as before.

- **Open apps:** three fingers held still for 1 s anywhere, a 0.5 s long-press on the clock / status strip, Alt+Tab
  on a keyboard (release Alt to switch), or Super (a tablet's Windows button) tapped twice within 0.45 s or held 0.6 s
  alone; Super tapped once goes to the home grid at once (the second tap then opens the switcher with that app first).
  Super with another key (Super+L, the FZ-M1's rotation lock Super+F14) does none of these; F14 is reserved for a later
  feature. The switcher has a card per open app, Home and Close all; a green dot on a home tile marks an app
  open in the background.
- **Apps** declare `X-Background=run` or `=freeze` in their `.desktop` file (`docs/APP-CONTRACT.md` section 13; the app
  side is `cp0_app_lifecycle` in `ext_components/cp0_lvgl`). An app that declares nothing is paused behind a
  "Close <app>?" sheet (Close / Keep) instead of being kept.
- **Limits it enforces:** 4 resident apps (a 5th launch closes the least recently used frozen one); while apps are
  hidden, MemAvailable under 64 MB closes the least recently used frozen app and under 32 MB a running one too; hidden
  apps get a higher `oom_score_adj` (700 running, 900 frozen). The app's last frame is saved and put back on resume.
- **Turn it off** (or force it on with `=1`, also on a smaller canvas): `APPLAUNCH_MULTITASK=0` (or `false`, `off`,
  `no`) in the launcher's environment. For the user service, a drop-in:

  ```
  mkdir -p ~/.config/systemd/user/cyberdeckzero.service.d
  printf '[Service]\nEnvironment=APPLAUNCH_MULTITASK=0\n' > ~/.config/systemd/user/cyberdeckzero.service.d/multitask.conf
  systemctl --user daemon-reload && systemctl --user restart cyberdeckzero.service
  ```

  On a desktop board, `sudo systemctl edit cyberdeckzero-desktop.service` with the same `[Service]` line. Delete the
  drop-in (and reload, restart) to go back to the default.
- **If an app is stuck:** hold Esc 3 s to close the app in front, or from ssh
  `echo close-all > /run/user/$(id -u)/applaunch/multitask.ctl` closes every app the launcher keeps.
- **Known limits:** the HackBerry CM5's touch reports at most two contacts, so there it is Alt+Tab only (which does
  nothing while an app without `X-Background` is in front), and its first-run hint still says "Hold three fingers".
  The FZ-M1 tablet has the same two-contact limit (clock long-press, the Windows button pressed twice, or Alt+Tab).
  viz1090 does not support multitasking and can hang on three-finger touches (hold Esc 3 s closes it). Net Toolbox
  stays a legacy app.

## Text console

The kernel's framebuffer console (fbcon) is bound to the panel's framebuffer at boot, so the boot lines show there. The
launcher draws on the same framebuffer and only redraws what changes: any console repaint afterwards (a VT switch,
kernel messages, a long `apt install`) would draw the old boot lines over it. `cyberdeckzero-console.service` (appliance
boards) runs `/usr/share/APPLaunch/bin/cyberdeckzero-console unbind` once `multi-user.target` is reached: it finds the
vtconsole named "frame buffer device" and sets its `bind` to 0 (nothing to do without one). The boot lines still show
during the boot; the unit is part of the boot transaction and the launcher's user service starts only once systemd
reports the system running, so after it. At shutdown the unit binds the console again (the shutdown lines show as
before). `cyberdeckzero-console status` prints the state; `sudo /usr/share/APPLaunch/bin/cyberdeckzero-console bind` gives the
panel back to the console by hand.

## Sound, battery and brightness per board

Since report 030 (phase c-1) the launcher finds out what the board has each time Settings opens
(`ext_components/cp0_lvgl/include/cp0_capabilities.h`); no build switch and no board name decides these rows:

- **Battery**: a Linux `power_supply` battery (as since v0.8.3): the Battery row and the status strip's level.
- **Screen > Brightness**: the backlight of the profile (`APPLAUNCH_BACKLIGHT`), else the one detected (see
  [Boards](boards.md#boards-detection-and-profiles)): levels give the slider, `max_brightness` 1 gives On / Off 10 s, none gives no row.
- **Speaker** (after Screen, a volume slider, 100 % to 0 %): a sound card of the board's own that is not HDMI, with a
  playback volume control (Master, Speaker, PCM or Headphone, through `amixer`), or else a sound server's sink
  (PulseAudio or PipeWire through `pactl`; a Bluetooth speaker counts, `auto_null` and HDMI sinks do not). The volume
  goes through `pactl` when a server answers, else through the card's control (`amixer -M`, the user in the `audio`
  group: install.sh adds it when the board has such a card). A board with HDMI audio only has no Speaker row.
- The **volume and brightness keys** do nothing and show nothing on a board without that hardware.
- The launcher's own interface sounds (start-up, home, lock screen) stay off on our boards; the Speaker slider plays a
  short sound after each change so the new volume can be heard.

What each board gets (from the boards' measured facts, the fake trees of `projects/APPLaunch/tests/test_settings_capabilities.cpp`):

| Board | Battery | Brightness | Speaker |
| --- | --- | --- | --- |
| Deck (Zero 2 W, Waveshare 2.8" DPI) | no row | levels (PWM `backlight`, as before) | no row (no audio output) |
| Pi 3A+ Luckfox SPI | no row | On / Off (`gpio:` profile, as before) | a row when the 3.5 mm jack's card (`bcm2835 Headphones`, PCM) is there; HDMI alone: no row |
| Pi 3A+ Waveshare DSI | no row | levels (`sysfs:` profile, as before) | as the Luckfox |
| Zero 2 W + Waveshare 3.5" (F) (`pi3a-luckfox35`) | no row | levels (`sysfs:` profile, `backlight_pwm` 0..15, set up by install.sh, [Boards](boards.md#boards-detection-and-profiles)); On / Off without it | no row (no audio output) |
| Orange Pi Zero 2W + Waveshare 3.5" (F) (`pi3a-luckfox35`, `--spi-panel`) | no row | On / Off (`gpio:` profile); levels with `--soft-pwm-backlight` (`sysfs:` profile, `backlight_pwm` 0..9, owner: smooth) | not checked |
| Pi 5 + HyperPixel 4 | no row | **On / Off** (detected: `gpio-backlight`, max 1; it offered 10 levels that all wrote 1 before); levels after `install.sh --pwm-backlight` ([Boards](boards.md#boards-detection-and-profiles)) | no row (vc4-hdmi only, no `pactl`) |
| Pi 5 + 7" DSI Touch Display (`pi5-dsi7`) | no row | levels (`sysfs:` profile, regulator `10-0045`, max 255; checked on the board) | no row (vc4-hdmi only) |
| HackBerry CM5 | no row | **no row** (no backlight device; the row did nothing before) | a row while the case speaker is connected over Bluetooth (its sink); otherwise none |
| FZ-M1 tablet | Battery row | levels (`intel_backlight`, 937) | **Speaker row** (HDA Intel PCH, Master; with or without a sound server) |

## Settings and environment

`cyberdeckzero.service` environment: `APPLAUNCH_DISPLAY=dpi-scaled`, `APPLAUNCH_ROTATE=0`,
`LV_LINUX_KEYBOARD_DEVICE=/dev/input/bt-keyboard`, `APPLAUNCH_TOUCH_SWAP_XY/INVERT_X/INVERT_Y` (touch panel
orientation measured on this deck), `APPLAUNCH_STD_KEYBOARD=1`, optional `APPLAUNCH_FN_KEY=<evdev code>`,
optional `APPLAUNCH_TERM_FONT=<px>` (terminal font, default 20, 14 on a portrait screen under 480 px wide; Settings > Screen > Terminal text size, when not Auto, wins over it), optional `APPLAUNCH_MULTITASK=0|1`
([Multitasking](#multitasking-rules-and-limits); not set = on where the short side of the canvas is 480 or more).

User settings live in `~/.config/cardputerzero/config.json` (DarkTime screensaver timeout, brightness, volume,
per-app touch choice `touch_<app>`, app switches such as `app_Python`: 0 hides the Python tile; the home grid's
`app_order` and, after a move, `home_order`; `pda_mode`, `ssh_indicator`, `apps_auto_check`, `idle_dim_percent`,
`terminal_font_px`, `screen_diag` and `screen_mm`).

Test hooks of the detection (the render harness and the unit tests use them; leave them unset on a board):
`APPLAUNCH_BACKLIGHT_ROOT` (default `/sys/class/backlight`), `APPLAUNCH_ASOUND_ROOT` (default `/proc/asound`),
`APPLAUNCH_POWER_SUPPLY_ROOT` (default `/sys/class/power_supply`), `APPLAUNCH_AMIXER` and `APPLAUNCH_PACTL` (the
programs, default `amixer` and `pactl`), `APPLAUNCH_BLUETOOTHCTL` and `APPLAUNCH_BTMGMT` (the programs of the Bluetooth
audio facts) and `APPLAUNCH_PROC_ROOT` (the process scan for `pipewire` and `bluealsa`, default `/proc`).

## Known limits (detail)

- Legacy apps contain their own copy of the inherited matrix keymap, so punctuation typed inside them may
  differ; the launcher's own pages are not affected.
- The Pi Zero 2 W has no audio output: apps log `aplay: audio open error`; add a USB or I2S sound card for sound (a card
  with a playback volume control then brings the Speaker row, see
  [Sound, battery and brightness per board](#sound-battery-and-brightness-per-board)).
- The Pi boards have no battery gauge or hardware RTC; the clock comes from Network Time. A board with a Linux
  `power_supply` battery (a PC) shows it in the status strip and Settings > Battery; the low-battery warning and
  shutdown still follow the upstream bq27220 gauge service only.
- Entries hidden by the hardware profile (Ethernet, the bq27220 pages) are kept in the source and compiled out
  (`#if`), not deleted; Speaker, Battery and Brightness are not switched there but detected (above).

## Files in this folder

| File | Purpose |
| --- | --- |
| `build.sh` / `install.sh` / `uninstall.sh` | Build the bundle (host; `--arch arm64` by default, `--arch amd64` natively for PCs) / install it (Pi or PC) / remove it again. |
| `cyberdeckzero-update` | Settings > Updates' root helper, installed in `/usr/share/APPLaunch/bin` (`apply`, `resume`, `plan`, `options`, `status`, `apt-refresh`, `apt-upgrade`, `apt-repair`; [Settings > Updates](updates.md#settings--updates)). |
| `cyberdeckzero-share` | The network share helper, installed in `/usr/libexec/cyberdeckzero` (`version`, `list`, `add`, `remove`; run by an app through the sudo password prompt, no sudoers rule; [Network shares helper](network-share-helper.md#network-shares-helper)). |
| `default-sources.sh` | Adds the apps repo to Settings > Apps once for a user with no source yet (run by `install.sh` as that user; see "Default app source"). |
| `cyberdeckzero.service` | systemd **user** service: display, touch axes, keyboard device, working directory, optional board profile (`EnvironmentFile=-/etc/applaunch/board.conf`). |
| `cyberdeckzero-console`, `cyberdeckzero-console.service` | The text console helper (installed in `/usr/share/APPLaunch/bin`: `unbind`, `bind`, `status`, `restore-desktop UNIT`) and the appliance boards' boot-time unit that frees the panel from the console ([Text console](#text-console)). |
| `cyberdeckzero-desktop.service`, `cyberdeckzero.desktop`, `52-cyberdeckzero-desktop.rules` | Desktop boards: the system unit that runs the launcher in place of the desktop, the applications menu entry, and the PolicyKit rule that lets the launcher's user start and stop that unit; install.sh fills in the user and the display manager ([Desktop boards](install-internals.md#desktop-boards-detail)). |
| `config.txt.snippet` | Panel part of `config.txt` the port was tested with. |
| `waveshare-pwm-backlight.dts` | Replaces the on/off GPIO18 backlight by a PWM one (Settings > Screen > Brightness). |
| `hyperpixel4-pwm-backlight.dts` | Pi 5 + HyperPixel 4, only with `install.sh --pwm-backlight`: its on/off GPIO19 backlight becomes a PWM one with levels (RP1 PWM0). |
| `panels/waveshare35f/` | `install.sh --spi-panel waveshare35f` (Orange Pi Zero 2W, Armbian) and `--spi-panel luckfox35` (a Raspberry Pi: only the init file): the panel's init file, its two overlays, the DKMS sources of `drm-mipi-dbi-chunk` and `pwm-gpio`; their origin and licences in its README ([Orange Pi Zero 2W: the 3.5" SPI panel](boards.md#orange-pi-zero-2w-the-35-spi-panel)). Copied to `payload/panels/` by `build.sh`; LF line ends (`.gitattributes`). |
| `90-backlight-unblank.rules` | The PWM backlight starts powered down: unblank it when it appears. |
| `91-applaunch-vkbd.rules` | `uinput` permission and the `/dev/input/applaunch-vkbd` name used for legacy apps. |
| `93-applaunch-rfkill.rules` | `/dev/rfkill` writable by the `netdev` group, so Settings > Bluetooth can run `rfkill unblock bluetooth` as the launcher user. |
| `50-networkmanager-netdev.rules`, `51-launcher-time-power.rules` | PolicyKit: Wi-Fi scan/connect, Network Time / clock, reboot / shutdown from a background session. |
| `launcher-ntp-default.service` | Network Time is on at every boot (a manually set time lasts for the session). |
| `ctl/` | `cyberdeckzero-ctl`, the `launcher.sock` command-line client (`docs/APP-CONTRACT.md` section 14), built by `build.sh`. |
| `vfb/` | Framebuffer shim (`libapplaunch_vfb.so`) and a test app (`fbtest.c`). |
| `tests/` | `test-install-board.sh`: board and desktop detection, profile, desktop unit and uninstall-plan tests on the PC against `fixtures/` (fake `/proc` and `/sys` trees of each board, desktop markers added by the test), `cyberdeckzero-console` against a fake `/sys/class/vtconsole` and a fake `systemctl` (the shutdown guard), and the default app source (`default-sources.sh` with a temp state folder and a fake Store backend). `test-update-helper.sh`: Settings > Updates' root helper `cyberdeckzero-update` and what `install.sh` gives it (`/etc/applaunch/install.conf`, `--plan`) in a fake root (`UPDATE_ROOT`, stand-ins for `systemctl`, `runuser`, `systemd-inhibit`, ...): options replayed or inferred, backup, plan refusals, health check, rollback, the desktop unit's restart, resume after an interruption, uninstall. `test-share-helper.sh`: the network share helper in a fake root (`CDZ_SHARE_SYSROOT`, stand-ins for `mount`, `umount`, `mountpoint`, `systemctl`, `systemd-escape`, `id`): every verb, every allow-list rejection, the calling-user and credentials-file checks, every error word, remove, foreign units, and that stdin is never read and no password leaks. **None of them is part of `tools/dev/check-all.sh`.** Run them as a normal user with `sh projects/APPLaunch/pizero2w/tests/test-install-board.sh` `sh projects/APPLaunch/pizero2w/tests/test-update-helper.sh` and `sh projects/APPLaunch/pizero2w/tests/test-share-helper.sh`, from an LF copy of the **whole repository** (the fixtures' line ends: a Windows checkout with `core.autocrlf=true` has CRLF fixtures, so use WSL on a copy with the CRs stripped; `test-update-helper.sh` also reads `projects/APPLaunch/tests/fixtures/apt/deck-p4`, which a copy of this folder alone does not have). A run on 2026-11-12 (main at v0.10.1, WSL, CRs stripped) passed 501 of 502 checks of `test-install-board.sh` (the failing one: "amd64 config: the device config without the NEON lines") and 159 of 159 of `test-update-helper.sh`; the v0.10.11 release notes report the installer suites passing with 978 and 174 checks. See [`tools/dev/README.md`](../../../tools/dev/README.md) for what `check-all.sh` runs. |
