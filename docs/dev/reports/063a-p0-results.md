# 063a: P0 spike results, Deck Atlas x T114 (seveninch, Pi 4B, 2026-12-05)

Marks: [V] verified by a measurement on the board or in a cited source, [I] inferred, [?] unknown. Raw logs: `C:\CLAUDE\zero7\atlas-board-work\p0-logs\` (the LNS logs hold the owner's real position at full precision; keep them private, positions below are rounded). No passwords in any log.

Method: one SSH session via `launcher\docs\dev\deck\deck.py` (wrapper `p0-logs\d.sh`). BlueZ was driven with `bluetoothctl` (menu gatt, notify) and `busctl`. The board has no python `dbus`, `gi`, `bleak`, nothing was installed. All reads, notifications and writes went over the connection BlueZ already held.

## 1. Board and device identity

| Item | Value | Mark |
|---|---|---|
| Board | seveninch, Linux 6.18.60+rpt-rpi-v8 aarch64, adapter hci0 `XX:XX:XX:XX:XX:XX` (public), alias seveninch, UART bus, ACL MTU 1021:8 | V |
| BlueZ | 5.82; `bluetoothd` runs with **no arguments** (no `--experimental`, no `-E`) | V |
| Tools on board | bluetoothctl, busctl, btmon, gatttool present; python3 without dbus/gi/bleak | V |
| T114 | `XX:XX:XX:XX:XX:XX`, name `T114-GPS`, **AddressType random** | V |
| Flags before | Paired yes, Bonded yes, Trusted yes, Blocked no, Connected yes, LegacyPairing no, ServicesResolved yes | V |
| Flags after | identical (see section 6) | V |
| RSSI | not available (property absent while connected) | V |
| Cached UUIDs | 1800 GAP, 1801 GATT, 180A DIS, 180F Battery, **1819 LNS**, `62d85b40-...0001` NavLink, `6e400001-...` Nordic UART | V |
| Other connected BT devices | none (only the T114) | V |
| Who holds the T114 | the board's own bluetoothd, connected before I started (Trusted auto-connect and/or the launcher; the launcher `cyberdeckzero` is running and holds a D-Bus connection, which of the two initiated the link cannot be told from outside) | V (held by bluetoothd) / I (initiator) |
| Discovery | `Discovering: yes` at my first look, `no` ten minutes later (someone, probably the launcher Bluetooth page, scanned). BlueZ also printed `[DEL] Device ...` for stale cached devices during my first session (not the T114). | V |
| Paired devices list | 28 cached LE/BR devices in BlueZ (many random-address leftovers); only the T114 is Connected | V |

## 2. GATT table (handles from BlueZ, MTU property 247 on every characteristic)

| Service | Characteristic | Props | Handle path |
|---|---|---|---|
| GAP 1800 | 2A00 name, 2A01 appearance, 2A04 PPCP, 2AA6 central address resolution | read (2A00 also write) | service0001 |
| GATT 1801 | 2A05 service changed | indicate | service000a |
| DIS 180A | 2A24, 2A25, 2A26, 2A28, 2A29 | read | service000e |
| Battery 180F | 2A19 | read, notify | service0019 |
| NUS | 6e400003 TX | notify | service001d |
|  | 6e400002 RX | write, write-without-response | |
| LNS 1819 | 2A6A LN Feature | read | service0025 |
|  | 2A67 Location and Speed | notify | |
|  | 2A69 Position Quality | read, notify | |
|  | 2A68 Navigation | notify | |
|  | 2A6B LN Control Point | write, indicate | |
| NavLink | `...0002` RX | write, write-without-response | service0034 |
|  | `...0003` TX | notify | |

All as the study predicted [V]. **MTU 247 (usable payload 244)** [V] (BlueZ MTU property; negotiated on the existing connection). Attribute order differs from nothing in the study. PPCP read: min 20 ms, max 30 ms, latency 0, supervision 2000 ms [V] (bytes `10 00 18 00 00 00 c8 00`).

## 3. Static reads

| Read | Raw bytes | Decoded |
|---|---|---|
| 2A00 | `54 31 31 34 2d 47 50 53` | "T114-GPS" |
| 2A24 model | | "T114 GPS" |
| 2A25 serial | | 16 hex chars, equals NavLink device_id byte-reversed |
| 2A26 firmware rev | `s140 6.1.1` | **this is the SoftDevice version, not the app firmware** |
| 2A28 software rev | `30 2e 31 30 2e 30` | **"0.10.0" (the firmware version; use this one)** |
| 2A29 manufacturer | | "Heltec" |
| 2A19 battery | `5f` | 95 % |
| 2A6A LN Feature | `dd 8e 10 00` | 0x00108EDD: bits 0,2,3,4,6,7,9,10,11,15,20 (matches `links.cpp:27` incl. 7 and 9) |
| 2A69 Position Quality | `a3 00 06 0e 0e` (stable over 3 reads and 12 s of notify) | flags 0x00A3 = bits 0,1,5,7: sats in solution 6, sats in view 14, HDOP raw 14 x 0.2 = **2.8**, position status bits 7-8 = 1 (ok) |

Surprise: the string Atlas should read as firmware version is 2A28, 2A26 is "s140 6.1.1". The study said software rev = firmware version, which is right, but a generic DIS client that reads 2A26 gets the SoftDevice.

## 4. Location and Speed (0x2A67), 61 notifications over 61 s

Notify enable: `Notifying: yes` and the **first notification arrived in the same millisecond** (T114 pushes at once on CCCD write). Notify off: clean, `Notifying: no`, no stray notifications afterwards.

| Item | Result | Mark |
|---|---|---|
| Rate | n=61, dt mean **1.002 s**, sd 14 ms, min 0.988, max 1.022; no drop, no duplicate | V |
| Length | 22 bytes (no heading) or 24 bytes (with heading), nothing left over | V |
| Flags seen | 0x02CD (no heading), 0x02DD (heading) | V |
| 0x02CD | bit0 speed, bit2 location, bit3 elevation, bit6 UTC, bit7 position status = 1 ("ok"), bit9 set | V |
| 0x02DD | the above plus bit4 heading | V |
| Never present | total distance (bit1), rolling time (bit5), bit10 | V |
| Example bytes (no heading) | `cd 02 00 00 20 17 27 1d 62 ae 4b 01 48 12 00 ea 07 0c 05 15 38 16` | V |
| Field decode | speed u16 0.01 m/s, lat/lon sint32 1e-7 deg (about 48.91 N, 2.17 E here), elevation sint24 0.01 m (about 47-52 m), heading u16 0.01 deg, UTC year u16 + month, day, h, m, s | V |
| Heading appears | speed 1.11 m/s and up had it, 0.76 m/s and below did not (3 km/h = 0.83 m/s threshold matches the firmware) | V |
| Position status | always 1 in this run (the T114 had a fix and the owner was walking, max 3.46 m/s). States 0 and 3 were not observed | V/? |
| UTC vs board clock | T114 seconds field lagged the board's clock by about 1 s (board 21:56:23.055 vs UTC 21:56:22). Board clock source (timesyncd) not checked | ? |
| Position Quality notify | no value change in 12 s, so it notifies on change only (not 1 Hz) | V (one window) |

Walking track decoded fine: lat/lon moved smoothly, speed 0 to 3.46 m/s. Decoder script `p0-logs\decode_lns.py`, decoded table `07-lns-decoded.txt`.

## 5. NavLink (firmware 0.10.0, so allowed)

Sent over BlueZ `WriteValue` (write with response) on RX `...0002` with TX `...0003` notifying. Frames built with the reference `tools/navlink/navlink.py` (`frame`, `hello`, `wp_list`), responses decoded with its `StreamParser`, `decode_hello`, `decode_wp_list`. Only these two requests were sent. No writes of waypoints, routes, config, delete, clear.

**Authentication: no re-authentication, no prompt, no error.** The existing bond (passkey bonding) was enough; the write returned rc=0 [V].

| Step | Bytes (hex) | Time |
|---|---|---|
| HELLO request (seq 1, client "atlas-p0") | `c0 0f 01 01 01 08 61 74 6c 61 73 2d 70 30 f1 52 00` (17 B) | write returned and response arrived within 71 ms (includes spawning `busctl`) |
| HELLO response (53 B, one notification) | `c0 03 81 01 03 01 f0 02 5f 01 01 02 80 02 10 04 e8 03 08 02 03 02 98 01 01 04 31 6b 02 17 08 94 c2 50 76 5c a4 6a 04 54 31 31 34 06 30 2e 31 30 2e 30 a2 ec 00` | see above |
| WP_LIST request (seq 2, start 0, max 0) | `c0 03 12 02 01 01 03 bd bc 00` (10 B) | response within 62 ms (also includes `busctl` spawn) |
| WP_LIST response (227 B, **one notification**, 8 waypoints) | first bytes `c0 03 92 02 02 08 0f 08 26 6b 25 65 40 33 1f 1d e8 1c 5e 01 23 01 01 01 01 19 0b 54 6f 75 72 20 45 69 66 66 65 6c ...`, full hex in `10-nl-decoded.txt` | |

HELLO decode [V]: status 0 OK, `ver` 1, **`max_frame` 240**, **`features` 0x5F** (bits 0 wp, 1 routes, 2 nav, 3 events, 4 track, 6 config; **bit 5 compass and bit 7 LNS nav are off**), `max_wp` 128, `max_rt` 16, `max_pts` 1000, `wp_count` 8, `rt_count` 3, **`store_rev` 152**, `free_bytes` 158513, `device_id` 0894c250765ca46a, model "T114", fw "0.10.0".

WP_LIST decode [V]: status 0, `total` 8, `count` 8 (all eight in one frame; records here have short names, so the study's "about 5 per frame at maximum name length" is not contradicted). The waypoints are test data (Tour Eiffel, Louvre, Notre-Dame de Paris, Sacré-Coeur with UTF-8 name intact, WP5, Notre, Sacre, Arc). All host-made ids (bit 31 clear), symbol 0, flags 0, radius 0, altitude present on 2 of 8, unknown (-32768 to None) on the rest. A frame of 227 bytes arrived as a single notification, which fits the 244-byte payload at MTU 247. Fragmentation across notifications was not exercised [?].

These are the response vectors the spec lacks (HELLO and WP_LIST); they can be used as fixtures for the C++ client. The store_rev 152 persistence across reboot [?] is still unknown (needs a T114 reboot, not done).

## 6. Cleanup and before/after

I started and stopped notifications on 2A67, 2A69 and the NavLink TX only (each `notify off` confirmed `Notifying: no`; afterwards all three read `Notifying false`). I did not connect, disconnect, pair, trust, untrust or remove anything. `bluetoothctl` registered its own agent for the length of each short session and exited. Temporary files I put in the board's `/tmp` were deleted.

After (`11-after.txt`): Paired yes, Bonded yes, Trusted yes, Blocked no, Connected yes. **No difference** from before. Board launcher, VHS, `~/VHS`, `~/Maps` untouched; no speaker output; no pkill.

## 7. SIG tables (step 5): partly obtained

The SIG PDF (`files.bluetooth.com/download/lns_v1-0-1`, spec page `bluetooth.com/specifications/specs/location-and-navigation-service-1-0/`) **could not be read**: the fetch tool returns only the "download starts" page, the PDF is binary. A public mirror search gave only Nordic and embassy API docs.

| Item | Result | Mark |
|---|---|---|
| Speed u16 1/100 m/s (bit 0), total distance u24 1/10 m (bit 1), elevation 1/100 m (bit 3), lat/lon 1e-7 (bit 2), heading 1/100 deg, rolling time seconds, UTC date-time | agree with the T114 code and decode cleanly | V from Nordic SDK doc `docs.nordicsemi.com/r/GeTg644MaFjU85OuBpHqPQ/a4G~f9crxOXTzXGNpOBXbQ` and embassy `trouble-host` constant page, I for the exact bit numbers |
| Flags bits 4 heading, 5 rolling time, 6 UTC, 7-8 position status, 9 speed/distance format (2D/3D), 10 elevation source, 11 heading source | T114 uses bit 9 as "3D fix"; never saw bit 10, 11 | I (field list exists in the Nordic header, numbers not retrieved) |
| Position status values 0 none, 1 ok, 2 estimated, 3 last known | T114 uses 0, 1, 3 | I |
| LN Feature bits, Position Quality flags, Navigation flags (bit0 remaining distance, 1 remaining vertical distance, 2 ETA, 3-4 position status, 5 heading source, 6 indicator type, 7 waypoint reached, 8 destination reached), LN Control Point opcodes (1 set cumulative value, 2 mask content, 3 nav control, 4 request number of routes, 5 request name, 6 select route, 7 set fix rate, 8 set elevation, 0x20 response; response values 1 success, 2 not supported, 3 invalid parameter, 4 failed) | T114 `lnsnav.cpp` matches my recollection of the spec: nav flags as above, opcodes NAV_CONTROL/REQ_NUM_ROUTES/REQ_NAME/SELECT_ROUTE implemented, everything else replies NOT_SUPPORTED | I, none V |

Differences found T114 vs the SIG recollection: none that I could confirm; the only deviation known is bit 9 used as 3D fix (and its non-standard meaning noted in the study). The Navigation and Control Point layouts remain unconfirmed; next step for someone with a browser: open the PDF and check sections on Navigation flags and the LN Control Point response. They are not needed for P1 and P2.

## 8. Go / no-go

| Phase | Verdict | Reasons |
|---|---|---|
| P1 LNS position source | **GO** | Bonded LE-only T114 is usable by BlueZ: services resolved, 2A67 notifies at a steady 1.00 s (sd 14 ms) with the first sample immediately on subscribe, 22/24-byte frames decode exactly as the study's flag table, position quality read/notify work, MTU 247. The launcher's Settings > Bluetooth did pair and bond it (E8 answered yes, for this firmware and this board). Open: behaviour with status 0 and 3 (no fix) not seen; reconnect after T114 reboot, out of range and sleeping not tested. |
| P2 NavLink waypoints | **GO** | HELLO and WP_LIST work over BlueZ with no re-authentication, one-frame responses, about 60-70 ms round trips. Response vectors now exist. Open: multi-notification responses, WP_PUT, FULL/BUSY, retry, store_rev behaviour were not exercised (write paths out of scope). |

Condition for both: the link is held by bluetoothd (Trusted auto-connect). Atlas must connect through BlueZ D-Bus (it will share the same connection) and must not assume it can create the connection; if the launcher or another central drops the link the T114 advertises again.

## 9. Surprises

1. `bluetoothctl write` failed with `org.bluez.Error.NotSupported` (instantly, with and without the `command` type) on the NavLink RX characteristic, while `busctl WriteValue` with the same bytes worked. The failure is in the bluetoothctl path, not the T114 or the bond. Atlas must call `WriteValue` from its own code, which is the plan anyway. [V] (cause inside bluetoothctl [?])
2. DIS 2A26 is the SoftDevice version "s140 6.1.1"; the app firmware is 2A28 "0.10.0". Atlas should gate on NavLink HELLO `fw` or 2A28.
3. HELLO `features` = 0x5F: no compass bit 5 and no LNS-nav bit 7 although LN Feature advertises bit 7 and bit 9 (LN Feature bit 7 is "navigation", not the NavLink bit; not a contradiction but easy to confuse).
4. The T114 sends a Location and Speed notification at CCCD enable (same millisecond), so a client gets a sample immediately.
5. T114 UTC seconds lag the board's clock by about 1 s [?].
6. BlueZ keeps 28 devices in its cache on this board and printed `[DEL]` for some while I watched; a bonded device is not affected, but cache growth belongs to the launcher.
7. `Discovering` toggled by someone else during the session; no effect on the held link.
8. T114 firmware 0.10.0 has 8 test waypoints and 3 routes in it; store_rev 152.
9. BlueZ `Value`-change output for notifications is hex-dumped over several lines in bluetoothctl; for the probe use D-Bus properties or AcquireNotify (fd) rather than parsing text.

## 10. Not done and why

* SIG tables [V]: PDF not fetchable (section 7).
* No reconnect, T114 reboot, sleep, range, keyboard or Cassette tests (read-only, one short session, T114 and launcher link left alone).
* Position status 0 and 3 not seen (T114 had a fix).
* AcquireNotify, throughput, multi-fragment responses, WriteWithoutResponse not measured; timings include busctl process startup.
* Fine-grained notify jitter is measured at the board's user space (bluetoothctl output plus python timestamps), not at HCI level (btmon not used).

## Files

`C:\CLAUDE\zero7\atlas-board-work\p0-logs\`: 01-env.txt, 02-t114-info-before.txt, 03-tree.txt, 04-chars.txt, 05-reads.txt, 06-lns-head.txt, 07-lns-decoded.txt, lns_raw.txt, 08-pq-reads.txt, pq_raw.txt, 09-nl-frames.txt, nl_raw.txt, 10-nl-decoded.txt, 11-after.txt, 12-holders.txt, scripts d.sh chars.sh reads.sh lns.sh pq.sh nl_run.py nl_frames.py nl_decode.py decode_lns.py.
