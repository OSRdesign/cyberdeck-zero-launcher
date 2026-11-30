# Pi port: install, desktop boards and uninstall in detail

Moved here from the user guides on 2026-11-30 (release v0.10.12), so that the user pages stay short. File names without a folder are in `projects/APPLaunch/pizero2w/`. The user guide is [the Pi port README](../../../projects/APPLaunch/pizero2w/README.md).

## Install on a Pi: what install.sh does

1. **Prepare the Pi**: Raspberry Pi OS Lite 64-bit (Debian 13), Wi-Fi configured, SSH enabled.
   Add the panel configuration from `config.txt.snippet` to `/boot/firmware/config.txt` and reboot
   (`/dev/fb0` must be 640x480 at 32 bpp). Pair the Bluetooth keyboard with `bluetoothctl`.
2. **Get the bundle**: download `cyberdeckzero-launcher-<version>-arm64.tar.gz` from the releases, or build it on a
   Linux x86_64 host or WSL: `projects/APPLaunch/pizero2w/build.sh [--with-store]`
   (needs `gcc-aarch64-linux-gnu g++-aarch64-linux-gnu pkg-config libffi-dev libfreetype6-dev python3-venv`).
3. **Copy and install**: copy the bundle tarball to the Pi, unpack it, then
   `cd bundle && sudo ./install.sh --keyboard-name "<name from bluetoothctl devices>"`.
   Reboot if the script says so (PWM backlight, console cursor).

