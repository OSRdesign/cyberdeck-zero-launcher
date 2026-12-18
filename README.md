# CyberdeckZero Launcher

**A touch launcher for Raspberry Pi cyberdecks.**

<!-- branding-allow-begin: disclaimer -->
> **CyberdeckZero Launcher is an independent hobby project**, derived from the MIT-licensed CardputerZero launcher by
> M5Stack Technology CO LTD, and bundles a fork of M5Stack's CardputerZero Store with one change. It is not
> affiliated with, sponsored or endorsed by M5Stack.
<!-- branding-allow-end -->

A home grid, a touch-friendly Settings and an app installer for small computers with a touch screen and a keyboard.
One code base adapts its layout to the screen, from a 3.5" panel to a 10" one, landscape or portrait. This page
describes v0.10.12.

![Home grid on a Pi 4 B](docs/screenshots/board-home-pi4b-800x480.png)

*Captured from the screen of a Pi 4 B with a 7-inch 800x480 panel (a test build of v0.10.12), with apps installed
(Reticulum is a draft app that is not in the apps list yet).*

## What it does

- **Home grid** with clock, Wi-Fi and Bluetooth state. Move tiles where you want them.
- **Quick controls**: Shutdown, Reboot, Wi-Fi and Bluetooth as four big buttons.
- **Settings** by touch or keyboard: screen, theme, Wi-Fi, Bluetooth, date and time, sound and battery where the board has them.
- **Your own apps**: install, update and remove apps from public GitHub repositories (Settings > Apps).
- **Updates**: the launcher and the system's apt packages, from the device (Settings > Updates).
- **Several apps open** at once, with an app switcher.
- **Text selection and a clipboard** shared by the launcher and apps.
- **Full-screen terminal** (CLI, Python, SSH) and a Calculator.
- **PDA profile**: portrait screen with handwriting input ([guide](docs/PDA-PROFILE.md)).
- A Bluetooth or USB keyboard is the main input. An on-screen keyboard appears only when no keyboard is present
  (unless you choose otherwise in Settings > System > On-screen keyboard).

## Screenshots

Pictures with a board name come from the screens of real boards (test builds of v0.10.11 and v0.10.12). Those marked
"render" are made on a PC by the launcher's render harness at 640x480, with sample data (the network, user and device
names, installed apps and updates are made up); they are not pictures of a board.

| Quick controls (Pi 4 B, 800x480) | Text selection in an app (Pi 4 B, 800x480) |
| --- | --- |
| ![Quick controls](docs/screenshots/board-quick-controls-pi4b-800x480.png) | ![Selected word with the Cut, Copy, Paste bubble](docs/screenshots/board-text-selection-pi4b-800x480.png) |

| Home grid (render) | Open apps (render) |
| --- | --- |
| ![Home grid, 640x480](docs/screenshots/home-640x480.png) | ![App switcher](docs/screenshots/switcher-640x480.png) |
| **Settings** (render) | **Settings > Screen** (render) |
| ![Settings](docs/screenshots/settings-640x480.png) | ![Screen settings](docs/screenshots/settings-screen-640x480.png) |
| **Settings > Wi-Fi** (render) | **Settings > Bluetooth**, paired devices (render) |
| ![Wi-Fi networks](docs/screenshots/settings-wifi-640x480.png) | ![Paired Bluetooth devices](docs/screenshots/settings-bluetooth-640x480.png) |
| **Settings > Apps > Installed** (render) | **Settings > Updates** (render) |
| ![Installed apps](docs/screenshots/apps-installed-640x480.png) | ![Updates page](docs/screenshots/updates-640x480.png) |
| **SSH** (render) | **Calculator** (render) |
| ![SSH connection form](docs/screenshots/ssh-640x480.png) | ![Calculator](docs/screenshots/calculator-640x480.png) |

| Portrait home grid (Orange Pi Zero 2W, 320x480, captured from the board) |
| --- |
| ![Portrait home grid](docs/screenshots/board-home-portrait-orangepi-320x480.png) |

More portrait pictures are in [the PDA guide](docs/PDA-PROFILE.md).

## Supported boards

