# Pi port: Settings > Updates internals

Moved here from the user guides on 2026-11-30 (release v0.10.12), so that the user pages stay short. File names without a folder are in `projects/APPLaunch/pizero2w/`. The user guide is [the Pi port README](../../../projects/APPLaunch/pizero2w/README.md).

## Settings > Updates

Since v0.8.13 (report 047; what the user sees: [README, Updating the launcher](../../../README.md#updating-the-launcher)).
The launcher checks GitHub's release list as the user, downloads the bundle of its architecture
(`cyberdeckzero-launcher-<version>-<arch>.tar.gz`) to `~/.cache/cyberdeckzero/update` and checks its sha256 against the
release's `.sha256` asset and GitHub's digest. Install is offered only on a `release`-channel build with a plain X.Y.Z
version; it needs 300 MB free for the download and, on a board with a battery, 50 % or the charger. After the
password, the shared sudo prompt runs one command:

```
systemd-run --unit=cyberdeckzero-update --collect --quiet /usr/share/APPLaunch/bin/cyberdeckzero-update apply ...
```

so the root part runs in a transient system unit `cyberdeckzero-update` of its own, outside the launcher (it survives
the launcher's restart, a crash or the hold-Esc watchdog).

**The root helper** `/usr/share/APPLaunch/bin/cyberdeckzero-update` (installed by `install.sh`; it runs from a copy in
`/run/cyberdeckzero-update`, since `install.sh` replaces it):

| Command | What it does |
| --- | --- |
| `apply --version X.Y.Z --from-version X.Y.Z --sha256 HEX --file PATH --user NAME` | the update: check (copy to the work folder, sha256 again, unpack, architecture), plan (`install.sh --plan` of the new bundle), backup, install (`install.sh` with the recorded options, never `--force`, under `systemd-inhibit`), restart, health (the new launcher must publish its version with a live pid in `board.state` within 90 s and keep that pid 20 s). A failure from the install on: the backup is put back and the old launcher restarted (`rolled-back`); before it nothing has changed (`refused`) |
| `resume --user NAME` | after an interruption (the status says `running` and no helper runs): a new launcher that is healthy now finishes the update, anything else from the install step on is rolled back |
| `plan --bundle DIR --user NAME` | the options it would replay and the plan check; changes nothing |
| `options --user NAME` | the install options it would replay |
| `status` | the status file |
| `apt-refresh --user NAME` | Packages > Refresh lists (v0.9.2): `apt-get update` and nothing else |
| `apt-upgrade --user NAME [--libraries] PACKAGE...` | Packages > Upgrade now (v0.9.2): exactly the listed installed packages (`apt-get install --only-upgrade --no-remove --no-install-recommends`): check and download (cancellable), install (not cancellable; local configuration files kept, never a question), `apt-get clean`. Never a removal, a new package, the boot chain or a held package; the packages the anchor `cyberdeckzero-runtime` depends on only with `--libraries` |
| `apt-repair --user NAME` | after an interrupted upgrade (or whenever `dpkg --audit` is not empty): `dpkg --configure -a`, then apt must plan nothing more; a broken dependency is left to `sudo apt-get -f install` in a terminal |

The apt commands run the same way, in a transient unit of their own: `systemd-run --unit=cyberdeckzero-apt --collect
--quiet .../cyberdeckzero-update apt-upgrade ...` (one unit name for every apt job, so two cannot run at once).

Exit status: 0 done (or nothing to resume), 1 rolled back or failed, 2 refused or cancelled (nothing changed) or a usage error.

- **Options.** Every `install.sh` run (not `--dry-run` or `--board-only`) records its options in
  `/etc/applaunch/install.conf`: `keyboard_name`, `board` (empty when the board was detected), `screen_size`,
  `panel_mm` (v0.10.4), `boot_config`, `pwm_backlight`, `default_source`, `user`. The helper replays them as
  `--keyboard-name`, `--board`, `--screen-size`, `--panel-mm`, `--no-boot-config`, `--pwm-backlight`, `--no-default-source`. Without the file (an install before 0.8.13) it infers
  them from the keyboard udev rule, `board.conf`, `cmdline.txt`, `config.txt` and the default-source marker.
- **The plan.** `install.sh --plan` is the dry run as `key=value` lines (`plan`, `board`, `session`,
  `desktop_refused`, `switch`, `migration`, `profile_action`, ...). The helper refuses, and asks for `install.sh` by
  hand, on an unknown board, a desktop on the deck, a switch between the appliance and the desktop variant, units of an
  install before 0.7.0, or a `profile_action` of `replace` or `remove` (it would change `board.conf`).
- **Restart.** Appliance boards: `install.sh` restarts the user service. Desktop boards: the helper asks the running
  launcher to exit with status 76 (`restart=launcher` in the status file), so `cyberdeckzero-desktop.service` starts it
  again without giving the desktop back (`RestartForceExitStatus=76`, [above](install-internals.md#desktop-boards-detail)); if it is still there
  30 s later the unit is stopped and started again.
- **Status file:** `/var/lib/cyberdeckzero-update/status` (on disk, world-readable, `key=value`: `state` running, done,
  refused, rolled-back or failed; `step`, `from`, `to`, `variant`, `user`, `pid`, `boot`, `backup`, `log`, `reason`,
  ...). Settings > Updates reads it every 2 s.
- **Logs:** `/var/log/cyberdeckzero/update-<date>.log` (the last 5 kept; Settings > Updates > Show log), and
  `journalctl -u cyberdeckzero-update`.
- **Backup:** `/var/lib/cyberdeckzero-update/backup`, kept until the next update: `/usr/share/APPLaunch/bin`, `lib`,
  `share`, `strokes`, `adb`, `/usr/share/doc/cyberdeckzero-launcher`, the units, udev and PolicyKit rules,
  `board.conf`, `install.conf`, the menu entry, `cyberdeckzero-ctl`, and the user's unit and WirePlumber drop-in. Not
  the installed apps (`/usr/share/APPLaunch/applications`).
- **Work folder:** `/var/cache/cyberdeckzero-update` (the root copy of the bundle and its unpacked tree; removed at the
  end).
- **Free space:** the helper refuses unless the work folder and the backup fit: about 3x the bundle + 64 MB, plus the
  size of the backup (the previous backup is deleted first, so its space counts as free).
- **Test hook:** `APPLAUNCH_UPDATE_URL` in the launcher's environment replaces GitHub's release list with another
  address, for example a local fake server (`projects/APPLaunch/tests/fixtures/update/fake_release_server.py`). Leave it
  unset on a board.
- **Repair after a power cut** during the install: Settings > Updates offers "Repair the update"; by hand,
  `sudo /usr/share/APPLaunch/bin/cyberdeckzero-update resume --user <user>`.
- The first install of 0.8.13 on a board with 0.8.12 or older is by hand (`sudo ./install.sh` from the bundle): the
  older launchers have no Settings > Updates and no helper. `uninstall.sh` removes the helper, `install.conf`, the status folder with the
  backup, the work folder and the update logs, and purges the anchor package `cyberdeckzero-runtime`.

**Packages (apt, v0.9.2, report 047 P3 and P4).** Settings > Updates > Packages:

- **The list** comes from `apt-get -s upgrade` (as the user, no lock), in groups: **Safe to upgrade**; **Launcher
  libraries** (what the launcher's binaries load, curl, ca-certificates and the session services); **Kernel, firmware
  and boot** (kernel, firmware, bootloader, EEPROM, initramfs: terminal only); **Needs the terminal** (kept back, held,
  phased, new or removed packages; the Terminal page gives the `sudo apt-get upgrade` / `dist-upgrade` command). A
  package the Store installed, or one that owns files under `/usr/share/APPLaunch`, is left out of the list (Debian's
  own `2048` is not an update of the Store's). unattended-upgrades, PackageKit, snapd and holds are shown, never changed.
- **Upgrade N packages** offers the safe set, closed the way apt will really run it (a package that pulls in a launcher
  library moves to Launcher libraries, one that pulls in anything else to Needs the terminal). The confirmation page
  has the Launcher libraries switch (off by default, a warning before use); then the progress page (Cancel during the
  download only) and a result page.
- **Guards** (before the password, and again in the helper): another package job running, an interrupted run to
  repair first, a battery under 50 % and not charging, under-voltage now (the firmware's throttled bits), too little
  disk (the download, plus what the packages grow by, plus 64 MB or the largest package), no network, `dpkg --audit` not
  empty, a held or boot-chain package, and a second simulation that differs from the list ("refresh the lists and try
  again").
- **Never a reboot**: the result page advises one (`/run/reboot-required`, or libc6, systemd, udev or dbus upgraded).
  An apt upgrade has no rollback; an interrupted one (a power cut) is refused until **Repair** (`apt-repair`) has run.
- **The anchor package** `cyberdeckzero-runtime` (no files, Architecture all), built and installed by `install.sh`,
  depends on what the launcher needs on this board (the packages `install.sh` installs, ca-certificates, the owners of
  the libraries and programs it uses), with no version, so security updates keep coming; apt never autoremoves them,
  and a plan that would remove one removes the anchor too, which the helper refuses.
- **Waits**: every long wait (a scan, the plan, the helper's check, a refresh) shows a box with the step in words, a
  bar and an elapsed mm:ss timer, so a slow board never looks frozen.
- **Files**: status `/var/lib/cyberdeckzero-update/apt-status` (refresh) and `apt-upgrade-status` (upgrade, repair);
  logs `/var/log/cyberdeckzero/apt-refresh.log` and `apt-upgrade-<date>.log` (the last 5); `journalctl -u
  cyberdeckzero-apt`. Cancel file `/run/user/<uid>/applaunch/apt-cancel` (read during the check and the download).

### Upgrading from v0.8.13 by hand

`sudo ./install.sh` from the new bundle, as for any upgrade (Settings > Updates does the same). What changes on the
board after v0.8.13:

- `install.sh` removes the 24 retired images: the Store's tile and screen images and the Snake, Tank and IP Panel
  icons. The Store program stays (`M5CardputerZero-AppStore`, the back end of Settings > Apps); the tiles are gone
  with the new launcher binary. The config keys of the old tiles stay in `config.json`, unused.
- **`2048`** (an old app from the Store's built-in hub, the dpkg package `2048`) can no longer be removed from the launcher's UI unless
  Settings > Apps > Installed lists it. Check with `dpkg -s 2048`, then `sudo apt remove 2048`. Remove it: Debian has its
  own `2048` package, which would otherwise replace it on an apt upgrade.
- The same for the old packages `meshzero` or `meshcore`, `lanscan` and `wifi-survey` if `dpkg -l` shows them (320x170
  apps that now belong to the `small-screen` branch): Settings > Apps > Installed if listed, else
  `sudo apt remove <package>`.
