# Pi port: the network share helper

Moved here from the user guides on 2026-11-30 (release v0.10.12), so that the user pages stay short. File names without a folder are in `projects/APPLaunch/pizero2w/`. The user guide is [the Pi port README](../../../projects/APPLaunch/pizero2w/README.md).

## Network shares helper

`install.sh` installs `/usr/libexec/cyberdeckzero/cyberdeckzero-share` (root:root 0755, a POSIX `sh` script) and the package
`cifs-utils` (apt, no recommended packages; the anchor package keeps it, so `apt autoremove` never takes it away; if it
cannot be installed, for example without a network, the install only prints a warning and goes on). An app (Vinyl is the
first) uses it to add and remove an SMB share from its own screen. **The launcher never grants passwordless sudo for it:
there is no sudoers rule.** The app runs it through the toolkit's shared sudo password prompt (`sudo -k`, then
`sudo <helper> ...`), so the user types the password at every Add and Remove. The contract for apps is in
[`docs/APP-CONTRACT.md`](../../APP-CONTRACT.md) ("Network shares (SMB)").

**Grammar.** Every argument is checked against an allow-list before anything else; unknown verbs and flags are `err usage`.
No option for `mount` is ever taken from the caller.

```
cyberdeckzero-share version
cyberdeckzero-share list
cyberdeckzero-share add --name N --host H --share S [--subfolder P] [--user U --credfile PATH]
cyberdeckzero-share remove --name N
```

| Argument | Allowed |
| --- | --- |
| `--name` | 1-32 characters of `A-Za-z0-9_-`, not starting with `-` |
| `--host` | an IPv4 address (no leading zeros) or a host name (labels of `A-Za-z0-9-`, dots, 253 characters at most, so `nas.local` works; no IPv6, no port) |
| `--share` | 1-80 characters of `A-Za-z0-9_.$-` and single inner spaces (no leading or trailing space, no two in a row; no tab), not `.`, no `..` (so no `/`, `\` or commas) |
| `--subfolder` | relative path of segments of `A-Za-z0-9_.$@+=-` (each with single inner spaces, as in `--share`) separated by single `/`, no `..`, 200 characters at most |
| `--user` | 1-64 characters of `A-Za-z0-9_.@-`, not starting with `-`; goes with `--credfile` (both or neither) |
| `--credfile` | exactly `/run/user/<SUDO_UID>/cyberdeckzero-share/<random>.cred`, `<random>` 8-64 characters of `A-Za-z0-9_-` |

**Who is calling.** `add` takes the user from `SUDO_UID`, `SUDO_GID` and `SUDO_USER` (it refuses when they are missing,
when the user is root or when `id` does not agree), and mounts with `uid=`/`gid=` of that user. The helper never reads stdin (the
sudo password may arrive there) and never logs, echoes or passes a password as an argument. `list` and `version` need no root;
`remove` needs root but not a calling user.

**The credentials file** (only with `--user`). The app writes `username=`, `password=` and optionally `domain=` lines
(`key=value`, no other key, no empty or control line, at most 1024 bytes, the password 1-256 bytes) into the path above:
owned by the calling user, mode 0600, a regular file, not a symlink. The helper opens it, checks what it opened, copies it into
`/etc/cyberdeckzero/shares/<name>.cred` (0600 root, folder 0700, made on the first use) and deletes the app's file, also when
the add fails later. A file that fails the owner, mode or type check is refused with `err usage` and left where it is.

**What `add` does.** A test mount (10 s limit) with the final options into a private work folder; on failure nothing is left
behind. On success it writes, each with a first line that marks it as the helper's:

- `/etc/systemd/system/mnt-cyberdeck-<escaped>.mount` (`What=//host/share[/subfolder]`, a space written as a plain space, `Where=/mnt/cyberdeck/<name>`, `Type=cifs`,
  `TimeoutSec=10`, `Options=ro,nosuid,nodev,noexec,uid=,gid=,forceuid,forcegid,file_mode=0444,dir_mode=0555,soft,echo_interval=10`
  plus `guest` or `credentials=/etc/cyberdeckzero/shares/<name>.cred`; no `vers=`: the kernel negotiates, SMB1 is not offered),