`install.sh` is idempotent. It installs the launcher and assets under `/usr/share/APPLaunch`, the udev
and PolicyKit rules, the user service (with lingering, so it starts at boot), the boot-time Network Time
service, masks the text console on tty1, frees the panel from the kernel text console once the boot is done
(`cyberdeckzero-console.service`, see [Text console](port-internals.md#text-console)) and adds the PWM backlight overlay (original files are
kept as `*.bak-applaunch`). It also installs the anchor package `cyberdeckzero-runtime` ([Settings > Updates](updates.md#settings--updates)) and the
network share helper with `cifs-utils` ([Network shares helper](network-share-helper.md#network-shares-helper)). On a board that boots to a desktop it installs the desktop variant instead (see
[Desktop boards](#desktop-boards-detail)). The end of the install names the session and why (`session: appliance (...)` or
`session: desktop (...)`). **If you install or remove a desktop later, run `install.sh` again**: it switches between
the two variants ([Switching between appliance and desktop](#switching-between-appliance-and-desktop)). To take it all
off again, see [Uninstall](#uninstall-detail).

**Removable drives.** Every variant (appliance, desktop, PC) also writes the PolicyKit rule
`/etc/polkit-1/rules.d/53-cyberdeckzero-udisks.rules` for the install user (`--user`) and only that user: it lets them
mount removable media through udisks (`udisksctl mount -b /dev/sda1`: the actions `org.freedesktop.udisks2.filesystem-mount`
and `-mount-other-seat`) without a password. The launcher runs as a user service in a background login session, and
PolicyKit's "active session" rule does not cover that, so without the file udisks answers "Not authorized". A user can
always unmount what they mounted. Fixed disks (`filesystem-mount-system`), encryption, formatting and the rest are not
touched. The file is rewritten at each run and removed by `uninstall.sh`; `install.sh --dry-run` lists it and `--plan`
prints `udisks_rule=`. It does not install `udisks2` itself (on a Lite image: `sudo apt install udisks2`).

It refuses to run (and changes nothing) on a system with glibc older than 2.38: the launcher and the apps are built
for Debian 13 trixie. It also refuses a bundle of the other architecture (it reads the launcher's ELF header: arm64 on
a Pi, amd64 on a PC). `sudo ./install.sh --dry-run` prints the detected board and what would be done.

### Install options

`sudo ./install.sh [options]`; `-h` prints the option list. Without options `install.sh` detects the board and
chooses the session itself.

| Option | Effect | Explained in |
| --- | --- | --- |
| `--keyboard-name NAME` | The Bluetooth keyboard's name as `bluetoothctl devices` shows it (default `M4 Keyboard`). | [Install on a Pi](#install-on-a-pi-what-installsh-does) |
| `--user NAME` | The user that runs the launcher (default: the user who ran `sudo`). | [Install on a Pi](#install-on-a-pi-what-installsh-does) |
| `--no-boot-config` | Do not touch `config.txt` and `cmdline.txt` (no PWM backlight). Also wins over `--pwm-backlight`. | [Reverting the PWM backlight](#reverting-the-pwm-backlight) |
| `--pwm-backlight` | Pi 5 + HyperPixel 4 only: turn its on/off backlight into a PWM one with levels (a `config.txt` line, a reboot). Never done without this option. | [Boards](boards.md#boards-detection-and-profiles), "Pi 5 + HyperPixel 4: brightness levels" |
| `--board NAME` | Use this profile instead of detecting the board: `zero2w`, `pi3a-luckfox35`, `pi3a-wsdsi43`, `pi3a-wsdsi43-portrait` (never detected), `pi4b-dsi`, `pi5-hyperpixel4`, `pi5-dsi7`, `hackberry-cm5`, `generic`; `--board zero2w` writes no profile. `--board generic` is for a screen that has no profile (untested hardware): the profile is written from what is detected. | [My screen is not listed](boards.md#my-screen-is-not-listed) |
| `--screen-size INCHES` | The screen's **diagonal in inches** (1.5 to 15, a decimal such as `2.8`, `3.5`, `4.3`, `5`, `7`). Sets `APPLAUNCH_PANEL_MM` in the profile (the layout's density) from the diagonal and the profile's resolution, and nothing else (board, framebuffer, rotation, touch stay the profile's); for 5 on the DSI panels' backlight regulator also the idle dim level 20 that `pi4b-dsi` has. Use it when the profile's size is wrong (the DSI panels look the same to software) or with `--board generic`. Accepted on every profile that has a screen; the deck (`zero2w`, no profile) refuses it. | [Screen size](boards.md#screen-size) |
| `--panel-mm WxH` | The panel's visible area in mm, exactly (20 to 500 each); wins over `--screen-size`. | [Screen size](boards.md#screen-size) |
| `--board-only` | Only detect the board and write or update `/etc/applaunch/board.conf` (and the backlight rule), then stop. | [Boards](boards.md#boards-detection-and-profiles) |
| `--dry-run` | Print the detected board, the session and what would be done; change nothing. | [Install on a Pi](#install-on-a-pi-what-installsh-does) |
| `--plan` | The dry run as `key=value` lines for a program (Settings > Updates' helper). | [Settings > Updates](updates.md#settings--updates) |
| `--force` | Continue on an unknown board (no profile is written); replace a hand-edited `board.conf` (the old one is kept as `board.conf.bak`). | [Boards](boards.md#boards-detection-and-profiles) |
| `--no-default-source` | Do not add the apps repo to Settings > Apps for a user who has no source yet. | "Default app source", below |
| `--spi-panel luckfox35` | A **Raspberry Pi** (a Pi 5, a Zero 2 W, a Pi 3A+, ...; `waveshare35f` is the same panel family and also accepted there): set up the Luckfox 3.5" RPi LCD (CTP) / Waveshare 3.5" RPi LCD (F) (ST7796S + GT911) in `/boot/firmware/config.txt` (a block between marker lines in `[all]`, the init file in `/lib/firmware`; PWM backlight on a Zero 2 W and a Pi 5, channel 2 there), write the `pi3a-luckfox35` profile, ask for a reboot. **Edits `config.txt` also on a desktop board** (the option is explicit); `uninstall.sh` undoes it. Refused without `/boot/firmware/config.txt`, with `--board-only`, `--no-boot-config` or `--soft-pwm-backlight`. | [Raspberry Pi: the 3.5" SPI panel](boards.md#raspberry-pi-the-35-spi-panel) |
| `--spi-panel waveshare35f` | Armbian on an Allwinner H616 / H618 board (Orange Pi Zero 2W): set up the Waveshare 3.5" RPi LCD (F) on the 40-pin header (its init file, the driver module, a DKMS build of `drm_mipi_dbi` for the SoC's DMA limit, the overlay in `/boot/armbianEnv.txt`) and write the `pi3a-luckfox35` profile; then reboot. Refused elsewhere; not with `--board-only` or `--no-boot-config`. | [Orange Pi Zero 2W: the 3.5" SPI panel](boards.md#orange-pi-zero-2w-the-35-spi-panel) |
| `--soft-pwm-backlight` | With `--spi-panel waveshare35f` (Armbian; refused on a Raspberry Pi): 10 brightness levels by software PWM on header pin 12 (DKMS module `pwm-gpio`) instead of the on/off backlight. | [Orange Pi Zero 2W: the 3.5" SPI panel](boards.md#orange-pi-zero-2w-the-35-spi-panel) |
| `--network-manager` | Debian / Ubuntu with netplan and no NetworkManager renderer yet (Armbian, Ubuntu server): install `network-manager` and `polkitd`, hand the network to NetworkManager at the next boot (Settings > Wi-Fi); then reboot. | [NetworkManager by install.sh](#networkmanager-by-installsh---network-manager) |
| `--yes` | With `--network-manager`: go ahead when the default route is over Wi-Fi (an ssh session over it drops at the reboot). Without it a terminal is asked, a run without one is refused. | [NetworkManager by install.sh](#networkmanager-by-installsh---network-manager) |
| `-h`, `--help` | Print the option list. | |

Each install records its keyboard name, `--board`, `--screen-size`, `--panel-mm`, `--no-boot-config`, `--pwm-backlight` and `--no-default-source` in
`/etc/applaunch/install.conf` (`screen_size=` and `panel_mm=` are empty when none was given); Settings > Updates installs a newer release by running `install.sh` again with them.
The other options (`--user`, `--board-only`, `--dry-run`, `--plan`, `--force`, `--network-manager`, `--yes`) are not recorded.
`--spi-panel` records `board=pi3a-luckfox35` (so updates keep the profile) and, for information only, `spi_panel=` and
`soft_pwm_backlight=`, which later runs keep (on a Raspberry Pi also `spi_fw_added=1`, which tells `uninstall.sh` that `install.sh`
put `/lib/firmware/st7796s.bin` there; on Armbian `spi_armbian_files=`, `spi_armbian_dkms=` and `spi_armbian_env=`, what `install.sh` made, for the same purpose, see [Orange Pi Zero 2W: the 3.5" SPI panel](boards.md#orange-pi-zero-2w-the-35-spi-panel)); the panel's set-up is done once and is never run again by Settings > Updates.

**Default app source.** `install.sh` runs `default-sources.sh` as the launcher user (the user's own file, no root, no
password). When that user has no app source yet (no `~/.local/share/cardputerzero-appstore/registries.json`, or one
with only the Store's built-in CardputerZero Hub), it adds `OSRdesign/cyberdeck-zero-apps` in the Store's own format
and syncs it once, so Settings > Apps > Available lists its apps after the install. A list with sources of the user's
own is never changed. The decision is taken once per user (marker file `applaunch-default-source` in that folder):
a source you remove or switch off in Settings > Apps > Sources stays removed after the next `install.sh`. Offline
during the install, the source is added but not synced: the next opening of Settings > Apps with a network fetches it
(its check for updates, `docs/HOSTING-APPS.md`), or Settings > Apps > Sources > Sync my sources (key `S`) at once. `--no-default-source` skips all of this. By hand, as the user (never with sudo):
`sh default-sources.sh --dry-run` shows what it would do, `sh default-sources.sh` does it.

## Install on a PC (amd64): detail

Phase x-b of the x86 port (report 028, decisions X1-X15 of 2026-10-21): the same launcher, fbdev and LVGL with no
display server, on an x86_64 PC with a built-in touch panel. Reference machine: the Panasonic FZ-M1 mk2 tablet
(`pc-fzm1-2`, Armbian on Ubuntu 26.04). On amd64, Settings > Apps reads `registry-amd64.json` of the apps repo (the
arm64 boards keep `registry.json`), and the two CardputerZero hubs are not added to the source list (their packages
are arm64 only). A source given as a full registry address is used as typed.

**Requirements.**
- glibc 2.38 or newer: Debian 13, Ubuntu 24.04 or 26.04, Armbian on them (not Debian 12 or Ubuntu 22.04). Any x86-64
  CPU (no AVX needed). systemd, logind, polkit, udev.
- The DRM driver's framebuffer `/dev/fb0` (`CONFIG_DRM_FBDEV_EMULATION`, `CONFIG_FB_DEVICE`; i915 has it), a touch
  panel that reports as a direct touch device, a keyboard (USB or Bluetooth; the on-screen keyboard is the fallback).
- **polkit and BlueZ**: install.sh installs `polkitd` (logind and timedated ask polkit before Settings > Reboot, Shut
  down or a clock change from the launcher's user service: without it they refuse, and the rules cannot apply) and
  `bluez` (Settings > Bluetooth), starts `bluetooth.service`, adds the user to the `bluetooth` group, and checks that
  polkit answers (a WARNING names what will not work otherwise). The power and clock rule allows the `sudo` group.
- **Power key (Panasonic FZ-M1 only: DMI `FZM1-2*` / `FZ-M1*`; no other PC, no Pi).** Armbian's logind default powers
  the tablet off on a short press of the power key. install.sh writes
  `/etc/systemd/logind.conf.d/50-cyberdeckzero-powerkey.conf` (`[Login]`, `HandlePowerKey=suspend`,
  `HandlePowerKeyLongPress=poweroff`: a short press is standby, a long press powers off) and tells logind to re-read its
  settings (`systemctl kill -s HUP systemd-logind`; logind is never restarted, so an ssh or desktop session survives).
  A file of that name that already has these two settings (a hand-made one, whatever its comments) is left as it is
  ("already there"); one with other settings is kept and said so; `--force` replaces it and keeps the old one as
  `50-cyberdeckzero-powerkey.conf.bak`. `install.conf` records `powerkey_dropin=created` when install.sh wrote the file,
  and `uninstall.sh` removes it only then, and only while it still has the settings install.sh wrote; a hand-made or
  edited file stays. `--dry-run` says which of these will happen; `--board-only` writes nothing.
- **NetworkManager** for Settings > Wi-Fi: install it yourself (see below), or let `install.sh --network-manager` do it
  ([NetworkManager by install.sh](#networkmanager-by-installsh---network-manager)). Without that option install.sh does
  not: it takes the network over from netplan / systemd-networkd. The end of the install prints the recipe when `nmcli` is missing.

**NetworkManager on a netplan system** (the FZ-M1's Armbian: systemd-networkd and a netplan Wi-Fi entry). On the
console, not from an ssh session over Wi-Fi (the link drops while it switches, and at the reboot):

```
sudo apt install network-manager
sudo cp -a /etc/netplan /etc/netplan.bak-applaunch
echo 'network: {version: 2, renderer: NetworkManager}' | sudo tee /etc/netplan/90-applaunch-networkmanager.yaml
sudo chmod 600 /etc/netplan/90-applaunch-networkmanager.yaml
sudo netplan apply
sudo reboot
nmcli -t device status          # after the reboot: the Wi-Fi line ends in ":connected", not ":unavailable"
```

**Reboot after `netplan apply`** (measured on the FZ-M1): netplan's own Wi-Fi supplicant,
`netplan-wpa-<interface>.service` (a `wpa_supplicant -c /run/netplan/wpa-<interface>.conf`), keeps running after
the apply although its unit file is gone, and holds the interface. NetworkManager then logs "wpa_supplicant couldn't
grab this interface", the device stays `unavailable` and Settings > Wi-Fi says "Wi-Fi service unavailable". The reboot
ends it; without one, `sudo systemctl stop netplan-wpa-<interface>.service` on the console does too.

The netplan Wi-Fi entries then come up under NetworkManager (`netplan-<interface>-<SSID>`; the last file's `renderer`
wins). A Wi-Fi entry with its own `renderer: networkd` line keeps networkd: change that line too (the backup is in
`/etc/netplan.bak-applaunch`). If the boot then waits about 2 minutes for the network (`systemd-networkd-wait-online`,
nothing left for networkd to bring up): `sudo systemctl disable systemd-networkd-wait-online.service`. Roll back, on
the console, with a reboot as well:
`sudo rm /etc/netplan/90-applaunch-networkmanager.yaml && sudo apt remove network-manager && sudo netplan apply && sudo reboot`
(and `sudo systemctl enable systemd-networkd-wait-online.service` if you disabled it).

**Get the bundle**: `cyberdeckzero-launcher-<version>-amd64.tar.gz` from the releases (from v0.8.1), or build it natively on an x86_64 Linux or WSL box:
`projects/APPLaunch/pizero2w/build.sh --arch amd64 [--with-store]` (or `tools/dev/wsl-build.sh --arch amd64
--with-store`). It needs `gcc g++ pkg-config libinput-dev libxkbcommon-dev libudev-dev libdbus-1-dev libglib2.0-dev
libfreetype-dev`, and `libssl-dev` for the Store (the Settings > Apps engine). The layout is the arm64 bundle's.

**Install**: unpack it on the PC and run `cd bundle && sudo ./install.sh`, as on a Pi. On a PC (x86_64, no device
tree) it writes the `pc` profile (see [Boards](boards.md#boards-detection-and-profiles)), installs `libinput10 libxkbcommon0 libfreetype6 curl polkitd
bluez alsa-utils` when missing and names any other library the launcher lacks, creates the `netdev` group if the
distribution has none, adds the user to the `audio` group when the PC has a sound card of its own (not HDMI; any board
with one gets it, see [Sound, battery and brightness per board](port-internals.md#sound-battery-and-brightness-per-board)), and
installs the user service with lingering, the console unit (it unbinds the kernel's framebuffer console, `vtcon1` on
the FZ-M1, as on the Pi boards) and the udev and PolicyKit rules. **No boot configuration is changed**: GRUB and the
kernel command line stay as they are (the boot lines show, then the launcher). A PC that boots to a desktop (a display
manager) gets the desktop variant, as a Pi does, with the same `pc` profile; a desktop installed later on a PC installed
as an appliance: run `install.sh` again (the FZ-M1 with Armbian's XFCE:
[Desktop on the FZ-M1 tablet](#desktop-on-the-fz-m1-tablet-armbian-xfce)).

**Known limits.** The FZ-M1's touch reports at most two contacts: the three-finger switcher gesture cannot fire there;
use the clock long-press, the Windows button pressed twice (its button cannot be held: it reports press and release at once), or Alt+Tab (the terminal's on-screen keyboard has Alt). Its
volume and brightness buttons are not on a keyboard device; the launcher reads them anyway (media-key devices,
`docs/APP-CONTRACT.md` section 14). The battery (`BAT1`) shows in the
status strip and in Settings > Battery. Settings > Apps reads `registry-amd64.json` of the apps repository (since v0.8.2; every published app has an amd64 package today). The profile still writes `APPLAUNCH_HIDE_TILES=app_Store` (from when the Store tile existed; the Store's hub has arm64
packages only); since v0.9.0 there is no Store tile, so the key names no tile and is ignored.

### NetworkManager by install.sh (`--network-manager`)

On a Debian or Ubuntu system with netplan and no NetworkManager renderer yet (Armbian on an Orange Pi or the FZ-M1, an
Ubuntu server image), `sudo ./install.sh --network-manager` does the netplan steps above itself, at the **end** of the
install (the launcher is in place first):

1. `apt-get install --no-install-recommends network-manager polkitd` (polkitd with the launcher's packages already);
2. `/etc/netplan` copied to `/etc/netplan.bak-applaunch` (once: a later run keeps the first copy);
3. `/etc/netplan/90-applaunch-networkmanager.yaml` = `network: {version: 2, renderer: NetworkManager}`, mode 600;
4. `netplan generate`, **not** `netplan apply`: the network switches at the next boot, so the session that runs the
   install keeps its link until then.

Then it says **reboot needed**. After the reboot the netplan Wi-Fi entries come up under NetworkManager by themselves
(tested on the Orange Pi Zero 2W, 2026-11-21: the Wi-Fi reconnected and Settings > Wi-Fi worked). **An ssh session over
Wi-Fi drops at that reboot**; when the default route goes over a Wi-Fi interface, install.sh asks first on a terminal
(`Go on? [y/N]`, before anything is changed) and refuses a run without a terminal unless `--yes` is given. Over Ethernet
or on the console it does not ask. Refused (nothing changed) without `/etc/debian_version` or without `/etc/netplan` (a
Debian with ifupdown: install it by hand, above); nothing to do when NetworkManager is installed and a netplan file
already names it as renderer. If apt cannot install the packages, the launcher stays installed, netplan is left as it
was and the end of the install prints the console recipe. `--dry-run` lists the steps and the default route's interface.
Not recorded in `install.conf` (Settings > Updates never does it). Check after the reboot: `nmcli -t device status` (the
Wi-Fi line `:connected`). Roll back, on the console: `sudo rm /etc/netplan/90-applaunch-networkmanager.yaml && sudo apt
remove network-manager && sudo netplan apply && sudo reboot` (or put `/etc/netplan.bak-applaunch` back).

## Desktop boards: detail

A board that boots to the Raspberry Pi OS desktop (the HackBerry CM5, the Pi 5: lightdm with labwc), or a PC with a
desktop (the FZ-M1 tablet with XFCE: lightdm with Xorg), keeps its desktop.
`install.sh` sees it (a display manager enabled for boot: `/etc/systemd/system/display-manager.service` naming an
installed unit, with the system booting to `graphical.target`; or one of the desktop processes
`tools/board-probe/probe-board.sh` looks for running now) and installs the desktop variant
(`--dry-run` prints `session: desktop (...)` and the unit it would write):

- no user service, no lingering, `getty@tty1` left as it is, no change to `config.txt` or `cmdline.txt`; the board
  profile, udev and PolicyKit rules, Network Time service and default app source as on the other boards;
- `/etc/systemd/system/cyberdeckzero-desktop.service`, written for the launcher's user and the display manager found
  (`lightdm.service`). It has no `[Install]` section: it cannot be enabled, the launcher never starts at boot;
- `/usr/share/applications/cyberdeckzero.desktop`: "CyberdeckZero Launcher" in the applications menu (Accessories), which
  runs `systemctl --no-block start cyberdeckzero-desktop.service`;
- `/etc/polkit-1/rules.d/52-cyberdeckzero-desktop.rules`: that user, and only that user, may start, stop or restart that
  one unit without a password. Nothing is opened up for lightdm: the unit stops and starts it as root;
- with WirePlumber installed, `~/.config/wireplumber/wireplumber.conf.d/50-cyberdeckzero-bluez-no-seat.conf` for that
  user (`monitor.bluez.seat-monitoring = disabled`): once the launcher has stopped the display manager, WirePlumber 0.5
  would otherwise drop its Bluetooth monitor and a Bluetooth speaker fails to connect ("a2dp-sink profile connect failed:
  Protocol not available"). It applies after the next login or `systemctl --user restart wireplumber`; uninstall.sh
  removes it.

**Start:** applications menu > CyberdeckZero Launcher (or `systemctl start cyberdeckzero-desktop.service` from a shell,
no sudo). The unit has `Conflicts=lightdm.service` and `After=lightdm.service`: systemd stops the desktop first, then
runs, as root, `cyberdeckzero-console unbind` (no console repaint over the launcher) and `chvt 7` (a VT without a login
prompt: the keys typed in the launcher also reach the active VT), then the launcher as the user, with
`APPLAUNCH_DISPLAY=dpi-scaled`, `APPLAUNCH_STD_KEYBOARD=1`, the board profile
(`EnvironmentFile=-/etc/applaunch/board.conf`) and `APPLAUNCH_SESSION=desktop`. `PAMName=login` gives it a login
session, so `/run/user/<uid>` (the launcher's state files) and the user's own services (sound) stay up after the desktop
session has ended.

**Quit:** Settings > System > **Quit to desktop** > Yes. The entry exists only in a launcher started by this unit
(`APPLAUNCH_SESSION=desktop`); never on the deck or the Pi 3A+, whose user service would leave a dark panel. The
launcher ends its main loop, tears down and exits with status 0 (if the teardown takes more than 5 s it exits with 0
anyway). The unit then runs, as root, `cyberdeckzero-console restore-desktop lightdm.service`: the text console is bound
again and lightdm is started (`--no-block`, since that start waits for the unit's own stop to end).

**Any other end gives the desktop back too:** a crash, a kill, or the hold-Esc recovery of a stuck page (exit status
75, which restarts the user service on the appliance boards). `Restart=no`: the unit is never restarted, so there is
no restart loop and never a board without a screen; open the launcher from the menu again.

**The one restart: exit status 76.** A change of Settings > Screen > PDA mode ends the launcher with exit status 76
(the new value is read when it starts). Both units start it again on that status (`RestartForceExitStatus=76`; the
user service also has `Restart=on-failure`); on the desktop unit, `cyberdeckzero-console restore-desktop` sees
`EXIT_STATUS=76` in `ExecStopPost=` and leaves the display manager stopped and the console free, so the desktop does
not come back in between (its start would stop the launcher again through `Conflicts=`). A shutdown under way still
wins: the console is bound and nothing starts.

**Shutdown and reboot** from Settings > System (or anywhere else): the unit is stopped in the poweroff or reboot
transaction itself. `restore-desktop` sees it (`systemctl is-system-running` answers `stopping` as soon as
`shutdown.target` has a start job, which every poweroff, reboot, halt and kexec queues before the units stop; a queued
job for one of those targets counts too) and does not start lightdm: the board powers off or reboots without the
desktop coming back in between.

**Open desktop programs are closed.** Starting the launcher stops the display manager, and with it X (or the
compositor) and the user's desktop session: every open desktop program ends at once, without a prompt, and unsaved
work in it is lost (save first). Programs started with `nohup` or as services keep running. When the launcher gives
the desktop back, the display manager starts a new session (with autologin, the user is logged in again); the programs
open before are not reopened.

**Uninstall:** `./uninstall.sh` (from ssh) stops the unit if it runs (the desktop comes back), removes it, the menu
entry and the PolicyKit rule (see [Uninstall](#uninstall-detail)). The deck profile (`zero2w`) has no desktop variant: on a
deck image with a desktop, `install.sh` stops and changes nothing.

### Switching between appliance and desktop

`install.sh` chooses the variant at every run. Install or remove a desktop (a display manager) later, then run
`sudo ./install.sh` again (this bundle or a newer one); `sudo ./install.sh --dry-run` shows the switch first
(`switch from the appliance variant to the desktop variant` and the files it found). Every install ends with
`session: desktop (<reason>)` or `session: appliance (<reason>)` and the reminder to run it again after a desktop
change.

- **Appliance to desktop** (a display manager is enabled or running now): before the desktop files are written,
  the user service `cyberdeckzero.service` is stopped (if the launcher runs on the panel the install says so first: it
  quits now), disabled and removed, and `cyberdeckzero-console.service` is disabled, stopped (the text console is bound
  again) and removed: the launcher and the display manager never both start at boot, and the desktop unit frees the
  panel itself while the launcher runs. Then the desktop unit, the menu entry and the PolicyKit rule, as above.
  Nothing is started: the desktop comes up at the next boot (or now: `sudo systemctl start lightdm`). Run it from ssh
  or a terminal on the desktop; from the launcher's own Terminal app `install.sh` refuses (stopping the user service
  would end it half way).
- **Desktop to appliance** (no display manager any more: none enabled, its unit removed, or the system booting to
  `multi-user.target`): the desktop unit, the menu entry and the PolicyKit rule are removed, then the appliance
  variant is installed and started as on a fresh board (user service with lingering, console unit, `getty@tty1`
  masked). A launcher started from the menu that still runs is left running (its exit would start the display manager
  again if its unit is still there): the user service then starts at the next boot.
- **Kept** either way: `/etc/applaunch/board.conf` (a PC's `pc-*` profile included, byte for byte), the user's
  settings, app sources and installed apps, the boot configuration. Going to the desktop also keeps lingering (harmless;
  `loginctl disable-linger <user>` turns it off) and `getty@tty1` as it is (masked by the appliance install: lightdm
  uses VT 7; `uninstall.sh` unmasks it).
- **Warnings:** a desktop found running while no display manager is enabled for boot, or while the system boots to
  another target than `graphical.target`, is named with the fix (`sudo systemctl set-default graphical.target`): the
  launcher no longer starts at boot, so the desktop must.
- A second run finds nothing of the other variant and switches nothing. The deck (`zero2w`) has no desktop variant:
  with a desktop there, `install.sh` stops before changing anything, as before.
- `tools/boards/boards.json`: set the board's `kind` to `desktop` after the switch (`service` after the way back).

### Desktop on the FZ-M1 tablet (Armbian XFCE)

The tablet (`pc-fzm1-2`, Armbian 26.8 on Ubuntu 26.04, 3.8 GB RAM) installed as an appliance gets XFCE from Armbian's
own tool, then `install.sh` again. What `armbian-config` > Software > Desktops > XFCE does (configng `module_desktops`,
`xfce.yaml`, minimal tier), as far as the launcher is concerned:

- installs `xfce4`, `xfce4-goodies`, `lightdm` with `slick-greeter`, `xserver-xorg` (an X11 session, no Wayland),
  pulseaudio, blueman, `polkitd`; the lightdm package points `display-manager.service` to `lightdm.service`
  (`/etc/X11/default-display-manager`), which install.sh reads. lightdm runs X on VT 7 (its default; Armbian's
  `lightdm.conf.d` files do not change it);
- sets netplan's renderer to NetworkManager (`/etc/netplan/00-default-use-network-manager.yaml`, removes
  `10-dhcp-all-interfaces.yaml`, runs `netplan apply`, enables NetworkManager and systemd-resolved): the same renderer
  as the tablet's own NetworkManager set-up, no conflict, but the Wi-Fi can reconnect once during the apply;
- starts lightdm at once, sets `graphical.target`, and turns on autologin for the user who ran it with sudo
  (`/etc/lightdm/lightdm.conf.d/22-armbian-autologin.conf`: `autologin-user=osrde`, `user-session=xfce`), so the
  tablet boots into XFCE.

Steps, from ssh as osrde, with this release's amd64 bundle unpacked in `~/bundle`:

```
systemctl --user stop cyberdeckzero.service  # the launcher quits now: no launcher hidden under the desktop (the panel keeps its last picture)
sudo apt install tmux && tmux                # armbian-config goes on if the ssh link drops during the netplan apply (tmux attach)
sudo armbian-config                          # Software > Desktops > XFCE (minimal tier); XFCE appears on the panel
cd ~/bundle && sudo ./install.sh --dry-run   # session: desktop (display manager lightdm.service enabled; running: Xorg+lightdm), the switch
sudo ./install.sh                            # user service and console unit off; desktop unit, menu entry, PolicyKit rule
sudo reboot                                  # boots to XFCE, osrde logged in
```

Then on the tablet: Applications menu > Accessories > **CyberdeckZero Launcher**. XFCE ends (its open programs are
closed, see above) and the launcher takes the panel; Settings > System > **Quit to desktop** brings XFCE back (a fresh
session). On the way, as root, once lightdm has stopped: `cyberdeckzero-console unbind`, `chvt 7` (X switches back,
when it stops, to the VT that was active when it started: VT 1 after the boot, whose login prompt the appliance install
masked; VT 7 is free then, whichever VT X used), the launcher on `/dev/fb0` (i915's fbdev
emulation shows it again once X has let go of the display), then `bind` and `systemctl --no-block start lightdm` at
the exit. `chvt` comes from `kbd`, which install.sh adds on a PC with a desktop.

Optional, in a terminal on the desktop (as osrde):

- **On-screen keyboard for the desktop** (the launcher has its own): `sudo apt install onboard` (Ubuntu universe), then
  Onboard's Preferences > General: "Auto-show when editing text" (it needs the accessibility bus:
  `xfconf-query -c xfce4-session -p /general/StartAssistiveTechnologies -n -t bool -s true`, then log out and in), and
  Settings > Session and Startup > Application Autostart: Onboard.
- **Bigger touch targets** (1280x800 on 7"): `xfconf-query -c xsettings -p /Xft/DPI -n -t int -s 144` (text 1.5x),
  `xfconf-query -c xsettings -p /Gtk/CursorThemeSize -n -t int -s 48`, `xfconf-query -c xfwm4 -p /general/theme -s
  Default-xhdpi` (large window buttons), the panel: right-click > Panel > Panel Preferences > Row size 48, single-click
  icons: `xfconf-query -c xfce4-desktop -p /desktop-icons/single-click -n -t bool -s true` (Thunar: Edit >
  Preferences > Behavior > Single click).

**Without armbian-config** (plain apt): `sudo apt install --no-install-recommends xserver-xorg lightdm
lightdm-gtk-greeter xfce4 xfce4-terminal dbus-x11` (answer `lightdm` if a "Default display manager" question comes;
`sudo dpkg-reconfigure lightdm` changes it later; keep one display manager: `readlink
/etc/systemd/system/display-manager.service` must end in `lightdm.service`), `sudo systemctl set-default
graphical.target`, autologin: `printf '[Seat:*]\nautologin-user=osrde\nautologin-user-timeout=0\nuser-session=xfce\n' |
sudo tee /etc/lightdm/lightdm.conf.d/50-autologin.conf`, then `sudo ./install.sh` again and reboot.

**Back to the appliance:** `sudo armbian-config` > Software > Desktops > remove XFCE (it purges the packages it installed,
lightdm normally among them, removes the autologin file and sets `multi-user.target`; NetworkManager stays; it does not
disable lightdm by name), then `sudo ./install.sh` again from ssh:
it switches back (a `display-manager.service` link left pointing to the removed lightdm counts as no display manager),
and the launcher starts at once and at every boot.

## Uninstall: detail

`uninstall.sh` (in the bundle next to `install.sh`) removes what `install.sh` added. Run it as the deck user over
ssh, not from the launcher's own terminal; it asks for `sudo` only for the system parts and never stores a password.

```
./uninstall.sh --dry-run            # print every action, change nothing
./uninstall.sh                      # summary, one confirmation, then act
./uninstall.sh --yes --purge-config # no prompt; also delete the user's launcher data
```

It stops, disables and deletes `cyberdeckzero.service` (and `APPLaunch.service` of an install made before v0.7.0;
through systemd, no `pkill`), `cyberdeckzero-console.service` (the
panel goes back to the text console; `cyberdeckzero-console bind` is run as well), `cyberdeckzero-desktop.service` (stopped
first if it runs: the desktop comes back) with the menu entry `/usr/share/applications/cyberdeckzero.desktop`, and
`launcher-ntp-default.service`,
removes the binaries, the framebuffer shim, the launcher assets under `/usr/share/APPLaunch` (only the files of the
bundle, listed in `payload/share.manifest`), the udev rules (then `udevadm control --reload`) and the PolicyKit rules,
the board profile `/etc/applaunch/board.conf` (and the directory if empty; a `board.conf.bak` is kept),
unmasks and enables `getty@tty1` if it is masked, and takes the PWM backlight out of the boot configuration: the exact
lines `dtoverlay=waveshare-pwm-backlight` and `dtoverlay=pwm,pin=18,func=2` in `config.txt` (on the Pi 5 + HyperPixel 4,
`dtoverlay=hyperpixel4-pwm-backlight`; a timestamped
`config.txt.bak-uninstall-<time>` is made first and the removed lines are printed), the `.dtbo`, and the
`vt.global_cursor_default=0` / `consoleblank=0` arguments in `cmdline.txt` when the `*.bak-applaunch` backup shows that
`install.sh` added them. Reboot afterwards. The 3.5" SPI panel's `dtparam=backlight-pwm` (a Zero 2 W with
`pi3a-luckfox35`) stays in `config.txt`: the panel stays lit without the launcher ([Boards](boards.md#boards-detection-and-profiles) says how to revert it).
The block that `install.sh --spi-panel luckfox35` added to `config.txt` on a Raspberry Pi (between the `# >>> cyberdeckzero spi
panel` and `# <<< cyberdeckzero spi panel` lines) is removed, and so is `/lib/firmware/st7796s.bin` when `install.sh` put it there
and it is unchanged; a panel set up by hand is never touched ([Raspberry Pi: the 3.5" SPI panel](boards.md#raspberry-pi-the-35-spi-panel)).
On Armbian it undoes what `install.sh --spi-panel waveshare35f` recorded in `install.conf` (v0.10.9; [Orange Pi Zero 2W: the 3.5" SPI panel](boards.md#orange-pi-zero-2w-the-35-spi-panel), "Undo").
It also removes the network share helper (the shares stay unless `--remove-shares`, [Network shares helper](network-share-helper.md#network-shares-helper)),
the FZ-M1's power-key drop-in when `install.sh` wrote it and it is unedited ([Install on a PC](#install-on-a-pc-amd64-detail)),
and purges the anchor package `cyberdeckzero-runtime` (it installs no file; the packages it names stay).

It keeps by default: `~/.config/cardputerzero`, the Settings > Apps sources and install records
(`~/.local/share/cardputerzero-appstore`, with the default source and its marker), the download cache, every installed
app package and its data (`/opt/...`), the packages `install.sh` pulled in with apt, the user's groups and lingering,
and the backup files. After `--purge-config` a new install offers the default app source again.

| Option | Effect |
| --- | --- |
| `--dry-run` | Print every action and change nothing. |
| `--yes` | No confirmation prompt (without it the script asks once, after printing what it removes and keeps). |
| `--purge-config` | Also delete `~/.config/cardputerzero`, `~/.local/share/cardputerzero-appstore` and `~/.cache/cardputerzero-appstore`, and Settings > Updates' `~/.local/state/cyberdeckzero` and `~/.cache/cyberdeckzero`. |
| `--remove-apps` | Also `apt-get remove` the app packages installed from Settings > Apps / the Store, taken from the launcher's `installed.json` and listed first. No record: skipped. With `--purge-config` the packages are purged. |
| `--restore-config` | Restore `config.txt` from `config.txt.bak-before-pwm` instead of removing the two lines (loses any other later edit; the current file is backed up first). This works only where that file exists (the deck's own backup, made by hand before `install.sh` existed). `install.sh` itself writes `config.txt.bak-applaunch`, which this option does not use; without the file the option stops with an error. |
| `--no-boot-config` | Leave `config.txt` (also the 3.5" SPI panel's block), `cmdline.txt`, the overlay and the panel's init file alone; on Armbian also the `--spi-panel waveshare35f` set-up (the overlay name in `armbianEnv.txt`, the files, the DKMS modules). |
| `--disable-linger` | Also run `loginctl disable-linger` (`install.sh` enabled it; it may have been on before). |
| `--remove-shares` | Also remove the network shares made with the share helper (unmount, units, credentials files). Without it they stay and keep working; the way to remove them by hand is printed ([Network shares helper](network-share-helper.md#network-shares-helper)). |
| `--user NAME`, `--payload DIR` | The user that ran `install.sh`; where the bundle's `payload/` is, if it is not next to the script. |

## Reverting the PWM backlight

Remove the `dtoverlay=pwm,...` and `dtoverlay=waveshare-pwm-backlight` lines from `config.txt` (a backup is
`config.txt.bak-applaunch`) and delete `/etc/udev/rules.d/90-backlight-unblank.rules`. `uninstall.sh` does this (and
the rest) for you.