| Board | Panel | Resolution |
| --- | --- | --- |
| Raspberry Pi Zero 2 W cyberdeck (the deck) | Waveshare 2.8" DPI touch LCD | 640x480 |
| Raspberry Pi 3A+ | Waveshare 4.3" DSI panel, or Luckfox 3.5" SPI panel | 800x480, or 480x320 |
| Raspberry Pi Zero 2 W | Waveshare 3.5" RPi LCD (F) | 480x320 |
| Raspberry Pi 4 B | Freenove 5" DSI panel (a 7" one with `--screen-size 7`) | 800x480 |
| Raspberry Pi 5 | Pimoroni HyperPixel 4" DPI, the official 7" DSI Touch Display, or the Luckfox / Waveshare 3.5" SPI panel (`--spi-panel luckfox35`) | 800x480, or 480x320 |
| HackBerry CM5 | 720x720 DPI panel | 720x720 |
| Orange Pi Zero 2W (Armbian) | Waveshare 3.5" RPi LCD (F) (`--spi-panel waveshare35f`) | 480x320 |
| x86 PC (amd64), for example the Panasonic FZ-M1 tablet | the PC's own screen | 1280x800 on the tablet |

Not every release is tested on every board; each release's notes say what was tested. Details per board:
[Boards](projects/APPLaunch/pizero2w/README.md#boards). The 4.3", 5" and 7" DSI panels look the same to software, so
give the size with `--screen-size` or Settings > Screen > Screen size. Another screen can be tried with
`--board generic` (untested hardware): [My screen is not listed](projects/APPLaunch/pizero2w/README.md#my-screen-is-not-listed).

## Quick start

You need Raspberry Pi OS 64-bit based on Debian 13 (trixie), Armbian on the Orange Pi, or an x86_64 PC with glibc
2.38 or newer, and a screen
that already works in the system (the two 3.5" SPI panel options above set theirs up).

1. Prepare the board and its screen: [Install on a Pi](projects/APPLaunch/pizero2w/README.md#install-on-a-pi) or
   [Install on a PC](projects/APPLaunch/pizero2w/README.md#install-on-a-pc-amd64).
2. Download `cyberdeckzero-launcher-<version>-arm64.tar.gz` (PC: `-amd64`) and its `.sha256` file from the
   [releases](https://github.com/OSRdesign/cyberdeck-zero-launcher/releases).
3. On the board:

   ```
   sha256sum -c cyberdeckzero-launcher-<version>-arm64.tar.gz.sha256
   tar xzf cyberdeckzero-launcher-<version>-arm64.tar.gz && cd bundle
   sudo ./install.sh --keyboard-name "<name from bluetoothctl devices>"     # on a PC: sudo ./install.sh
   ```

4. Reboot. A board that needs an option (`--board`, `--spi-panel`, `--screen-size`, ...):
   [Install options](projects/APPLaunch/pizero2w/README.md#install-options). `sudo ./install.sh --dry-run` shows what
   would be done; `./uninstall.sh` removes it.

On a board that boots to a desktop, the desktop stays and the launcher is started from the applications menu
([Desktop boards](projects/APPLaunch/pizero2w/README.md#desktop-boards)).

## Updating the launcher

**Settings > Updates** does it on the device (boards on v0.8.13 or later with a release build; older and development
builds need `sudo ./install.sh` from the new bundle once).

- It checks GitHub when you open the page and once a day, and shows **What's new** for every version you skipped.
- **Install** downloads, verifies, asks for the sudo password, backs up and installs. If the new version does not start
  within 90 s, the old one comes back by itself.
- **Packages** upgrades the safe set of apt updates. Kernel, firmware and boot updates stay in the terminal, and it
  never reboots by itself.

More: [Settings > Updates](projects/APPLaunch/pizero2w/README.md#settings--updates).

## Using it

### Home grid

Tap a tile, or move with the arrows and press Enter. To move a tile, hold it for 3 s (or press Ctrl+O on it), then use
the arrows or tap another place; Enter drops it, Esc cancels. Settings > Launcher shows or hides the built-in tiles
and has **Reset app order**. A terminal glyph in the status strip means someone is connected over SSH (Settings >
System > SSH indicator turns it off).

### Themes

**Settings > Theme** shows the current theme and opens a list of four: Dark (the default), Light, High contrast and
Green terminal. Picking another one asks "Restart the launcher?" and restarts it with the new colours. The launcher, its
Settings and the status strip follow the theme; apps keep their own colours for now. More:
[Colour themes](docs/cp0_lvgl.en.md#colour-themes-includecp0_ui_themeh-report-067).

### Quick controls

The **Quick controls** tile opens four buttons. **There is no confirmation**: a tap or Enter on Shutdown or Reboot acts
at once. Wi-Fi and Bluetooth switch the radio and show On or Off; a board without the adapter shows Not available.

### Switching apps

Hold three fingers still for 1 s, long-press the clock for 0.5 s, or press Alt+Tab. Super goes home. Up to 4 apps stay
open; a green dot on a tile marks an open one. Apps that cannot run in the background ask Close or Keep. On by default
where the short side of the screen is 480 px or more. If an app is stuck, hold Esc for 3 s. More:
[Multitasking](projects/APPLaunch/pizero2w/README.md#multitasking).

### Text selection and the clipboard

Works in text fields of the launcher (for example SSH) and of apps rebuilt for v0.10.12: update the app from
Settings > Apps.

| Action | Touch | Keyboard |
| --- | --- | --- |
| Select a word | double tap it | Shift with the arrows, Home or End selects |
| Select all, paste at the caret | tap in the field, then tap the small handle under the caret | Ctrl+A |
| Change a selection | drag one of its two handles | Shift with the arrows |
| Copy, cut, paste | the buttons of the bubble | Ctrl+C, Ctrl+X, Ctrl+V (or Ctrl+Insert, Shift+Delete, Shift+Insert) |

Ctrl+C with nothing selected copies the whole field. On the on-screen keyboard, tap Ctrl then the letter. Password
fields offer no Copy or Cut. A paste longer than the field allows is cut without a message.

The clipboard holds one text of up to 4096 bytes, in memory only. It is never logged and is forgotten 10 minutes after
the last copy. Any program running as the same user can read it. Over SSH:
`cyberdeckzero-ctl clipboard set <text>`, `get`, `clear`.

### Your own apps

**Settings > Apps** installs and removes apps from any public GitHub repository you add as a source (`owner/repo`).
Our apps are in [cyberdeck-zero-apps](https://github.com/OSRdesign/cyberdeck-zero-apps), added by the installer:
Cassette, Deck Atlas, Home Assistant, Klondike Solitaire, Markdown Notes, Mesh Hop, Mine Field, mmWave Radar, Net
Toolbox, Net Walk, RSS Reader, Serial Console, System Monitor, VHS, Vinyl and viz1090, for arm64 and amd64.

The page checks for updates when it opens (Auto-check updates in Sources turns this off) and offers **Update** or
**Update all**. Available lists only the apps that fit your screen. Keys: `U` update all, `S` sync, `A` add a source,
`D` remove. Guide, also for publishing your own app: [Hosting your own apps](docs/HOSTING-APPS.md).

## Troubleshooting

| Problem | What to do |
| --- | --- |
| Text and buttons are the wrong size | Settings > Screen > Screen size, or `sudo ./install.sh --screen-size <inches>` |
| The screen is not listed | [My screen is not listed](projects/APPLaunch/pizero2w/README.md#my-screen-is-not-listed) |
| An app is stuck | Hold Esc for 3 s |
| Three fingers do nothing | HackBerry CM5 and FZ-M1 track two fingers: use Alt+Tab (the FZ-M1 also the clock long-press) |
| viz1090 hangs after a three-finger touch | Hold Esc for 3 s |
| No selection or Paste in an app | Update the app from Settings > Apps |
| An app is missing from Available | It needs a larger screen than yours |
| An update says it would change `board.conf` | Run `sudo ./install.sh` from the bundle by hand |
| An update was interrupted | Settings > Updates offers the repair |
| Settings > Wi-Fi says unavailable on a PC or Armbian | [NetworkManager](projects/APPLaunch/pizero2w/README.md#networkmanager-by-installsh---network-manager) |
| No sound on the Pi Zero 2 W | It has no audio output: add a USB or I2S sound card |

More: [Known limits](projects/APPLaunch/pizero2w/README.md#known-limits).

## Documentation

| For | Read |
| --- | --- |
| Install, boards, panels, desktop, updates, uninstall | [Pi port README](projects/APPLaunch/pizero2w/README.md) |
| Portrait and handwriting | [The PDA profile](docs/PDA-PROFILE.md) |
| Publishing apps | [Hosting your own apps](docs/HOSTING-APPS.md) |
| Writing apps | [App contract](docs/APP-CONTRACT.md), [toolkit reference](docs/cp0_lvgl.en.md) |
| Licences | [Open-source components](docs/OPEN_SOURCE_COMPONENTS.md), [licence texts](LICENSES/README.md) |

## Development

Build on Linux x86_64 or WSL with `projects/APPLaunch/pizero2w/build.sh --with-store` (`--arch amd64` for PCs).

- [Dev guide](docs/dev/DEV-GUIDE.md), [build and check tools](tools/dev/README.md), [board tools](tools/boards/README.md)
- [Pi port internals](docs/dev/pi-port/port-internals.md), [clipboard and text selection](docs/dev/clipboard.md),
  [Settings > Apps internals](docs/dev/apps-internals.md)
- [Feature history](docs/dev/feature-history.md), [roadmap](docs/dev/ROADMAP.md), [naming](NAMING.md)

<!-- branding-allow-begin: derivation statement -->
The repository holds the launcher, derived from the CardputerZero launcher, with the Raspberry Pi port and everything
since on top. Since 2026-10-22 it holds only the code CyberdeckZero uses: the upstream apps, demos, emulator,
workflows, release scripts and documents, and the code for the upstream device's own hardware, were removed
([report 029](docs/dev/reports/029-upstream-decoupling.md)); the git history keeps them, and the upstream project
itself is linked in the credits below.
<!-- branding-allow-end -->

### Branches: main and small-screen

Releases come from `main`. `small-screen` (created at v0.8.13) is a long-lived fork for 480x320-only screens that keeps
the Store screen and the 320x170 apps; it has no release for now. Details:
[Feature history, Branches](docs/dev/feature-history.md#branches-main-and-small-screen).

## How it started

<!-- branding-allow-begin: the author's story (inspiration) -->
I ordered two **CardputerZero** from M5Stack, but they have not been delivered yet and I could not wait any
longer to try the software. Sitting on my desk was the cyberdeck I built from this Reddit post:
[My first cyberdeck build](https://www.reddit.com/r/cyberDeck/comments/1tng497/my_first_cyberdeck_build/)
(a Raspberry Pi Zero 2 W, a Waveshare 2.8" DPI touch LCD and a Bluetooth keyboard). So I opened Claude Code
and asked it to adapt the CardputerZero launcher to that machine. The result ran on a Pi Zero 2 W, with touch, a 2x
upscaled window for the legacy 320x170 apps, and has since grown into the launcher described above.

> **This is a hobby project and a derivative work.** Almost all of the code is the work of the CardputerZero
> and M5Stack teams and of the open-source projects listed in the credits below. My changes are the Raspberry Pi
> port, the responsive shell and the native Settings (see [`projects/APPLaunch/pizero2w/`](projects/APPLaunch/pizero2w/)),
> written together with Claude.
<!-- branding-allow-end -->

## Inspiration and credits

<!-- branding-allow-begin: credits -->
This project exists only because of other people's generous work. Huge thanks to all of them, from a hobbyist
who learns a lot from open source:

- **CardputerZero launcher** (the original this is based on) and its apps — the
  [CardputerZero](https://github.com/CardputerZero) organisation:
  [launcher](https://github.com/CardputerZero/launcher), [Store](https://github.com/CardputerZero/Store) (bundled from our fork
  [cyberdeck-zero-store](https://github.com/OSRdesign/cyberdeck-zero-store): apt without recommends, the only change),
  [Calculator](https://github.com/CardputerZero/Calculator), [CameraApp](https://github.com/CardputerZero/CameraApp),
  [Keyboard-Guide](https://github.com/CardputerZero/Keyboard-Guide)
- **M5Stack** — [M5Stack_Linux_Libs](https://github.com/m5stack/M5Stack_Linux_Libs) SDK and the CardputerZero hardware
- **LVGL** — [lvgl/lvgl](https://github.com/lvgl/lvgl), the graphics library behind every screen
- **SCons** — [SCons/scons](https://github.com/SCons/scons), the build system
- **The cyberdeck that started it** — the author of the Reddit build post linked above
- **Waveshare** — the 2.8" DPI LCD and its overlays ([Waveshare wiki](https://www.waveshare.com/wiki/2.8inch_DPI_LCD))
- **MeshCore** — [meshcore-dev/MeshCore](https://github.com/meshcore-dev/MeshCore) (firmware and protocol, MIT) and [meshcore_py](https://github.com/meshcore-dev/meshcore_py) (MIT), the base of the Mesh Hop app in the apps repository; [MeshCore Open](https://github.com/zjs81/meshcore-open) and meshcore-gui (MIT), wadamesh and Meshy (GPL) were feature references only, no code copied from the GPL ones
- **Raspberry Pi** — [raspberrypi/linux](https://github.com/raspberrypi/linux) and [raspberrypi/firmware](https://github.com/raspberrypi/firmware)
- **EXKnight M4** Bluetooth keyboard, whose layout I mapped
- Libraries bundled by the launcher (full list and licences in
  [`docs/OPEN_SOURCE_COMPONENTS.md`](docs/OPEN_SOURCE_COMPONENTS.md) and [`LICENSES/`](LICENSES/)):
  [nlohmann/json](https://github.com/nlohmann/json), [cJSON](https://github.com/DaveGamble/cJSON),
  [fmt](https://github.com/fmtlib/fmt), [cpp-httplib](https://github.com/yhirose/cpp-httplib),
  [libhv](https://github.com/ithewei/libhv), [eventpp](https://github.com/wqking/eventpp),
  [miniaudio](https://github.com/mackron/miniaudio), [SimpleBLE](https://github.com/simpleble/simpleble),
  [C-Thread-Pool](https://github.com/Pithikos/C-Thread-Pool);
  earlier versions also carried [spdlog](https://github.com/gabime/spdlog),
  [RadioLib](https://github.com/jgromes/RadioLib) and [tinyalsa](https://github.com/tinyalsa/tinyalsa), which went
  with the upstream code we did not use (report 029)
- **System pieces used on the Pi**: [libinput](https://gitlab.freedesktop.org/libinput/libinput),
  [libxkbcommon](https://github.com/xkbcommon/libxkbcommon), [FreeType](https://gitlab.freedesktop.org/freetype/freetype),
  [NetworkManager](https://gitlab.freedesktop.org/NetworkManager/NetworkManager), [BlueZ](https://github.com/bluez/bluez),
  [systemd](https://github.com/systemd/systemd), [polkit](https://github.com/polkit-org/polkit),
  [PipeWire](https://gitlab.freedesktop.org/pipewire/pipewire) / PulseAudio (the sound server, `pactl`) and
  [alsa-utils](https://github.com/alsa-project/alsa-utils) (`amixer`)
- **Claude Code** by [Anthropic](https://github.com/anthropics/claude-code), which did the porting work with me

Thank you all for your contribution to open source, and for making it possible for hobbyists like me to build
and tinker with things like this.
<!-- branding-allow-end -->

## Licence

<!-- branding-allow-begin: licence notice -->
MIT, as the original ([`LICENSE`](LICENSE), copyright M5Stack Technology CO LTD); third-party components keep
their own licences ([`LICENSES/`](LICENSES/), [`docs/OPEN_SOURCE_COMPONENTS.md`](docs/OPEN_SOURCE_COMPONENTS.md)).
CyberdeckZero Launcher is not affiliated with or endorsed by M5Stack, CardputerZero, Waveshare or the Raspberry Pi
Foundation.

The compiled launcher program is MIT as well: the Settings menu tree, which used the GPL-3 `tree.hh` until 2026-10-13,
is now our own code (`ext_components/cp0_lvgl/include/cp0_tree.hpp`), so the GPL no longer applies to the program.
<!-- branding-allow-end -->