- `/etc/systemd/system/mnt-cyberdeck-<escaped>.automount` (`TimeoutIdleSec=60`, `WantedBy=remote-fs.target`),
- the mount point `/mnt/cyberdeck/<name>` (the folder `/mnt/cyberdeck` is 0755 root and never a symlink),
- the credentials file, then `systemctl daemon-reload` and `systemctl enable --now` of the **automount** only. The share is
  mounted on first use and again after a reboot; the boot never waits for the server. The unit name is made with `systemd-escape`.

`remove` stops and disables the units, unmounts (lazily when busy), deletes the units and the credentials file, reloads systemd
and removes the mount point when it is an empty folder under `/mnt/cyberdeck`; it is idempotent (a name that is not there is `ok`).
It refuses a name whose unit was not made by the helper (`err other`), and `add` refuses a name that already maps to such a
unit, to a mount point or to a credentials file (`err exists`). `list` shows only units with the marker; other units are never touched.

**Reply** (stdout; stderr stays empty; the **last line** is the answer): `ok` (remove), `ok 1` (version, the protocol level),
`ok path=/mnt/cyberdeck/<name>` (add), for `list` one line `<name> <host> <share> [<subfolder>] <state>` per share (a space inside the share or subfolder is
written `\040`, so each field is one token; state
`mounted`, `idle`, `failed` or `inactive`) and then a line that is exactly `ok`, or `err <word> [reason]`. Exit status 0 only on
`ok`; 2 for `err usage`; 1 for any other `err`.

| Word | Meaning |
| --- | --- |
| `usage` | a bad verb, flag or value, a missing or refused credentials file, `SUDO_*` missing or root |
| `exists` | the name, the mount point or its credentials file is taken (also by something the helper did not make) |
| `nomodule` | the kernel has no `cifs` module (`cifs filesystem not supported`) |
| `nohelper` | `mount.cifs` is not installed (package `cifs-utils`) |
| `unreachable` | the host name does not resolve, no route, connection refused or host down |
| `notfound` | the server names the missing share or subfolder (`NT_STATUS_BAD_NETWORK_NAME`, `NT_STATUS_OBJECT_NAME_NOT_FOUND`, `NT_STATUS_OBJECT_PATH_NOT_FOUND`, or `mount error(6)`) |
| `denied` | the server refused the user, or the guest (`EACCES`, `NT_STATUS_LOGON_FAILURE`, `NT_STATUS_ACCESS_DENIED`); also every `mount error(2)` (No such file or directory) without an `NT_STATUS` word, which a wrong share name and a share that needs a login both cause (the kernel logs the telling line only once per boot, so the helper no longer reads it): reason `wrong share name, or it needs a login`, or `wrong share or folder name, or it needs a login` with `--subfolder` |
| `timeout` | no answer within the 10 s limit, or `ETIMEDOUT` |
| `other` | anything else (also a refused `remove`, a failed `systemctl`), with the first line of the message as the reason (printable ASCII, 160 characters at most, the password and `key=value` credential text removed) |

**Undo by hand** (`<name>` as given to `add`; the escaped unit name is `systemd-escape --path /mnt/cyberdeck/<name>`):

```
sudo systemctl disable --now "$(systemd-escape --path /mnt/cyberdeck/<name>).automount"
sudo systemctl stop "$(systemd-escape --path /mnt/cyberdeck/<name>).mount"
sudo rm "/etc/systemd/system/$(systemd-escape --path /mnt/cyberdeck/<name>)".mount "/etc/systemd/system/$(systemd-escape --path /mnt/cyberdeck/<name>)".automount
sudo rm -f /etc/cyberdeckzero/shares/<name>.cred
sudo systemctl daemon-reload
sudo umount -l /mnt/cyberdeck/<name>; sudo rmdir /mnt/cyberdeck/<name>
```

**Install and uninstall.** `install.sh --dry-run` prints a "network shares" paragraph and `--plan` the keys `share_helper=` and
`optional_packages=`. `uninstall.sh` removes the helper (and its folders when empty) but **leaves the user's shares alone**
by default, says which ones, and prints the way to remove them by hand; `uninstall.sh --remove-shares` removes them first through the
helper (only units with the helper's marker). `cifs-utils` stays installed, as every package `install.sh` adds.

Tests: `tests/test-share-helper.sh` (fake root, stand-ins for `mount`, `systemctl`, ...; see "Files in this folder").
