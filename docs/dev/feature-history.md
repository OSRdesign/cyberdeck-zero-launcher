# Feature history

What arrived in which version, moved here from the [README](../../README.md) on 2026-11-30. Per release detail is in the `release-notes-<version>.md` files next to this page.

## Launcher

Since v0.8.8 a PDA profile turns the 4.3" DSI panel to portrait (480x800) with a handwriting band and a single-stroke handwriting alphabet you can train (Settings > System > Strokes training; see [the PDA profile](../PDA-PROFILE.md)); since v0.8.9 Settings > Screen > PDA mode turns it on for any screen where portrait fits, among them the 7-inch tablet, which then runs 800x1280 (see [Large screens: the tablet](../PDA-PROFILE.md#large-screens-the-tablet)). It has a full-screen terminal, a Calculator, Wi-Fi / Bluetooth / time settings (Network Time, a
time zone picker, the clock by hand), a PWM backlight, a fallback on-screen keyboard that shows only when no physical keyboard is present, a small
[app contract](../APP-CONTRACT.md) so apps can adapt to the screen too, and our own apps source
([cyberdeck-zero-apps](https://github.com/OSRdesign/cyberdeck-zero-apps)) offered by default in Settings > Apps.
Since v0.8.0 it also keeps apps open in the background, with a touch-first app switcher (see
[Multitasking](pi-port/port-internals.md#multitasking-rules-and-limits)).
Since v0.8.12 you can arrange the home grid (hold a tile 3 s, or press Ctrl+O on it, then move it; Settings > Launcher >
Reset app order goes back), and the status strip shows a terminal glyph while someone is connected over SSH (Settings >
System > SSH indicator). Since v0.8.13 Settings > Updates updates the launcher itself, and since v0.9.2 the system's apt
packages too (see [Updating the launcher](../../README.md#updating-the-launcher)). Since v0.10.5 Settings > Screen also sets the idle
dim level, the terminal text size and the screen size. For apps, the installer lets them mount removable drives without
a password (v0.10.3) and ships a helper with which an app adds a read-only SMB network share after asking for the sudo
password (v0.10.8).

## Multitasking (v0.8.0)

New in v0.8.0: a touch-first app switcher made for low-power boards. Up to 4 apps stay open; switching back to one
puts its last picture back at once and it carries on where it was.

- **Open the switcher ("Open apps"):** hold three fingers still on the screen for 1 s, anywhere, or long-press the
  clock / status strip for 0.5 s. With a keyboard: Alt+Tab (release Alt to switch), and Super goes to the home grid.
  The switcher shows a card per open app, **Home** and **Close all**.
- **Apps that support it** declare `X-Background=run` (keeps working while hidden: Mesh Hop, Serial Console) or
  `X-Background=freeze` (stopped while hidden, no CPU: RSS Reader, System Monitor) in their `.desktop` file
  ([app contract, section 13](../APP-CONTRACT.md#13-lifecycle-hidden-and-resumed-multitasking); the toolkit helper
  `cp0_app_lifecycle` in `cp0_lvgl` does the work). Apps that declare nothing are paused behind a **Close / Keep**
  sheet instead.
- A **green dot** on a home tile marks an app that is open in the background. When memory runs low the launcher
  closes the least recently used hidden app, and hidden apps are the first the kernel may kill.
- **Where it is on:** by default where the short side of the screen is 480 or more (the deck, the Pi 3A+ DSI, the
  Pi 4 B DSI, the Pi 5 with the HyperPixel or the 7-inch DSI panel, the HackBerry CM5, the FZ-M1 tablet); off on
  smaller ones (480x320, 320x170), where the launcher behaves as before. `APPLAUNCH_MULTITASK=0` in the launcher's
  environment turns it off, `=1` forces it on (how: [Pi port README](../../projects/APPLaunch/pizero2w/README.md#multitasking)).
- **Known limits:** the HackBerry CM5's touch reports at most two fingers, so there the switcher is Alt+Tab only, and
  Alt+Tab does nothing while an app without `X-Background` is in front; its first-run hint still says "Hold three
  fingers". viz1090 does not support multitasking and can hang on a three-finger touch (hold Esc 3 s closes it). Net
  Toolbox stays a legacy app (Close / Keep sheet).

## Settings > Apps

Settings > Apps shows the installed and the available version of each app (an update is marked in yellow, for
example `0.1.2>0.1.3`), with **Update** for one app and **Update all** when several have one. An upgraded app
keeps its tile where it was on the home grid (the order is stored in `~/.config/cardputerzero/config.json` as
`app_order`; an order you set yourself by moving tiles, since v0.8.12, is kept as `home_order` and wins); a new app goes last. Opening Settings > Apps **checks for updates by itself**: it shows the saved
lists at once and downloads again, in the background, every enabled source whose list is older than 10 minutes, with a
short line (`Checking for updates...`, `Up to date (just now)`, `Updated 3 min ago` or `Offline: showing the list from
2 h ago`, or `Updated just now (1 failed)` when one source did not answer); **Auto-check updates** (On / Off) at the
end of Sources turns this off (stored as `apps_auto_check` in `config.json`). **Sync my sources** (key `S`) stays the
forced refresh of every source. A sync
shows each source live (`waiting`, `syncing...`, `done` or a red `failed` with the reason), and installs, updates and
removals show the step and the seconds taken, then a plain success or failure message. Each app shows its description: a **Description** row on an installed app's list, and a
page with Description and **Install** before an available app is installed (the text is cut at 500 characters with
dots; the long documentation is the app's README in its repository). Since v0.9.2 **Available lists only the apps that
fit the screen** (the registry's `min_size`, a portrait screen judged turned; installed apps always stay listed), and an
app's page shows its Screen and Minimum size. Since v0.10.2 the libraries an app needs that are not on the board yet
are installed without apt's recommended packages, so an app lists everything it needs in `depends`. With a keyboard: `U` update all, `S` sync, `A` add a source, `D` remove a source,
plus the arrows, Enter, Esc and Del. The details are in [`docs/HOSTING-APPS.md`](../HOSTING-APPS.md).

## x86 PCs

**x86 PCs (amd64).** The same launcher also runs on x86_64 PCs with a touch panel, with no display server (report 028;
reference: the Panasonic FZ-M1 tablet): take `cyberdeckzero-launcher-<version>-amd64.tar.gz` (or build it with
`build.sh --arch amd64`) and run the same `sudo ./install.sh`. It needs glibc 2.38 or newer (Debian 13, Ubuntu 24.04
or later), NetworkManager and BlueZ installed by you, and changes no boot configuration. Every app of the apps repository has an amd64 package (16 today), so Settings > Apps lists them all. Since v0.8.1:
the tablet's battery (v0.8.3); every board detects its battery, brightness and sound at run time (v0.8.4); a status
feed apps can read (v0.8.5); sounds, notices and volume for apps through launcher.sock (v0.8.6); volume and brightness
buttons on devices that are not keyboards, and a double tap of the Windows key for the app switcher (v0.8.7); a portrait
PDA profile with handwriting input, and the Pi 4 B board profile (v0.8.8); Settings > Screen > PDA mode (Off / On rotate
left / On rotate right) on any screen where portrait fits (v0.8.9); the screen repaints at once after a wake from sleep
(v0.9.1); on the FZ-M1 the installer sets the power key, a short press suspends and a long press powers off (v0.10.7, not
yet tested on the tablet).
See [Install on a PC](../../projects/APPLaunch/pizero2w/README.md#install-on-a-pc-amd64).

## Updating (v0.8.13 and v0.9.2)

Since v0.8.13, **Settings > Updates** updates the launcher from the device:

- It checks GitHub's releases when you open the page and once a day in the background (a toast announces a new
  version once), and shows **What's new**: the release notes of every version you skipped.
- **Install** downloads the bundle with a progress bar, checks its sha256, asks for the sudo password, makes a backup
  and installs it with the options of the first install (recorded in `/etc/applaunch/install.conf`). If the new version
  does not start within 90 s, the old one is put back by itself. When the new version would change the board profile
  (`/etc/applaunch/board.conf`), the update stops and asks for `sudo ./install.sh` from the bundle by hand.
- Only release-channel builds offer the install; a development or test build shows the notes only.
- The first install of v0.8.13 over v0.8.12 or older is by hand (`sudo ./install.sh` from the bundle, as in Quick
  start); after that, Settings > Updates does it.
- On the desktop boards (the launcher started from the menu) the launcher restarts through exit status 76 and its
  systemd unit; on the other boards `install.sh` restarts the user service.

Since v0.9.2, **Settings > Updates > Packages** handles the system's apt updates:

- It lists the pending updates in groups: Safe to upgrade, Launcher libraries, Kernel, firmware and boot, and Needs the
  terminal. Refresh lists asks for the sudo password. The Store's own apps are never offered as Debian upgrades; the App
  updates row opens Settings > Apps > Installed.
- **Upgrade N packages** upgrades the safe set after a confirmation, with progress (Cancel works during the download)
  and a result page. The Launcher libraries switch is off by default. Kernel, firmware, bootloader and EEPROM updates
  stay in the terminal. It never reboots (it says when a reboot is advised), and it refuses on a battery under 50 %
  that is not charging, under-voltage, low disk space, held packages, or when apt would do more than the list shows.
- `install.sh` installs a small package, `cyberdeckzero-runtime`, that keeps apt from removing what the launcher needs
  (`uninstall.sh` removes it). Every long wait shows a box with a bar and an elapsed mm:ss timer.

What runs as root, where the logs and the backup are, and how to repair an interrupted update or package upgrade:
[Pi port README, Settings > Updates](pi-port/updates.md#settings--updates).

## Branches: main and small-screen

- **`main`** has no global minimum screen size (decision of 2026-11-12): the smallest screen an app needs is a
  requirement of that app (`min_size` in the registry, `X-MinSize` in its `.desktop` file), and Settings > Apps >
  Available lists only the apps that fit the screen. Since v0.9.4 main also runs 480x320 panels upright in PDA mode.
  Its apps are the built-in Settings, CLI, Quick controls, Python, SSH and Calculator, and from the apps repository Cassette, Deck
  Atlas, Home Assistant, Klondike Solitaire, Markdown Notes, Mesh Hop, Mine Field, mmWave Radar, Net Toolbox, Net
  Walk, RSS Reader, Serial Console, System Monitor, VHS, Vinyl and viz1090.
- **`small-screen`** (created at v0.8.13, commit 5ddd2e9f) is the long-lived fork for 480x320-only screens. It keeps
  the Store screen and the 320x170 apps that main removed after v0.8.13 (the Store tile, Snake, Tank, IP Panel). There
  is no release from it for now. Changes flow from main to it by cherry-pick only (never a merge, which would bring
  the removals), and a build from it carries a suffixed version (for example `0.8.13-ss.1`), so Settings > Updates
  never offers it a main release.
- The basic set (Settings, CLI, Python, SSH, Calculator) lives in both.

## What is in this repository

<!-- branding-allow-begin: derivation statement -->
- The launcher, derived from the CardputerZero launcher, with the Raspberry Pi port and everything since on top.
  Since 2026-10-22 the repository holds only the code CyberdeckZero uses: the upstream apps, demos, emulator,
  workflows, release scripts and documents, and the code for the upstream device's own hardware, were removed
  ([report 029](reports/029-upstream-decoupling.md)); the git history keeps them, and the upstream
  project itself is linked in the README's credits.
<!-- branding-allow-end -->
- **[`projects/APPLaunch/pizero2w/`](../../projects/APPLaunch/pizero2w/README.md)**: everything specific to the Raspberry
  Pi boards: what the port adds, how to build the bundle (`build.sh`), how to install it (`install.sh`), the panel
  configuration, udev / PolicyKit rules, and the known limits.
- [`NAMING.md`](../../NAMING.md): the product names, and the technical names inherited from upstream that stay
  (`APPLaunch`, `APPLAUNCH_*`, `cp0_`, the config and Store folders) and why.
