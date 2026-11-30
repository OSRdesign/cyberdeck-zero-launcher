# Pi port: boards, panels and profiles in detail

Moved here from the user guides on 2026-11-30 (release v0.10.12), so that the user pages stay short. File names without a folder are in `projects/APPLaunch/pizero2w/`. The user guide is [the Pi port README](../../../projects/APPLaunch/pizero2w/README.md).

## Boards: detection and profiles

`install.sh` detects the board from `/proc/device-tree/model`, the connected DRM connectors (`/sys/class/drm`) and
the framebuffers (`/sys/class/graphics`); a PC from `uname -m` (x86_64, no device tree) and DMI (`/sys/class/dmi/id`):

| Board | Detected by | Profile |
| --- | --- | --- |
| `zero2w`: Pi Zero 2 W deck, Waveshare 2.8" DPI | model contains "Zero 2", and no SPI panel (an SPI panel makes it `pi3a-luckfox35`, below) | none: `cyberdeckzero.service` alone, exactly as before (a stale generated profile is moved to `board.conf.bak`) |
| `pi3a-luckfox35`: Pi 3 Model A+ with the Luckfox 3.5" ST7796S SPI panel; also a Pi Zero 2 W with the Waveshare 3.5" RPi LCD (F) and a Pi 5 (or any other Raspberry Pi) with either panel (the same `mipi-dbi-spi` overlay; [Raspberry Pi: the 3.5" SPI panel](#raspberry-pi-the-35-spi-panel)) | a Raspberry Pi (a Pi 3A+, a Pi 5, a Pi 4B without its DSI panel, ...): connector `SPI-*` connected with mode 320x480, a 320x480 framebuffer named `panel-mipi-dbi*`, and no `DSI-*` / `DPI-*` connector connected as well (a Zero 2 W as well: the deck itself has no SPI panel, its 2.8" panel is a DPI one, so a Zero 2 W with none stays `zero2w`) | `/etc/applaunch/board.conf` (below); the deck's PWM backlight overlay is not added; a udev rule (`92-applaunch-backlight-gpio.rules`) lets the video group switch `backlight_gpio`. On a Zero 2 W the panel's own PWM backlight instead (brightness levels and `APPLAUNCH_DIM_PERCENT=10`, below). On a board that is not a Raspberry Pi (`--board pi3a-luckfox35`, or `--spi-panel waveshare35f` on an Orange Pi Zero 2W, [below](#orange-pi-zero-2w-the-35-spi-panel)) the backlight is what `/sys/class/backlight` has: one with levels (`max_brightness` above 1, `backlight_pwm` first) gives `APPLAUNCH_BACKLIGHT=sysfs:...`, `APPLAUNCH_DIM_PERCENT=10` and `92-applaunch-backlight-sysfs.rules`; the on/off `backlight_gpio` the `gpio:` line and its rule; none, no line (no brightness control) |
| `pi3a-wsdsi43`: Pi 3 Model A+ with an 800x480 DSI panel, the Waveshare 4.3" one (overlay `vc4-kms-dsi-waveshare-800x480`, see below); the 4.3", 5" and 7" panels look the same to software: for another size use `--screen-size` ([Screen size](#screen-size)) | model "Raspberry Pi 3 Model A Plus", connector `DSI-*` connected with mode 800x480, an 800x480 framebuffer named `vc4drmfb` (config.txt and the overlay's name are not looked at) | `board.conf`: `/dev/fb0`, `APPLAUNCH_LOGICAL=800x480`, `APPLAUNCH_ROTATE=0`, `APPLAUNCH_COMPAT_SCALE=2`, `APPLAUNCH_PANEL_MM=94x56` (to be confirmed with a ruler), touch `auto` / `buffer`, `APPLAUNCH_BACKLIGHT=sysfs:/sys/class/backlight/10-0045` (the overlay's backlight regulator, brightness levels; the only backlight device if that one is absent, none if there is none) with `APPLAUNCH_DIM_PERCENT=10` after it (no dim line without a backlight line) and a udev rule (`92-applaunch-backlight-sysfs.rules`) that lets the video group set it; config.txt is not edited (no PWM overlay), cmdline.txt gets `vt.global_cursor_default=0 consoleblank=0` only (no `fbcon=` argument) |
| `pi3a-wsdsi43-portrait`: the same board and panel turned to portrait, the PDA profile ([below](#pda-portrait-on-the-43-dsi-panel)) | never detected: only `--board pi3a-wsdsi43-portrait` (the panel must be there, as for `pi3a-wsdsi43`) | `board.conf`: as `pi3a-wsdsi43` but `APPLAUNCH_LOGICAL=480x800`, `APPLAUNCH_ROTATE=90`, `APPLAUNCH_PDA=1` (the writing zone) and no `APPLAUNCH_COMPAT_SCALE`; the same backlight line and rule, config.txt and cmdline.txt as `pi3a-wsdsi43` |
| `pi4b-dsi`: Pi 4 Model B with the Freenove 5" DSI panel (800x480, same family as the 4.3" one; for another size `--screen-size`) | model "Raspberry Pi 4 Model B", connector `DSI-*` connected with mode 800x480, an 800x480 framebuffer named `vc4drmfb` and the panel's backlight regulator `/sys/class/backlight/10-0045` (`rpi_panel_attiny_regulator`) | `board.conf`: as `pi3a-wsdsi43` (`/dev/fb0`, 800x480, rotate 0, compat scale 2, touch `auto` / `buffer`, `APPLAUNCH_BACKLIGHT=sysfs:/sys/class/backlight/10-0045` and its udev rule), with `APPLAUNCH_PANEL_MM=108x65` (a guess, to be checked with a ruler) and `APPLAUNCH_DIM_PERCENT=20` (10 % is black on this panel); config.txt is not edited (the tested board finds the panel with `display_auto_detect=1`), cmdline.txt gets the two console arguments only. Tip: this board logs undervoltage warnings with a weak supply; use the official 5.1 V 3 A one |
| `pi5-hyperpixel4`: Pi 5 with the Pimoroni HyperPixel 4" DPI panel | model "Raspberry Pi 5", connector `DPI-*` connected with mode 480x800, a 480x800 framebuffer named `drm-rp1-dpi*` | `board.conf`: that framebuffer, `APPLAUNCH_LOGICAL=800x480`, `APPLAUNCH_ROTATE=90`, touch `auto` / `buffer`; config.txt only with `--pwm-backlight` (below) |
| `pi5-dsi7`: Pi 5 with the official Raspberry Pi 7" Touch Display on the RP1 DSI port (800x480, same family as the Pi 4 B's panel; a desktop board when lightdm runs; for another size `--screen-size`) | model "Raspberry Pi 5", connector `DSI-*` connected with mode 800x480, an 800x480 framebuffer named `drm-rp1-dsi*` (`drm-rp1-dsidrmf`, 32 bpp; the HyperPixel's is `drm-rp1-dpi*`, so the two never overlap) and the panel's backlight regulator `/sys/class/backlight/10-0045` (`rpi_panel_attiny_regulator`) | `board.conf`: as `pi4b-dsi` (that framebuffer, 800x480, rotate 0, compat scale 2, touch `auto` / `buffer`: the panel's ft5x06 at i2c 10-0038, `APPLAUNCH_BACKLIGHT=sysfs:/sys/class/backlight/10-0045` and its udev rule) with `APPLAUNCH_PANEL_MM=154x86` (the display's active area) and `APPLAUNCH_DIM_PERCENT=20`; touch and brightness checked on the owner's board (2026-11-11). config.txt is not edited (the panel is found by `display_auto_detect=1`; no boot configuration lines on a desktop board, cmdline arguments only on an appliance one); `--pwm-backlight` is ignored (Pi 5 + HyperPixel only) |
| `hackberry-cm5`: HackBerry CM5 (720x720 DPI panel) | model "Compute Module 5", connector `DPI-*` connected with mode 720x720, a 720x720 framebuffer named `drm-rp1-dpi*` | `board.conf`: that framebuffer, `APPLAUNCH_LOGICAL=720x720`, `APPLAUNCH_ROTATE=0`, touch `auto` / `buffer` |
| `pc-<model>`: a PC (amd64 bundle), e.g. `pc-fzm1-2` (Panasonic FZ-M1 mk2) | x86_64 with no device tree, a framebuffer (the DRM driver's, `*drmfb`, first); `<model>` is the DMI product name in lower case | `board.conf`: `APPLAUNCH_DISPLAY=dpi-scaled`, that framebuffer, `APPLAUNCH_LOGICAL` = its size, `APPLAUNCH_ROTATE=0`, `APPLAUNCH_PANEL_MM` from the connected connector's EDID (eDP first; the detailed timing's mm, else the cm of the basic block), else a table of known models (FZM1-2: 150x93), else none (default density, large controls); touch `auto` / `buffer`; `APPLAUNCH_BACKLIGHT=sysfs:` the first backlight (`intel_backlight` first), `APPLAUNCH_DIM_PERCENT=10`, and its udev rule (no backlight: neither line); on a tablet (SMBIOS chassis 30 or 32, or a known tablet) `APPLAUNCH_KBD_IGNORE=bus:0011`; `APPLAUNCH_HIDE_TILES=app_Store`. No boot configuration (GRUB, kernel command line), no dtc |
| `generic-<W>x<H>`: a screen that has no profile (untested hardware) | only `--board generic`, or `--force` on an unknown board when exactly one panel is found (a connected DSI, DPI, SPI, eDP or LVDS connector whose mode is the size of a framebuffer); never on a PC | `board.conf` written from what was detected, see [My screen is not listed](#my-screen-is-not-listed) |
| anything else | - | none: the detected facts are printed and the install stops (`--force` installs a generic profile when one panel is found, else without a profile; the facts say when `--board generic` would find one). Run `tools/board-probe/probe-board.sh` on the board and send the report. A Pi 3A+ with both its panels connected is not guessed: choose with `--board`. With `--force`, the deck's PWM backlight overlay is added only on a model that is not one of the boards above (a Pi 3A+, Pi 4 B, Pi 5 or CM5 whose panel was not recognised keeps its config.txt) |

**Waveshare 4.3" DSI panel (`pi3a-wsdsi43`):** set up `/boot/firmware/config.txt` yourself before the install;
install.sh does not edit config.txt on this board. The panel needs the KMS driver and its own overlay:

```
dtoverlay=vc4-kms-v3d
dtoverlay=vc4-kms-dsi-waveshare-800x480
```

Do not use the generic `dtoverlay=vc4-kms-dsi-7inch`: it also lights this 4.3" panel, but the picture flickers and
shakes (from the boot on; a known kernel/firmware issue with this panel). Remove leftover lines of an earlier panel as
well, such as the SPI panel's overlay or an `fbcon=map:...,rotate:...` argument in cmdline.txt (install.sh never adds
an `fbcon=` argument). The detection does not depend on the overlay: it reads the DSI connector and the framebuffer.

### Screen size

The Waveshare 4.3", the Freenove 5" and the official 7" DSI panels give the software the same facts (the same ft5x06 touch,
the same `10-0045` backlight regulator, the same 800x480 framebuffer), so the installer cannot tell them apart: a Pi 3A+
with the Freenove 5" panel is detected as `pi3a-wsdsi43`, the 4.3" profile. The profile's size only sets the layout's
density (`APPLAUNCH_PANEL_MM`). The dry run and the install say so on every run that was given no size: *screen size
4.3"/5"/7" cannot be detected: assuming 4.3" (94x56 mm); for another size run again with --screen-size INCHES* (the
profile's own size is named: 4.3" for `pi3a-wsdsi43`, 5" for `pi4b-dsi`, 7" for `pi5-dsi7`; not in `--plan`, whose
lines are for Settings > Updates). When a hand-edited `/etc/applaunch/board.conf` is kept (no `--force`) the note says that this file decides the size
(its `APPLAUNCH_PANEL_MM`) and that `--screen-size` only applies when the profile is replaced with `--force`. Say which screen it is:

```
sudo ./install.sh --screen-size 5            # the Pi 3A+ with the Freenove 5" panel (the board is detected as before)
sudo ./install.sh --panel-mm 108x65          # or the visible area in mm, exactly (wins over --screen-size)
```

- **Inches are the diagonal**, 1.5 to 15, any decimal. `--screen-size` changes only the size line of `board.conf`
  (`APPLAUNCH_PANEL_MM`; a profile that has none, such as the HyperPixel's, gets one) and, for 5 on the DSI regulator's
  backlight, `APPLAUNCH_DIM_PERCENT=20` (10 % is black on the 5" panel). The board name, framebuffer, rotation, touch and
  the rest stay the profile's.
- **A re-install or update keeps your size.** A size given before (`screen_size=` / `panel_mm=` in `install.conf`) is
  applied again by a run without options. When `install.conf` has neither (it was deleted, restored without them, or
  rewritten by an older `install.sh`) and `board.conf` is the generated, unedited profile with a size other than the
  board's default, that `APPLAUNCH_PANEL_MM` is kept and recorded as `panel_mm=`. A hand-edited `board.conf` is always
  kept whole. A PC takes its size from the screen's EDID on every run. The profile still gets new lines of a
  later release; the previous file is kept as `board.conf.bak` when it is rewritten. Run the installer of the release you
  are updating to: a branch built before `--screen-size` existed rewrites `install.conf` without the size.
- **The formula**: width = diagonal x 25.4 x w / sqrt(w^2 + h^2) and height likewise, w and h the profile's landscape
  canvas, each rounded to the nearest mm (4 inch at 640x480: 81x61; 2.8 inch at 640x480: 57x43). The sizes the profiles
  already know keep their values, which differ from the formula by a millimetre or two: 4.3, 5 and 7 inch at 800x480
  (94x56, 108x65, 154x86; the 7" official panel's pixels are not square) and 3.5 inch at 480x320 (79x49). When the result
  is the profile's own size the profile is not touched.
- **The question**: run from a terminal, on a first install (no `screen_size=` in `/etc/applaunch/install.conf`), with a
  profile and without `--screen-size` or `--panel-mm`, `install.sh` asks once: "What is the screen's diagonal in inches?
  (for example 2.8, 3.5, 4.3, 5, 7; Enter = the profile's size, or unknown)". Enter keeps the profile's size; an unusable
  answer asks again (three tries, then the profile's size stays). It is never asked from a script, from Settings > Updates,
  with `--dry-run`, `--plan` or `--board-only`, on a PC (its size comes from the screen's EDID) or on the deck.
- **Kept**: the choice is recorded in `install.conf` (`screen_size=`, `panel_mm=`) and Settings > Updates runs `install.sh`
  again with it; a manual re-run without the options keeps it too. A hand-edited `board.conf` is still kept (`--force`
  replaces it, the old one stays as `board.conf.bak`): edit `APPLAUNCH_PANEL_MM` by hand there. `--dry-run` shows the size
  in use (`screen: panel size ... mm`); `--plan` prints `screen_size=`, `panel_mm=` and `panel_in_use=`.
- **The deck** (`zero2w`) has no profile, its 2.8" panel size is built in: the options are refused there.
- **In Settings** (since v0.10.5): Settings > Screen > Screen size picks the diagonal from a list (2.8, 3.5, 4.3, 5,
  5.5, 7, 8, 10.1 inches; "Auto (board profile)" clears the choice) on any board that has a profile, with the same formula
  and the same exceptions as above, and applies it at the next launcher start (the grey hint says so and shows the size in
  use and its source: installer, setting, board profile). It is stored in the launcher's user settings
  (`~/.config/cardputerzero/config.json`: `screen_diag`, `screen_mm`), not in `board.conf` or `install.conf`, so an update
  or a re-run of `install.sh` keeps it, and it wins over the size the installer wrote (`install.sh` writes the same
  `APPLAUNCH_PANEL_MM`). "Auto" clears only the setting: an installer-given size stays. No custom diagonal in Settings: use
  `--screen-size`.

### My screen is not listed

A screen that no profile describes works only as far as the hardware allows, and it is **untested hardware: at your own
risk**. In order:

1. **Light the panel at the system level.** Its overlay or driver in `/boot/firmware/config.txt` (and a reboot) so that a
   framebuffer exists and the console shows on it (`/dev/fb0`, `ls /sys/class/graphics`). The installer does not do this on
   an unknown board; see the panel's own documentation (the kernel's `vc4-kms-dsi-*`, `mipi-dbi-spi` and `vc4-kms-dpi-*`
   overlays are the usual ones). `sudo ./install.sh --dry-run` prints what it detects (connectors, framebuffers, touch,
   backlight).
2. **Install with the generic profile**: `sudo ./install.sh --board generic --screen-size <inches>` (the diagonal of the
   visible area). `--board generic` writes `/etc/applaunch/board.conf` from the detected facts: `APPLAUNCH_FB` the panel's
   framebuffer (the one connected DSI, DPI, SPI, eDP or LVDS connector's, else the only framebuffer there is);
   `APPLAUNCH_LOGICAL` the framebuffer's landscape size (a portrait buffer such as 480x800 gives 800x480 with
   `APPLAUNCH_ROTATE=90`, as the HyperPixel 4 profile does); `APPLAUNCH_COMPAT_SCALE` 1 below 640 px wide, else 2; touch
   `auto` / `buffer`; the backlight as the DSI profiles find it (the `10-0045` regulator or the only backlight device; an
   on/off `backlight_gpio` as on/off); `APPLAUNCH_BOARD=generic-<W>x<H>`; `APPLAUNCH_PANEL_MM` from `--screen-size` (without
   it no size line: the launcher's default density, large controls). It prints what it assumed and asks you to send the
   probe report. A board where the facts are not clear (two panels, none) is refused with the facts; a PC has its own
   profile. Or use the profile of the nearest known board with `--board NAME --screen-size <inches>` (for a panel of the
   same family).
3. **Check it.** The home grid, the touch (does a tap land where you tap?) and the rotation. Edit
   `/etc/applaunch/board.conf` by hand (the keys are listed at the top of `ext_components/cp0_lvgl/src/cp0/cp0_lvgl_dpi_scaled.c`:
   rotation `APPLAUNCH_ROTATE`, canvas `APPLAUNCH_LOGICAL`, touch `APPLAUNCH_TOUCH_*`, backlight `APPLAUNCH_BACKLIGHT`), then
   restart the launcher (`systemctl --user restart cyberdeckzero.service`, or reboot). A hand-edited `board.conf` is kept by
   later installs and updates.
4. **Send the probe report**: run `tools/board-probe/probe-board.sh` on the board and send the output, so that a profile
   (and the detection) can be added for it.

### Orange Pi Zero 2W: the 3.5" SPI panel

The Waveshare 3.5" RPi LCD (F) (ST7796S 320x480 on SPI, Goodix GT911 touch on I2C, the same panel as zero8's) plugged
straight on the 40-pin header of an **Allwinner H616 / H618 board with Armbian** (tested: Orange Pi Zero 2W, Armbian
26.11, kernel 6.18.64-current-sunxi64; the board has no `config.txt`, its overlays load from `/boot/armbianEnv.txt`).
Opt-in, never detected:

```
sudo ./install.sh --spi-panel waveshare35f                          # on/off backlight
sudo ./install.sh --spi-panel waveshare35f --soft-pwm-backlight     # 10 brightness levels (software PWM)
sudo reboot
```

What it does (the board's hand-made, tested set-up of 2026-11-21, made repeatable; the files are in the bundle,
`payload/panels/waveshare35f/`, with a README of their origin and licences):

- `/lib/firmware/st7796s.bin`: the panel's init sequence (Waveshare's file; install.sh checks its sha256 `17204e39...`
  and refuses a bundle with another one);
- `/etc/modules-load.d/spi35.conf`: `panel-mipi-dbi` (with `--soft-pwm-backlight` also `pwm-gpio.conf`: `pwm-gpio`);
- `/boot/overlay-user/spi35-st7796s.dtbo`, compiled with `dtc -@` from the bundle's overlay: the panel on SPI1 (48 MHz,
  about 46 MHz real), the touch on I2C1, the backlight on header pin 12. Pin 12 (PI1) has no hardware PWM on the H618,
  so by default it is an on/off `gpio-backlight` (`backlight_gpio`); `--soft-pwm-backlight` makes it a `pwm-backlight`
  (`backlight_pwm`, 10 levels at 2 kHz) on the software PWM driver `pwm-gpio`, built with DKMS from the bundle's copy of
  Linux 6.18 `drivers/pwm/pwm-gpio.c` (Armbian's kernel has `CONFIG_PWM_GPIO` off);
- always the **DKMS module `drm-mipi-dbi-chunk`**: the kernel's own `drm_mipi_dbi.c` with each SPI transfer capped at
  64 KiB (`chunk.patch`, one line). The H618's SPI DMA cannot reach RAM above 4 GB, so on a 4 GB board the frame goes
  through swiotlb, whose segments hold 256 KiB at most: the 307200-byte frame failed ("swiotlb buffer is full", "Failed
  to update display -5"). The earlier workaround, `mem=3072M` on the kernel command line, cost 1 GB of RAM: install.sh
  **never** sets `mem=` (it only notes one it finds in `extraargs`, and leaves it). The source must match the running
  kernel, so install.sh fetches `drivers/gpu/drm/drm_mipi_dbi.c` of the kernel's upstream tag (`v6.18.64` for
  `6.18.64-current-sunxi64`, `v6.18` for 6.18.0) as a plain file from git.kernel.org (https), checks it has the line the
  patch changes, applies the patch and builds it; only when the module is not installed for the running kernel yet, so
  a re-run needs no network. `dkms.conf` gets `BUILD_EXCLUSIVE_KERNEL` for that kernel series: DKMS rebuilds the module
  for kernel updates of the same series (6.18.x) and skips another one, where the kernel's own module loads again (the
  panel then fails as before): run `install.sh --spi-panel waveshare35f` again after such an update, it fetches the new
  source;
- the packages DKMS needs, when missing: `dkms gcc make libc6-dev patch` and the headers of the running kernel
  (`linux-headers-<flavour>`, `linux-headers-current-sunxi64` here); `/lib/modules/<release>/build` must then exist (the
  archive's headers can be newer than the running kernel: update the kernel, reboot, run again);
- `user_overlays=spi35-st7796s` in `/boot/armbianEnv.txt` (a copy `armbianEnv.txt.bak-<date>` first; other user overlays
  stay on their line; nothing when it is there already);
- the `pi3a-luckfox35` profile ([Boards](#boards-detection-and-profiles)) with the backlight that overlay brings (on/off: the `gpio:` line;
  `--soft-pwm-backlight`: `sysfs:/sys/class/backlight/backlight_pwm` and `APPLAUNCH_DIM_PERCENT=10`) and its udev rule.
  Before the reboot the panel's framebuffer does not exist yet: without an HDMI monitor at boot sun4i-drm makes no
  framebuffer, so the panel will be the only one, `/dev/fb0`; when a framebuffer is there now (a monitor was connected at
  boot) the panel comes after it (`/dev/fb1`), and booting later without the monitor moves it to `/dev/fb0`: run
  `install.sh` again then (Settings > Updates does too, with `--board pi3a-luckfox35` from `install.conf`): it finds
  the panel and updates the profile;
- **reboot needed**: the launcher is enabled but not started before it.

Every step that can fail (the packages, the headers, the download, the patch, `dtc`, a DKMS build) runs before any file
of the panel is put in place, and before the launcher's files: a failure takes off the DKMS modules this run added and
stops with a clear message, nothing of the panel changed (packages apt installed stay). A second run changes nothing
and asks for no reboot. `--dry-run` prints the whole plan (the URL, the `armbianEnv.txt` line, the foreseen
framebuffer). Refused, with nothing changed, on `luckfox35` (a Raspberry Pi's name: there the same panel is set up in
`config.txt`, [below](#raspberry-pi-the-35-spi-panel)), on another SoC, without `/boot/armbianEnv.txt`, or with a kernel release that is not `<version>-<flavour>`. Undo by hand:
take `spi35-st7796s` out of `user_overlays=` (or put the `.bak-<date>` file back), `sudo dkms remove
drm-mipi-dbi-chunk/1.0 --all` (and `pwm-gpio/1.0`), remove the two files in `/etc/modules-load.d`, reboot;
on a board installed before v0.10.9 (no record in `install.conf`) `uninstall.sh` does not touch them; from v0.10.9 on it
undoes what the record names (below).

**Undo.** `./uninstall.sh` removes only what `install.conf` records as made by `install.sh --spi-panel waveshare35f`
(`spi_armbian_files=`, `spi_armbian_dkms=`, `spi_armbian_env=`; each name is checked against a fixed list): `"spi35-st7796s"` taken off the
last `user_overlays=` line of `/boot/armbianEnv.txt` (the line goes too when `install.sh` wrote it; a timestamped
`armbianEnv.txt.bak-uninstall-<time>` first), `/lib/firmware/st7796s.bin`, `/etc/modules-load.d/spi35.conf` (and `pwm-gpio.conf`),
`/boot/overlay-user/spi35-st7796s.dtbo` (each only when `install.sh` created it and, for the first three, it is still unchanged), and
the DKMS modules `drm-mipi-dbi-chunk` and `pwm-gpio` it built (`dkms remove --all`, their `/usr/src` folders), then a reboot is needed.
A file that was there before `install.sh`, a panel set up by hand (no `install.conf`) and the packages (`dkms`, the kernel headers,
...) stay. `--no-boot-config` leaves all of it; `--dry-run` prints it. The `armbianEnv.txt.bak-<date>` of `install.sh` stays.

### Raspberry Pi: the 3.5" SPI panel

The same panel family as the Orange Pi's section above, on a **Raspberry Pi**: the Luckfox 3.5" RPi LCD (CTP) and the
Waveshare 3.5" RPi LCD (F) (ST7796S 320x480 on SPI0 CE0, Goodix GT911 touch on I2C 0x5d; DC GPIO22, reset GPIO27,
backlight GPIO18, touch interrupt GPIO4, touch reset GPIO17). Tested by hand on a **Pi 5** (Raspberry Pi OS trixie,
kernel 6.18, labwc + lightdm desktop): screen, touch, launcher and 15-step brightness. Since v0.10.7 the set-up is
`install.sh --spi-panel luckfox35` (`waveshare35f` is accepted as a name too: the same panel family):

```
sudo ./install.sh --spi-panel luckfox35 --dry-run    # the plan: the init file, the exact config.txt lines
sudo ./install.sh --spi-panel luckfox35              # then: sudo reboot
sudo ./install.sh                                    # after the reboot, once: the profile finds the panel's framebuffer
```

What it does (a whole install; refused with a clear message, nothing changed, with `--board-only` or `--no-boot-config`,
and on anything that is not a Raspberry Pi with `/boot/firmware/config.txt`; `--soft-pwm-backlight` is the Orange Pi's):

- puts the panel's init sequence in `/lib/firmware/st7796s.bin` (Waveshare's file, checked by its sha256
  `17204e39cce35fba857ad2dff14243e1d3a958c4dac00283f8df9b7ad5147cc7`; Luckfox's is byte-identical; it ships in the
  bundle's `panels/waveshare35f/`);
- **edits `/boot/firmware/config.txt`**, also on a desktop board: the option is explicit, so unlike the automatic
  backlight change below it is made there too. A copy goes to `config.txt.bak-applaunch-spipanel` (once, before the first
  change) and this block is appended to the `[all]` section (an `[all]` line goes in front of it when the file's last
  section is another one). The marker lines are what `uninstall.sh` looks for:

  ```
  # >>> cyberdeckzero spi panel
  dtparam=spi=on
  dtparam=i2c_arm=on
  dtoverlay=mipi-dbi-spi,spi0-0,speed=48000000
  dtparam=compatible=st7796s\0panel-mipi-dbi-spi
  dtparam=width=320,height=480,width-mm=49,height-mm=79
  dtparam=reset-gpio=27,dc-gpio=22
  dtparam=backlight-pwm
  dtparam=backlight-pwm-chan=2
  dtoverlay=goodix,addr=0x5d
  # <<< cyberdeckzero spi panel
  ```

  (`\0` is a literal backslash and zero in the file.) `dtparam=spi=on`, `dtparam=i2c_arm=on` and the goodix overlay are
  left out when `config.txt` has such a line already. A `config.txt` that already has a `dtoverlay=mipi-dbi-spi` line
  that install.sh did not write (a hand-made set-up) is left as it is: nothing is added, the profile is still written.
  A second run adds nothing;
- **the backlight by model**: a Zero 2 W and a Pi 5 get the PWM backlight (`dtparam=backlight-pwm`, 16 levels at
  `/sys/class/backlight/backlight_pwm`); every other model the on/off one (`backlight-gpio=18` on the `reset-gpio` line,
  `backlight_gpio`), because the Pi 3A+'s PWM0 is the headphone jack's;
- **a Pi 5 needs `dtparam=backlight-pwm-chan=2`.** GPIO18 is RP1 PWM0 channel 2 there; the overlay's default channel 0
  binds the wrong one and brightness does nothing. A Zero 2 W's default channel 0 is right (no channel line). The
  installer writes the channel line on a Pi 5 and warns when a `config.txt` has `backlight-pwm` without it;
- writes the `pi3a-luckfox35` profile (`APPLAUNCH_BACKLIGHT=sysfs:/sys/class/backlight/backlight_pwm` and the dim level
  10 for the PWM backlight) and its udev rule, records `spi_panel=` and `spi_fw_added=1` (the init file was put there by
  this install) in `/etc/applaunch/install.conf`, asks for a **reboot** (the launcher is not started before it) and keeps
  the profile for Settings > Updates through `board=pi3a-luckfox35`. The panel's framebuffer does not exist before the
  reboot: the profile names the one foreseen (`/dev/fb0` when there is none now), and `sudo ./install.sh` after the
  reboot finds the panel and corrects it when the foreseen number was wrong (a desktop with an HDMI framebuffer).

**Detection without `--board`.** A Raspberry Pi of any model (a Pi 3A+ as before; a Zero 2 W too: without an SPI panel it is the deck) with a connected `SPI-*` connector at 320x480 and a 320x480
framebuffer named `panel-mipi-dbi*` is `pi3a-luckfox35`. A Pi 5 with HDMI connected is fine; another panel (a connected
`DSI-*` or `DPI-*` connector) makes the detection refuse to guess: choose with `--board`.

**The backlight of an existing config.txt** (set up by hand, as on the owner's Pi 5): `backlight-pwm` with or without the
`-chan=` line is read as PWM (the profile names `backlight_pwm`); `backlight-gpio=18` on a whole install on an
appliance board is converted to PWM as before (on a Pi 5 with the channel line too), on the same conditions as the Zero 2
W. On a **desktop board** a whole install leaves `config.txt` alone (the dry run says so and names this option): to get
the PWM backlight there, run `--spi-panel luckfox35`, which edits `config.txt` because you asked.

**Undo.** `./uninstall.sh` removes the block between the two marker lines (a timestamped `config.txt.bak-uninstall-<time>`
first, then a reboot) and `/lib/firmware/st7796s.bin` when `install.conf` says install.sh put it there and the file is
still Waveshare's, unless `config.txt` still has a `dtoverlay=mipi-dbi-spi` line of its own. A hand-made block (no
markers) is never touched, nor a block with only one marker line. `--no-boot-config` leaves both. `--dry-run` prints it.
`config.txt.bak-applaunch-spipanel` stays. By hand: delete the lines between the markers and reboot.

### PDA: portrait on the 4.3" DSI panel

The PDA profile (report 038, phases S2 and S3; `docs/dev/reports/040-pda-s2.md`, `041-pda-s3.md`) shows the launcher in portrait on the Pi 3A+
with the Waveshare 4.3" DSI panel: 480x800 at 8.5 px/mm, held upright like a PDA. It is never detected (the same
panel is `pi3a-wsdsi43`, landscape, when install.sh detects it): choose it with

```
sudo ./install.sh --board pi3a-wsdsi43-portrait        # the whole install, or
sudo ./install.sh --board pi3a-wsdsi43-portrait --board-only   # only board.conf (and the backlight rule)
systemctl --user restart cyberdeckzero.service
```

- **Which side up:** `APPLAUNCH_ROTATE=90` puts the panel's right edge (as it sits in landscape) at the top: turn the
  device a quarter turn counter-clockwise from landscape. For the other side up (the cable on the other side), edit
  `/etc/applaunch/board.conf` to `APPLAUNCH_ROTATE=270` and restart the launcher; touch follows either way (`buffer`).
  A later `install.sh --board pi3a-wsdsi43-portrait` keeps the edited file (`--force` puts 90 back, the old file kept as
  `board.conf.bak`).
- **Pass `--board pi3a-wsdsi43-portrait` every time you run install.sh** (an update from a new bundle too): without it
  install.sh detects `pi3a-wsdsi43` and replaces a generated portrait profile with the landscape one (the portrait one
  is kept as `board.conf.bak`). A hand-edited `board.conf` is kept either way.
- **Back to landscape:** `sudo ./install.sh --board-only` (detects `pi3a-wsdsi43`), then restart the launcher.

What works in this phase:

- the home grid (3 columns), Settings, the dialogs, lists, the switcher and the terminal on the 480x800 canvas; the
  status strip is drawn smaller (the Compact scale, 230 px) so the page titles have room;
- multitasking: on, as on the deck (the rule is now "the short side is at least 480");
- terminal apps (`Terminal=true`); stock (compat) apps that are not terminals are hidden on a portrait screen (below);
- fullscreen apps (Mesh Hop, RSS Reader, Net Toolbox, System Monitor, Serial Console, viz1090 ...) are shown and run
  **turned**: full screen in landscape 800x480 (the panel's own orientation, rotate 0; rotate 180 with
  `APPLAUNCH_ROTATE=270`), and you turn the device while they run. They need no change: the launcher gives each one the
  landscape canvas on its command line (docs/APP-CONTRACT.md, section 3, "Portrait launcher"). An app that declares
  `X-Portrait` gets the portrait canvas instead;
- text: the **writing zone** at the bottom of the screen (report 041, 042; `APPLAUNCH_PDA=1` in the profile), with
  Settings > System > On-screen keyboard on **Handwriting + keyboard** (this profile's default, offered here only). It
  comes up where the fallback on-screen keyboard would (a text field or a terminal page wants input, no physical
  keyboard) and goes away after: a strip with Keyb, Tab, Ctrl, Alt, the arrows and Enter (Ctrl and Alt act on the next
  key or character, a double tap locks them) on top of the letters box (left) and the digits box (right), where you
  write with a pen or a finger, one stroke per character (the Strokes alphabet, `tools/strokes/README.md`). **Keyb**
  puts the standard on-screen keyboard in the band's place (exact typing: a sudo password in the terminal), for the
  following fields too, until the **cross** at the right of its top row brings the band back. Home and the switcher are
  the multitasking gestures (three fingers, a hold on the clock). A Bluetooth or USB keyboard works as everywhere (band
  and keyboard hidden). Auto: the standard on-screen keyboard only when no physical keyboard is present, no band; On:
  the standard keyboard for every text field, a physical keyboard or not, no band.
  A landscape app run turned has no zone: its own rule applies (a keyboard, else its own on-screen keyboard).
  `APPLAUNCH_PDA=0` in `/etc/applaunch/board.conf` shows the portrait launcher without the zone (the fallback keyboard
  then). Settings > System > Strokes training (report 042) learns the owner's own strokes;
  `APPLAUNCH_STROKES_LOG=/home/<user>/strokes.txt` added to `/etc/applaunch/board.conf` records every stroke written
  (for tuning the recogniser, report 041).
- the portrait profile still lists the keys of the old fixed-pixel tiles (`APPLAUNCH_HIDE_TILES=app_IP_Panel,app_Game,app_Tank,app_Store`):
  IP Panel, Snake, Tank and the Store tile are gone from this branch (they live on `small-screen`), so the keys name no
  tile and are ignored (the profile text stays as it is: it is checksummed, see install.sh). Desktop apps that are neither fullscreen
  nor a terminal (fixed-pixel 320x170 apps, as LAN Scan and Wi-Fi Survey were) are not listed on a portrait launcher at all
  (docs/APP-CONTRACT.md, section 3); responsive fullscreen apps and the terminal apps are;
- the number pad of the on-screen keyboard is the full width of the key area on a portrait canvas (keys about 148 px,
  digits at 26 px).

Not yet:

- a turned app hidden behind the switcher shows its dimmed frame sideways;
- long page titles can still be cut with dots beside the narrower strip (some pages have had a shorter title since).

The Pi 5 + HyperPixel 4 and HackBerry values are the ones `tools/boards/board.py test-start` used on those boards.
Their panels' size in mm is not measured yet (task 014), so their profiles have no `APPLAUNCH_PANEL_MM` and the layout
uses its default density; `pi5-dsi7` writes `APPLAUNCH_PANEL_MM=154x86` (the display's active area). These boards
(the Pi 5 with either panel, and the HackBerry) normally run the Raspberry Pi OS desktop: they then get the desktop variant
([Desktop boards](install-internals.md#desktop-boards-detail)); on a Lite image they are installed like the deck.

**Pi 5 + HyperPixel 4: brightness levels (`--pwm-backlight`, optional; report 030, c-4, not yet tested on the
board).** The HyperPixel overlay drives the backlight (GPIO19) with `gpio-backlight`: on or off only, so Settings
offers On / Off. `sudo ./install.sh --pwm-backlight` turns it into a PWM backlight with 10 levels; a plain install never
does (and `--no-boot-config` wins over it). On this board only, on the appliance and the desktop variant alike, it:

- builds `/boot/firmware/overlays/hyperpixel4-pwm-backlight.dtbo` from `hyperpixel4-pwm-backlight.dts` with `dtc`;
- copies `config.txt` to `config.txt.bak-applaunch` (once) and adds `dtoverlay=hyperpixel4-pwm-backlight` right after
  the `dtoverlay=vc4-kms-dpi-hyperpixel4...` line (it changes the backlight that overlay adds, so it must come after
  it; without that line nothing is done);
- asks for a reboot.

The overlay keeps the HyperPixel overlay's `backlight` node (the panel driver waits for that node's backlight) and makes
it a `pwm-backlight` on the RP1 hardware PWM0, channel 3 (GPIO19's alternate function), 10 kHz, levels 0..10
(`/sys/class/backlight/backlight`, `max_brightness` 10). Measured on the panel: 1 % duty is black, 2 % is dim and readable, and
the backlight is near full from about 15 %, so levels 1 to 9 run from 2 % to 14 % and level 10 is 100 % (it looks like level 9) (the table is in the `.dts`). A coil whine may be heard at
low levels. The profile needs no line: the launcher finds the levels by itself (as on the deck), and Raspberry Pi OS's
`60-backlight.rules` already lets the video group set the brightness. `uninstall.sh` removes the line and the overlay.

Revert by hand: delete the line `dtoverlay=hyperpixel4-pwm-backlight` from `/boot/firmware/config.txt` (or copy
`config.txt.bak-applaunch` back if nothing else changed since), `sudo rm /boot/firmware/overlays/hyperpixel4-pwm-backlight.dtbo`,
`sudo reboot`: the on/off `gpio-backlight` is back. If the panel stays dark after the reboot, take the SD card to another
computer and remove the line from `config.txt` on its boot partition.

**3.5" SPI panel on a Zero 2 W: brightness levels (`pi3a-luckfox35`, by default; tested by hand on zero8 with the
Waveshare 3.5" RPi LCD (F)).** The panel's overlay drives its backlight pin GPIO18 on or off
(`dtparam=...,backlight-gpio=18`: the `backlight_gpio` device), so Settings offered On / Off 10 s. The same stock
`mipi-dbi-spi` overlay has a `backlight-pwm` parameter: a kernel `pwm-backlight` on the hardware PWM0 of GPIO18 (5 kHz,
16 levels: `/sys/class/backlight/backlight_pwm`, `max_brightness` 15). On a Zero 2 W, whose PWM0 has no other user, a
whole install sets it up without any option:

- copies `config.txt` to `config.txt.bak-applaunch` (once), takes `backlight-gpio=18` off its line and adds
  `dtparam=backlight-pwm` on the next line (a `dtparam` applies to the last overlay loaded: it stays before the next
  `dtoverlay=` line, the touch panel's);
- writes `APPLAUNCH_BACKLIGHT=sysfs:/sys/class/backlight/backlight_pwm` and `APPLAUNCH_DIM_PERCENT=10` in `board.conf`
  (the only lines that differ from the on/off profile) and the udev rule `92-applaunch-backlight-sysfs.rules` for it;
- asks for a reboot: until then the on/off device is still the one there, and Settings > Screen > Brightness cannot set
  the panel.

After the reboot Brightness has the 10 steps, the idle clock dims (`APPLAUNCH_DIM_PERCENT`, default 10 %: level 1 of 15)
and the level comes back at start-up. A second run changes nothing. The on/off backlight stays (the output says why)
with `--no-boot-config`, with `--board-only` (a whole install does it), on a desktop board, when `config.txt` has no
`dtoverlay=mipi-dbi-spi` with `backlight-gpio=18` (another pin, two such overlays, both parameters), and when
`board.conf` was edited by hand: the kept file names its own backlight, so `config.txt` is kept as well (`--force` writes
both, the old `board.conf` kept as `board.conf.bak`). A `config.txt` that already has `dtparam=backlight-pwm` (an
earlier run, a hand edit) is left as it is and gets the PWM line in the profile, on any model. `--pwm-backlight` is not
needed (it is ignored here).

- **Pi 3A+:** keeps the on/off backlight. Its PWM0 is the 3.5 mm jack's, which `backlight-pwm` turns off
  (`snd_bcm2835.enable_headphones=0`), and its panel's backlight wiring is not tested.
- **Updates:** a board with the on/off profile an earlier release generated gets the new profile from
  `sudo ./install.sh --board pi3a-luckfox35` run by hand (the old one kept as `board.conf.bak`; it asks for the reboot).
  Settings > Updates does not do it: it stops there ("it would change /etc/applaunch/board.conf"). A board changed by
  hand already (both files, as zero8 was) updates as before, with nothing changed in either file.
- **Revert by hand:** in `/boot/firmware/config.txt` replace the line `dtparam=backlight-pwm` with
  `dtparam=backlight-gpio=18` (or copy `config.txt.bak-applaunch` back if nothing else changed since), run
  `sudo ./install.sh --board pi3a-luckfox35 --no-boot-config` (the on/off profile; the option is recorded, so updates keep
  it), `sudo reboot`. `uninstall.sh` leaves `dtparam=backlight-pwm` in `config.txt`: it is the stock overlay's own
  parameter, and without the launcher the panel stays lit (the kernel's default level 15, full).

The profile is a systemd `EnvironmentFile` (`EnvironmentFile=-/etc/applaunch/board.conf` in `cyberdeckzero.service`,
`-` = optional). systemd lets its values override the service's `Environment=` lines, so the deck's values
(`/dev/fb0`, rotation 0, touch swap/invert) stay in the service and a profile replaces the ones it names:

```
APPLAUNCH_BOARD=pi3a-luckfox35       # label, logged at start, shown in Settings > About
APPLAUNCH_FB=/dev/fb1                # framebuffer device (default /dev/fb0); install.sh writes the detected one
APPLAUNCH_LOGICAL=480x320            # landscape canvas the UI draws on (default 640x480)
APPLAUNCH_ROTATE=90                  # 0|90|180|270 clockwise pre-rotation into the buffer (default 0)
APPLAUNCH_COMPAT_SCALE=1             # 1 or 2: scale of the 320x170 legacy-app window (default 2)
APPLAUNCH_TOUCH_DEV=auto             # auto = pick by capability, or /dev/input/eventN
APPLAUNCH_TOUCH_ORIENT=buffer        # buffer = device axes follow the framebuffer; legacy = SWAP_XY/INVERT_* env (default legacy)
APPLAUNCH_BACKLIGHT=gpio:/sys/class/backlight/backlight_gpio   # gpio:<dir> on/off | sysfs:<dir> levels | none; unset: detected
APPLAUNCH_GAUGE=max17048:/dev/i2c-15:0x36   # battery fuel gauge read over i2c-dev when the kernel has no battery; auto = the bus of the touch controller
APPLAUNCH_KBD_IGNORE=bus:0011        # keyboards that do not count as connected (names, bus:XXXX; drop:... = not read either)
APPLAUNCH_HIDE_TILES=app_Python      # home tiles hidden by default (Settings > Launcher can show them)
APPLAUNCH_DIM_PERCENT=20             # idle dim level (screensaver, idle dim), percent of the backlight: 1..100 (default 10); Settings > Screen > Idle dim level overrides it
```

`APPLAUNCH_BACKLIGHT=sysfs:<dir>` (since x-b; before, it fell back to `/sys/class/backlight/backlight`) writes
`<dir>/brightness` in levels from 0 to `<dir>/max_brightness`: the Settings slider (10 % steps, never under 10 %),
the hotkeys, the screensaver's dim and the sleep / wake all use it. The dim goes to `APPLAUNCH_DIM_PERCENT` of
the maximum (an integer 1..100; unset or anything else: 10 %). Every profile with an `APPLAUNCH_BACKLIGHT=sysfs:` line
writes it out: 10 (`pi3a-wsdsi43`, `pi3a-wsdsi43-portrait`, `pi3a-luckfox35` with the PWM backlight, `pc-*`), except
`pi4b-dsi` and `pi5-dsi7`, which write 20 (the Freenove 5" panel is black at 10 %; the 7" panel is the same family);
they write it even without their backlight line. The on/off and no-backlight profiles (`pi3a-luckfox35` on/off, `pi5-hyperpixel4`, `hackberry-cm5`; the deck has no
profile) have no dim line: there is no level to dim to (on the deck and a Pi 5 with `--pwm-backlight` the launcher
detects the levels and uses the default 10). A board whose profile an earlier release generated without the line gets
it from `install.sh` run by hand (the old file kept as `board.conf.bak`); Settings > Updates stops there ("it would
change /etc/applaunch/board.conf"), and a hand-edited profile is kept. Without the line (the deck, the Pi 5 + HyperPixel 4, the
HackBerry) the launcher detects the backlight (report 030): the kernel's preferred device of `/sys/class/backlight`
(firmware, then platform, then raw); `max_brightness` 1 is on / off only (the Pi 5 HyperPixel's `gpio-backlight`:
Brightness offers On / Off 10 s), more is levels (the deck's PWM `backlight`, exactly as before), no device is no
backlight (no Brightness row). `APPLAUNCH_BACKLIGHT=none` says the board has no backlight to drive although a device
exists. `APPLAUNCH_HINT_BATTERY`, `APPLAUNCH_HINT_BACKLIGHT` (`button`) and `APPLAUNCH_HINT_SOUND`
(`bluetooth:<speaker>`) name hardware a board has but that is not set up: Settings then shows a read-only row with the
reason instead of nothing (the HackBerry profile writes `button` and `bluetooth:XWF-M18-M28-M38`).
`APPLAUNCH_GAUGE=max17048:<i2c-dev path or auto>:<address>` (report 030, C5) reads a MAX17048 fuel gauge over i2c-dev, only
when `/sys/class/power_supply` has no battery: percent, voltage and the charging direction (the HackBerry profile writes
`max17048:auto:0x36`; the user needs the `i2c` group, which install.sh adds on that board). `APPLAUNCH_KBD_IGNORE` is a comma list of device
names exactly as `/proc/bus/input/devices` prints them and `bus:XXXX` entries (hex: `bus:0011` = the i8042
keyboard of a laptop or tablet). A listed keyboard is still read (its keys work: a tablet's buttons, a keyboard
dock), but it does not count as "a keyboard is connected", so the on-screen keyboard shows when no other keyboard is
there; an entry prefixed `drop:` (`drop:<name>`, `drop:bus:XXXX`) is not read at all (a barcode scanner that must
not type into the launcher).

The `pi3a-luckfox35`, `pi3a-wsdsi43`, `pi4b-dsi` and `pi5-dsi7` profiles also set `LV_LINUX_FBDEV_DEVICE` to the same framebuffer and
`APPLAUNCH_TOUCH_SWAP_XY/INVERT_X/INVERT_Y=0`, so the deck's touch axes from the service do not apply.

- **Force a profile:** `sudo ./install.sh --board pi3a-luckfox35` (or `pi3a-wsdsi43`, `pi3a-wsdsi43-portrait`,
  `pi4b-dsi`, `pi5-hyperpixel4`, `pi5-dsi7`, `hackberry-cm5`; the panel's framebuffer must be there), or `--board zero2w` for no profile.
  `sudo ./install.sh --board-only` only (re)writes the profile and the backlight rule.
- **Hand edits** are kept: a re-run leaves an edited `board.conf` alone; `--force` replaces it and keeps the old one
  as `board.conf.bak`. Restart the launcher after an edit: `systemctl --user restart cyberdeckzero.service` (desktop
  boards: quit it and open it again from the menu).
- **Add a board:** probe it with `tools/board-probe/probe-board.sh`, then in `install.sh` add its detection to the
  `case "$MODEL"` block, its panel to `panel_spec()`, its values to `profile_body()` and its name to `--board`; add a
  fixture under `tests/fixtures/` (fake `proc/` and `sys/` trees) and cases to `tests/test-install-board.sh` (run it
  with `sh`, no Pi needed; on Windows, run it in WSL on a copy whose fixtures have LF line endings, as git stores them).
