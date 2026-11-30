**New since v0.10.11** (pull requests #215, #216 and #217: clipboard, text selection, selection handles that let taps through)

- **Clipboard (#216).** The launcher keeps one text clipboard that apps share. It lives in memory only, takes up to 4096
  bytes, is never logged and is forgotten 10 minutes after the last copy. Any program running as the same user can read
  it. Over SSH: `cyberdeckzero-ctl clipboard set <text>`, `get` and `clear`.
- **Selecting text with a keyboard (#216).** In text fields: Shift with the arrows, Home or End selects, Ctrl+A selects
  all, Ctrl+C, Ctrl+X and Ctrl+V (or Ctrl+Insert, Shift+Delete, Shift+Insert) copy, cut and paste. Ctrl+C with nothing
  selected copies the whole field. On the on-screen keyboard, Ctrl then a letter does the same.
- **Selecting text by touch (#216).** A tap in a field places the caret and shows a small handle; tapping the handle opens
  a bubble with Select all and Paste. A double tap selects a word and shows two handles to drag, with Cut, Copy, Paste and
  All. No long press, and nothing new on screen until a finger touches a field. Password fields offer no Copy and no Cut.
  A paste longer than the field allows is cut without a message.
- **Handles let taps through (#217).** The drawn stem and dot belong to the handle; elsewhere around it, a button, a row
  or another field under the finger takes the tap. Over a button, a touch that starts just below the dot presses the
  button. Lifting the finger off a bubble button now does nothing.
- **Apps.** An app gets selection and the clipboard once it is rebuilt for this version of the toolkit: update it from
  Settings > Apps when its new version is offered. Apps that are not rebuilt work as before.
- **Tested:** with test builds on a Pi 4B with a 7-inch 800x480 screen and on an Orange Pi with a 3.5-inch panel in
  portrait 320x480, by injected touch and by finger. All steps of `check-all.sh` pass, with one Bluetooth screen test
  skipped for a missing library. **Not tested:** the handle change on a 480x320 landscape screen, the Orange Pi with a
  physical keyboard, other boards (deck, HackBerry, tablet, Pi 5), long pasted text on a board, and the amd64 bundle on
  a PC.
- **Upgrade notes.** Boards on v0.8.13 or later with a release build update from Settings > Updates, as before.
  Boards on older builds or dev builds need one install by hand.

<!-- launcher-notes-end -->

**Installing this version:** boards on v0.8.13 or later can update from Settings > Updates (release builds only).
Boards on v0.8.12 or older need one install by hand (`install.sh` from the bundle, below), because the installed
`install.sh` of those versions cannot start a self-update. Later updates can be done from Settings > Updates.

**Install** (Raspberry Pi OS Lite 64-bit, Debian 13 trixie, the screen overlays already in `config.txt`; or an x86_64
PC with the amd64 bundle). Check the download against its `.sha256` asset first:

```
sha256sum -c cyberdeckzero-launcher-0.10.12-arm64.tar.gz.sha256
tar xzf cyberdeckzero-launcher-0.10.12-arm64.tar.gz && cd bundle      # amd64 on a PC
sudo ./install.sh --keyboard-name "<name from bluetoothctl devices>"   # on a PC: sudo ./install.sh
```

On a Pi 5 with the HyperPixel 4, add `--pwm-backlight` for brightness levels (a Pi 5 with the official 7-inch DSI
panel is detected by itself). For the portrait PDA
profile on the Pi 3A+, add `--board pi3a-wsdsi43-portrait`. On a Zero 2 W with the Waveshare 3.5" SPI panel, add
`--board pi3a-luckfox35` only if it is not detected by itself; the install sets up the PWM backlight. On any Raspberry Pi with the Luckfox or Waveshare 3.5" SPI panel (a Pi 5 too), run `sudo ./install.sh --spi-panel luckfox35`, reboot, then run `install.sh` once more. A board whose
DSI panel is not the size of its profile (for example a 5" panel on a Pi 3A+): add `--screen-size 5`. A screen with no
profile: `--board generic`. Then reboot.

<!-- branding-allow-begin: credit for the bundled Store -->
**Upgrading from 0.8.13 or older:** run the same command; settings, app sources and installed apps carry over. To
preview: `sudo ./install.sh --dry-run`. To remove: `sudo ./uninstall.sh`. The bundle includes a prebuilt Store from
our fork [cyberdeck-zero-store](https://github.com/OSRdesign/cyberdeck-zero-store) of CardputerZero/Store (one change:
apt without recommends). Version 0.10.12, channel `release`.
<!-- branding-allow-end -->
