# CyberdeckZero Launcher on Raspberry Pi boards and PCs

Install, board set-up, updates and removal. What the launcher does and how to use it: the
[main README](../../../README.md). This page describes v0.10.12.

Contents: [Install on a Pi](#install-on-a-pi), [Install options](#install-options),
[Install on a PC](#install-on-a-pc-amd64), [Boards](#boards), [Desktop boards](#desktop-boards),
[Settings > Updates](#settings--updates), [Multitasking](#multitasking), [Uninstall](#uninstall),
[Known limits](#known-limits), [Development](#development).

## Install on a Pi

1. **Prepare the Pi**: Raspberry Pi OS 64-bit, Debian 13 (Lite is fine), Wi-Fi configured, SSH enabled. Make the screen
   work first (the deck: add the lines of `config.txt.snippet` to `/boot/firmware/config.txt` and reboot, `/dev/fb0`
   must be 640x480 at 32 bpp; other panels: [Boards](#boards); the 3.5" SPI panels have an install option). Pair the
   Bluetooth keyboard with `bluetoothctl`.
2. **Get the bundle**: download `cyberdeckzero-launcher-<version>-arm64.tar.gz` and its `.sha256` file from the
   [releases](https://github.com/OSRdesign/cyberdeck-zero-launcher/releases).
3. **Copy it to the Pi and install**:

   ```
   sha256sum -c cyberdeckzero-launcher-<version>-arm64.tar.gz.sha256
   tar xzf cyberdeckzero-launcher-<version>-arm64.tar.gz && cd bundle
   sudo ./install.sh --keyboard-name "<name from bluetoothctl devices>"
   ```

4. Reboot if the script says so (it does for a backlight, panel or console change).

`sudo ./install.sh --dry-run` prints the detected board and what would be done, and changes nothing. Running
`install.sh` again is safe: it updates the files and leaves the rest. It needs glibc 2.38 or newer and a bundle of the
right architecture, and refuses otherwise.

The launcher starts at boot as the user service `cyberdeckzero.service`. On a board that boots to a desktop you get the
[desktop variant](#desktop-boards) instead. **If you add or remove a desktop later, run `install.sh` again.**

**Removable drives.** The install lets the launcher's user mount removable drives without a password
(`udisksctl mount -b /dev/sda1`). It does not install `udisks2`: on a Lite image run `sudo apt install udisks2`.

## Install options

`sudo ./install.sh [options]`; `-h` prints the list. Without options the board and the session are detected.

| Option | Effect |
| --- | --- |
| `--keyboard-name NAME` | The Bluetooth keyboard's name as `bluetoothctl devices` shows it (default `M4 Keyboard`). |
| `--user NAME` | The user that runs the launcher (default: the user who ran `sudo`). |
| `--board NAME` | Use this profile: `zero2w`, `pi3a-luckfox35`, `pi3a-wsdsi43`, `pi3a-wsdsi43-portrait` (never detected), `pi4b-dsi`, `pi5-hyperpixel4`, `pi5-dsi7`, `hackberry-cm5`, `generic` ([Boards](#boards)). |
| `--screen-size INCHES` | The screen's diagonal, 1.5 to 15 ([Screen size](#screen-size)). |
| `--panel-mm WxH` | The visible area in mm, exactly; wins over `--screen-size`. |
| `--spi-panel luckfox35` | Raspberry Pi: set up the [3.5" SPI panel](#raspberry-pi-the-35-spi-panel). |
| `--spi-panel waveshare35f` | Orange Pi Zero 2W (Armbian): set up the [3.5" SPI panel](#orange-pi-zero-2w-the-35-spi-panel). |
| `--soft-pwm-backlight` | With the Orange Pi option: brightness levels instead of on / off. |
| `--pwm-backlight` | Pi 5 + HyperPixel 4 only: [brightness levels](#pi-5--hyperpixel-4-brightness-levels). |
| `--network-manager` | Debian / Ubuntu with netplan: [install and switch to NetworkManager](#networkmanager-by-installsh---network-manager). |
| `--yes` | With `--network-manager`: go ahead although the network goes over Wi-Fi. |
| `--no-boot-config` | Do not touch `config.txt` and `cmdline.txt`. |
| `--no-default-source` | Do not add our apps repository to Settings > Apps. |
| `--board-only` | Only write or update `/etc/applaunch/board.conf` (and the backlight rule). |
| `--dry-run` | Show what would be done. `--plan` is the same as `key=value` lines. |
| `--force` | Continue on an unknown board; replace a hand-edited `board.conf` (kept as `board.conf.bak`). |

The install remembers the keyboard name, board, screen size, boot-configuration and default-source choices in
`/etc/applaunch/install.conf`, and Settings > Updates installs new releases with them. Full effect of each option:
[install internals](../../../docs/dev/pi-port/install-internals.md#install-options).

## Default app source

For a user who has no app source yet, `install.sh` adds `OSRdesign/cyberdeck-zero-apps` once, so Settings > Apps >
Available lists our apps. A source you remove or switch off stays that way, and a list with your own sources is never
changed. Installed while offline, it syncs the next time Settings > Apps opens with a network. `--no-default-source`
skips this. By hand, as the user (never with sudo): `sh default-sources.sh`.

## Install on a PC (amd64)

The same launcher runs on an x86_64 PC with a built-in touch panel, with no display server. Reference machine: the
Panasonic FZ-M1 mk2 tablet.

**You need:**

- glibc 2.38 or newer: Debian 13, Ubuntu 24.04 or later, or Armbian on them; systemd, logind, polkit, udev.
- A framebuffer `/dev/fb0` from the graphics driver, a touch panel, and a keyboard (the on-screen keyboard is the
  fallback).
- **NetworkManager** for Settings > Wi-Fi: use `--network-manager` or the steps below.

Download `cyberdeckzero-launcher-<version>-amd64.tar.gz`, unpack it and run `cd bundle && sudo ./install.sh`. It
installs missing packages (including `polkitd` and `bluez`) and **changes no boot configuration**. A PC with a desktop
gets the desktop variant. On the FZ-M1 only, it also sets the power key: a short press suspends, a long press powers
off (not yet tested on the tablet).

### NetworkManager on a netplan system

Do this on the console, not from an ssh session over Wi-Fi (the link drops):

```
sudo apt install network-manager
sudo cp -a /etc/netplan /etc/netplan.bak-applaunch
echo 'network: {version: 2, renderer: NetworkManager}' | sudo tee /etc/netplan/90-applaunch-networkmanager.yaml
sudo chmod 600 /etc/netplan/90-applaunch-networkmanager.yaml
sudo netplan apply
sudo reboot
nmcli -t device status          # after the reboot: the Wi-Fi line ends in ":connected", not ":unavailable"
```

The reboot is needed: netplan's old Wi-Fi supplicant keeps holding the interface until then.

- A Wi-Fi entry with its own `renderer: networkd` line keeps networkd: change that line too.
- If the boot then waits about 2 minutes for the network:
  `sudo systemctl disable systemd-networkd-wait-online.service`.
- Roll back, on the console:
  `sudo rm /etc/netplan/90-applaunch-networkmanager.yaml && sudo apt remove network-manager && sudo netplan apply && sudo reboot`
  (and enable the wait-online service again if you disabled it).

### NetworkManager by install.sh (`--network-manager`)

On a Debian or Ubuntu system with netplan (Armbian on an Orange Pi or the FZ-M1, Ubuntu server),
`sudo ./install.sh --network-manager` does these steps at the end of the install. It keeps a copy of `/etc/netplan` and
does not apply the change at once: **reboot**, and an ssh session over Wi-Fi drops there (it asks first, or needs
`--yes` without a terminal). Check and roll back as above.

## Boards

`install.sh` detects the board from the model name, the connected display and the framebuffer, and writes its profile
to `/etc/applaunch/board.conf`.

| Profile | Board and screen | Notes |
| --- | --- | --- |
| `zero2w` | Pi Zero 2 W deck, Waveshare 2.8" DPI | No profile file. |
| `pi3a-luckfox35` | Any Raspberry Pi (or the Orange Pi Zero 2W) with the Luckfox or Waveshare 3.5" SPI panel, 480x320 | [Raspberry Pi](#raspberry-pi-the-35-spi-panel), [Orange Pi](#orange-pi-zero-2w-the-35-spi-panel). |
| `pi3a-wsdsi43` | Pi 3A+ with an 800x480 DSI panel (Waveshare 4.3") | Set up `config.txt` yourself, below. |
| `pi3a-wsdsi43-portrait` | The same turned upright (PDA profile) | [Never detected](#pda-portrait-on-the-43-dsi-panel). |
| `pi4b-dsi` | Pi 4 B with an 800x480 DSI panel (Freenove 5") | Use a good 5.1 V 3 A supply. |
| `pi5-hyperpixel4` | Pi 5 with the HyperPixel 4" DPI panel | [Brightness levels](#pi-5--hyperpixel-4-brightness-levels) are optional. |
| `pi5-dsi7` | Pi 5 with the official 7" Touch Display | |
| `hackberry-cm5` | HackBerry CM5, 720x720 | |
| `pc-<model>` | An x86_64 PC (amd64 bundle) | Written from what is detected. |
| `generic-<W>x<H>` | A screen with no profile (untested hardware) | [My screen is not listed](#my-screen-is-not-listed). |

- On an unknown board the install prints what it found and stops. A board with two panels connected is not guessed:
  use `--board`.
- To force a profile: `sudo ./install.sh --board <name>`.
- Hand edits of `board.conf` are kept on later runs (`--force` replaces it, the old one stays as `board.conf.bak`).
  Restart after an edit: `systemctl --user restart cyberdeckzero.service` (desktop boards: quit and open it again).

Detection rules and every `board.conf` key: [boards in detail](../../../docs/dev/pi-port/boards.md).

**Waveshare 4.3" DSI panel on a Pi 3A+.** Add to `/boot/firmware/config.txt` before the install, and remove leftover
lines of an earlier panel (including an `fbcon=map:...` argument in `cmdline.txt`):

```
dtoverlay=vc4-kms-v3d
dtoverlay=vc4-kms-dsi-waveshare-800x480
```

Do not use `vc4-kms-dsi-7inch`: the picture flickers and shakes.

### Screen size

The 4.3", 5" and 7" DSI panels look the same to software, so the profile assumes one size. It only changes how large
text and buttons are drawn. Say which screen you have:

```
sudo ./install.sh --screen-size 5            # the diagonal in inches
sudo ./install.sh --panel-mm 108x65          # or the visible area in mm
```

The choice survives later runs and updates. On a first install from a terminal, `install.sh` asks for it. You can also
use **Settings > Screen > Screen size** (applied at the next launcher start; it wins over the installer's value). The
deck has a fixed size and no option.

### My screen is not listed

This is **untested hardware, at your own risk**.

1. Light the panel at the system level (its overlay in `config.txt`, then a reboot) so the console shows on a
   framebuffer. `sudo ./install.sh --dry-run` prints what is detected.
2. `sudo ./install.sh --board generic --screen-size <inches>`, or `--board <nearest known board> --screen-size <inches>`.
3. Check the home grid, touch and rotation. Adjust `/etc/applaunch/board.conf` if needed (`APPLAUNCH_ROTATE`,
   `APPLAUNCH_LOGICAL`, `APPLAUNCH_TOUCH_*`, `APPLAUNCH_BACKLIGHT`), then restart the launcher.
4. Send the output of `tools/board-probe/probe-board.sh` ([probe](../tools/board-probe/README.md)) so a profile can be
   added.

### Orange Pi Zero 2W: the 3.5" SPI panel

Waveshare 3.5" RPi LCD (F) on the 40-pin header of an Allwinner H616 / H618 board with Armbian. Never detected:

```
sudo ./install.sh --spi-panel waveshare35f                          # on/off backlight
sudo ./install.sh --spi-panel waveshare35f --soft-pwm-backlight     # or: 10 brightness levels
sudo reboot
```

It installs the panel's init file, a device-tree overlay and one or two DKMS modules (this needs a network the first
time and the headers of the running kernel). Nothing of the panel changes if a step fails.

- If an HDMI monitor was connected at boot and you later boot without it, run `install.sh` once more.
- After an update to another kernel series (not 6.18.x), run `install.sh --spi-panel waveshare35f` again.
- `uninstall.sh` undoes what the installer recorded (v0.10.9 and later).

What it changes and how to undo it by hand: [boards in detail](../../../docs/dev/pi-port/boards.md#orange-pi-zero-2w-the-35-spi-panel).

### Raspberry Pi: the 3.5" SPI panel

Luckfox 3.5" RPi LCD (CTP) or Waveshare 3.5" RPi LCD (F), on any Raspberry Pi:

```
sudo ./install.sh --spi-panel luckfox35 --dry-run    # the plan, with the exact config.txt lines
sudo ./install.sh --spi-panel luckfox35              # then: sudo reboot
sudo ./install.sh                                    # once after the reboot
```

It adds a marked block to `/boot/firmware/config.txt` (also on a desktop board; a copy is kept), which `uninstall.sh`
removes. A hand-made set-up of this panel in `config.txt` is left alone. A Zero 2 W and a Pi 5 get a backlight with 16
levels; other models get on / off.

**Zero 2 W already wired as on / off:** a normal install on an appliance board switches the panel to the PWM backlight
(10 brightness steps) and asks for a reboot. The Pi 3A+ stays on / off, because its PWM drives the headphone jack. To go
back to on / off, replace `dtparam=backlight-pwm` in `config.txt` with `dtparam=backlight-gpio=18`, run
`sudo ./install.sh --board pi3a-luckfox35 --no-boot-config` and reboot. Details:
[boards in detail](../../../docs/dev/pi-port/boards.md).

### PDA: portrait on the 4.3" DSI panel

```
sudo ./install.sh --board pi3a-wsdsi43-portrait
sudo reboot
```

- Pass `--board pi3a-wsdsi43-portrait` **every time** you run `install.sh` by hand.
- For the other side up, set `APPLAUNCH_ROTATE=270` in `/etc/applaunch/board.conf`.
- Back to landscape: `sudo ./install.sh --board-only`, then restart the launcher.

On other boards use **Settings > Screen > PDA mode**. How to use it: [The PDA profile](../../../docs/PDA-PROFILE.md).

### Pi 5 + HyperPixel 4: brightness levels

The panel's backlight is on / off by default. `sudo ./install.sh --pwm-backlight`, then reboot, gives 10 levels (not yet
tested on the board). A coil whine may be heard at low levels. `uninstall.sh` removes it. By hand: delete
`dtoverlay=hyperpixel4-pwm-backlight` from `/boot/firmware/config.txt`, remove
`/boot/firmware/overlays/hyperpixel4-pwm-backlight.dtbo` and reboot. If the panel stays dark, remove the line with the
SD card in another computer.

## Sound, battery and brightness per board

Settings shows a row only when the board has the hardware.

| Board | Battery | Brightness | Speaker |
| --- | --- | --- | --- |
| Deck (Zero 2 W, 2.8" DPI) | no | levels | no (no audio output) |
| Pi 3A+, SPI or DSI panel | no | on / off (SPI) or levels (DSI) | with the 3.5 mm jack |
| Zero 2 W + 3.5" SPI | no | levels | no |
| Orange Pi Zero 2W + 3.5" SPI | no | on / off, or levels with `--soft-pwm-backlight` | not checked |
| Pi 5 + HyperPixel 4 | no | on / off (levels with `--pwm-backlight`) | no |
| Pi 5 + 7" DSI | no | levels | no |
| HackBerry CM5 | no | no | while a Bluetooth speaker is connected |
| FZ-M1 tablet | yes | levels | yes |

A USB or I2S sound card, or a Bluetooth speaker on a board with a sound server, brings the Speaker row.

## Desktop boards

A board that boots to a desktop (Raspberry Pi OS desktop, or a PC with a desktop) keeps it. The launcher never starts
at boot.

- **Start:** applications menu > Accessories > **CyberdeckZero Launcher** (or
  `systemctl start cyberdeckzero-desktop.service`, no sudo).
- **Quit:** Settings > System > **Quit to desktop**. A crash or a stuck page also gives the desktop back.
- **Starting the launcher closes the desktop session.** Every open desktop program ends without a prompt: save first.
- Shutdown and Reboot from Settings work as usual.

The deck has no desktop variant.

### Switching between appliance and desktop

After installing or removing a desktop, run `sudo ./install.sh` again from ssh or a desktop terminal (not from the
launcher's own terminal). `--dry-run` shows the switch first. Your settings, apps and board profile are kept. XFCE on
the FZ-M1 tablet, step by step:
[Desktop on the FZ-M1](../../../docs/dev/pi-port/install-internals.md#desktop-on-the-fz-m1-tablet-armbian-xfce).

## Settings > Updates

| Updates | Packages |
| --- | --- |
| ![Updates for the launcher, packages and apps](../../../docs/screenshots/updates-640x480.png) | ![Package list with the safe set to upgrade](../../../docs/screenshots/updates-packages-640x480.png) |

*PC renders at 640x480 with sample data.*

**The launcher.** Install is offered on release builds. It needs 300 MB free and, on a battery board, 50 % or the
charger. It downloads, checks the checksum, asks for the sudo password, makes a backup, installs with the options of
your first install, and puts the old version back if the new one does not start within 90 s.

- If the update would change `/etc/applaunch/board.conf`, it stops: run `sudo ./install.sh` from the bundle by hand.
- Boards on v0.8.12 or older need the first update by hand.
- After a power cut during the install, Settings > Updates offers **Repair the update**. By hand:
  `sudo /usr/share/APPLaunch/bin/cyberdeckzero-update resume --user <user>`.
- Logs: Settings > Updates > Show log, or `/var/log/cyberdeckzero/`.

**Packages.** Pending apt updates are listed in groups: Safe to upgrade, Launcher libraries, Kernel / firmware / boot,
and Needs the terminal. **Upgrade** installs the safe set (Launcher libraries only if you switch them on). It never
reboots, and refuses on a low battery, under-voltage, low disk space or held packages. After an interrupted upgrade,
use **Repair**.

How it works, the root helper and its files: [updates internals](../../../docs/dev/pi-port/updates.md).

### Upgrading from v0.8.13 by hand

`sudo ./install.sh` from the new bundle. The Store tile, Snake, Tank and IP Panel are gone from this version on (they
live on the `small-screen` branch). If `dpkg -l` shows the old packages `2048`, `meshzero`, `meshcore`, `lanscan` or
`wifi-survey` and Settings > Apps > Installed does not list them, remove them with `sudo apt remove <package>`.

## Multitasking

Up to 4 apps stay open. **On by default** where the short side of the screen is 480 px or more (not on 480x320).

![The Open apps screen](../../../docs/screenshots/switcher-640x480.png)

*PC render at 640x480 with sample data.*

- **Open apps:** three fingers held still for 1 s, a 0.5 s long-press on the clock, Alt+Tab, or Super tapped twice or
  held 0.6 s. Super tapped once goes home.
- Apps that declare no background support are paused behind a **Close / Keep** question.
- **Turn it off** (`=1` forces it on):

  ```
  mkdir -p ~/.config/systemd/user/cyberdeckzero.service.d
  printf '[Service]\nEnvironment=APPLAUNCH_MULTITASK=0\n' > ~/.config/systemd/user/cyberdeckzero.service.d/multitask.conf
  systemctl --user daemon-reload && systemctl --user restart cyberdeckzero.service
  ```

  Desktop boards: `sudo systemctl edit cyberdeckzero-desktop.service` with the same `[Service]` lines.
- **Stuck app:** hold Esc for 3 s, or from ssh `echo close-all > /run/user/$(id -u)/applaunch/multitask.ctl`.

Limits it enforces: [internals](../../../docs/dev/pi-port/port-internals.md#multitasking-rules-and-limits).

## Keyboard and pointer

A standard Bluetooth or USB keyboard works. Volume, mute and brightness keys work, also from a tablet's buttons or a
headset. Settings > System > Pointer navigation (off by default) turns a mouse or trackpoint into arrows, Enter and
options; on the HackBerry press the pad's button to select.

## Network shares helper

Apps (Vinyl is the first) can add a read-only SMB network share. They ask for your sudo password at every Add and
Remove; the launcher grants no password-free sudo for it. The installer adds the helper
`/usr/libexec/cyberdeckzero/cyberdeckzero-share` and `cifs-utils`. Shares appear under `/mnt/cyberdeck/<name>`.
`uninstall.sh` leaves your shares alone unless you pass `--remove-shares`. Commands, errors and removal by hand:
[network share helper](../../../docs/dev/pi-port/network-share-helper.md).

## Uninstall

Run `uninstall.sh` (in the bundle) as the deck user over ssh, not from the launcher's own terminal:

```
./uninstall.sh --dry-run            # print every action, change nothing
./uninstall.sh                      # summary, one confirmation, then act
./uninstall.sh --yes --purge-config # no prompt; also delete the launcher's user data
```

It removes what `install.sh` added (services, files, rules, board profile, its boot-configuration lines) and gives the
console or desktop back. Reboot afterwards. It keeps your settings, app sources, installed apps, apt packages and
backup files. A panel set up by hand is never touched.

| Option | Effect |
| --- | --- |
| `--dry-run` | Print every action and change nothing. |
| `--yes` | No confirmation prompt. |
| `--purge-config` | Also delete the launcher's settings, app sources and caches. |
| `--remove-apps` | Also remove the apps installed from Settings > Apps. |
| `--remove-shares` | Also remove the network shares made with the helper. |
| `--no-boot-config` | Leave the boot configuration and panel files alone. |
| `--restore-config` | Restore `config.txt` from `config.txt.bak-before-pwm` (only where that hand-made file exists). |
| `--disable-linger` | Also turn off the user's lingering. |
| `--user NAME`, `--payload DIR` | The user that ran `install.sh`; where the bundle's `payload/` is. |

Exactly what is removed: [uninstall in detail](../../../docs/dev/pi-port/install-internals.md#uninstall-detail).

## Known limits

- HackBerry CM5 and FZ-M1 touch panels report two fingers at most: no three-finger switcher. Use Alt+Tab (on the
  FZ-M1 also the clock long-press or the Windows button twice). On the HackBerry, Alt+Tab does nothing while an app
  without background support is in front.
- viz1090 does not support multitasking and can hang on a three-finger touch: hold Esc for 3 s.
- Older 320x170 apps may type some punctuation differently.
- The Pi Zero 2 W has no audio output.
- The Pi boards have no battery gauge or hardware clock (the HackBerry profile can read its fuel gauge); the time comes
  from the network. The low-battery warning and shutdown do not follow a PC's battery.
- The terminal grid that fills the screen (v0.10.6) was covered by unit tests and renders when introduced; no board
  test is recorded.

## Development

The links below work in the repository, not in an unpacked bundle.

Build on Linux x86_64 or WSL: `projects/APPLaunch/pizero2w/build.sh [--arch arm64|amd64] [--with-store]` (arm64 needs
`gcc-aarch64-linux-gnu g++-aarch64-linux-gnu pkg-config libffi-dev libfreetype6-dev python3-venv`; amd64:
`gcc g++ pkg-config libinput-dev libxkbcommon-dev libudev-dev libdbus-1-dev libglib2.0-dev libfreetype-dev`, and
`libssl-dev` for the Store). `tools/dev/wsl-build.sh` wraps it ([tools](../../../tools/dev/README.md)).

| Document | Content |
| --- | --- |
| [Port internals](../../../docs/dev/pi-port/port-internals.md) | Switches, names and migration, what the port adds, console, hardware detection, environment, files and tests |
| [Install internals](../../../docs/dev/pi-port/install-internals.md) | Everything `install.sh` and `uninstall.sh` change; desktop units |
| [Boards in detail](../../../docs/dev/pi-port/boards.md) | Detection, profiles, panel set-up, adding a board |
| [Updates internals](../../../docs/dev/pi-port/updates.md) | Root helper, backup, logs, apt guards |
| [Network share helper](../../../docs/dev/pi-port/network-share-helper.md) | Grammar, replies, files |
| [Dev guide](../../../docs/dev/DEV-GUIDE.md), [naming](../../../NAMING.md) | The repository |
