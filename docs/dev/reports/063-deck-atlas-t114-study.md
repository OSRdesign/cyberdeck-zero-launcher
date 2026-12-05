# 063: Deck Atlas with the T114-BLE-GPS: LNS position source, NavLink waypoints, and the road to tracks, routes and sync

Study and phased plan (research only; nothing built, no board touched). Date 2026-12-05.

Studied: T114-BLE-GPS `main` at **4f924286cdf24c6c978eae0728a7b5dc7beb21c0** ("v0.10.0: accept NMEA WPL and RTE on USB",
2026-12-05 16:27 +0100; 16 commits in all; firmware 0.10.0; the repo moves fast, re-check the sha before building).
Deck Atlas: `cyberdeck-zero-apps` `origin/main` 165b7907 (app 0.2.1). Launcher: the clean pin checkout `launcher-pin`.

Markers: **[V]** verified in code or docs (cited), **[I]** inferred, **[?]** unknown / only hardware can say.
T114 paths are relative to the repo root; Atlas paths to `apps/deck-atlas/`.

---

## 0. Summary and recommendation

**Verdict.** Feasible, and mostly an integration job, because the T114 side is further along than its README title says:
NavLink v1 (waypoints, routes, go-to, track log, config) is implemented through firmware 0.10 and the repo carries a
reference Python client and test vectors. NavLink is a **custom GATT service + COBS/CRC binary protocol**, not the LNS
Control Point (NAVLINK.md section 2, `src/links.cpp:30-38`); LNS is a separate read-mostly position feed on the same link.

**Recommendation.**

1. **One BLE connection, three roles.** Deck Atlas connects once to the T114 (BlueZ over D-Bus with sd-bus, the way
   Mesh Hop already does), pairs once with the passkey the T114 shows, and then uses: **LNS** (position, 1 Hz) as a
   position source; **NavLink** (same link) for waypoints; optionally **Nordic UART** (full NMEA) only when the sky plot is wanted.
2. **LNS first (P1), NavLink waypoints second (P2).** Both are gated by one spike (P0) because the **passkey pairing
   path through BlueZ is unproven on our boards**: Mesh Hop's BLE pairing has only been tested against a simulated BlueZ,
   not a real board [V] (`mesh-hop/docs/CHANGELOG.md:10`); only mmWave's no-bonding BLE link ran on hardware [V].
3. **GPX is the canonical store for places and tracks**, in the shared folder `~/.local/share/cyberdeckzero/`; sync
   metadata sits in a separate small file, not in the GPX. Own small MIT GPX reader/writer, no XML library needed.
4. **Routing (P5): start with waypoint routes (straight legs) and a "snap to roads" later from a prebuilt small graph
   produced on the PC;** no Valhalla/OSRM/GraphHopper on the boards. Sync (P6) is explicit and per-item before it is automatic.
5. **Ask the T114 owner for a short list of spec fixes first** (section 8.2): a frozen v1 spec with response test
   vectors, a waypoint timestamp, a changes-since-revision query, id rules that survive deletes, and the stale doc header.

**Top risks:** passkey pairing on BlueZ; the one-central limit of the T114 (a phone or the launcher's "Trusted" auto-connect can
hold it); Zero 2 W / 3A+ share one radio between Wi-Fi, a Bluetooth keyboard and now BLE; Atlas's current "listen-only by
construction" rule (tests ban send/write in GPS sources) conflicts with NavLink's writes and needs an owner ruling.

---

## A. The T114 side

### A1. LNS as implemented [V `src/links.cpp:17-28, 193-226, 396-460`; README Bluetooth]

Advertised: name `T114-GPS` (`src/config.h` BLE_NAME), flags + TX power + **LNS 0x1819** + **Nordic UART** 128-bit in the advertising
packet; **NavLink service UUID in the scan response** (`links.cpp:129-144`, "no room left"). Advertising 100 ms fast then 500 ms.
One central at a time (README "One client at a time"). Also Battery 0x180F, Device Information 0x180A (manufacturer
"Heltec", model "T114 GPS", software rev = firmware version).

| Characteristic | UUID | Props | Security | Content |
|---|---|---|---|---|
| LN Feature | 0x2A6A | read | open | u32 bits 0,2,3,4,6,10,11,15,20 plus 7 and 9 since 0.6 (`links.cpp:27`) |
| Location and Speed | 0x2A67 | notify, **1 Hz fixed** (`_lnsMs`, `links.cpp:399-401`) | open (CCCD open); **data gated in the app**: nothing is notified until the link is secured when "BLE PIN" is on | flags u16 then fields in order |
| Position Quality | 0x2A69 | read + notify | open, same gate | flags u16, sats in solution u8 (bit0), in view u8 (bit1), HDOP u8 in 0.2 steps (bit5), position status bits 7-8 |
| Navigation | 0x2A68 | notify | **ENC_WITH_MITM** | only while navigating |
| LN Control Point | 0x2A6B | write + indicate | **ENC_WITH_MITM** | start/stop/pause/continue/skip/nearest, request number of routes, request name of route, select route |

Location and Speed flag use [V `links.cpp:396-441`]: bit0 speed (u16, 0.01 m/s, only with a fix); bit2 location (sint32 lat, lon, 1e-7 deg,
present whenever a position is *known*, even last-known); bit3 elevation (sint24, 0.01 m, with a fix); bit4 heading (u16, 0.01 deg, only at 3 km/h or more);
bit6 UTC date-time (7 bytes; when date and time are valid and year above 2000); bits 7-8 position status (**0 none, 1 ok, 3 last known**);
**bit 9 is used as "3D fix"** (the spec calls it speed-and-distance format, 2D/3D). Not present: total distance, rolling time, masking, fix-rate or elevation control.
No fix: the notification still goes out (status 0, or 3 with the last position) so a client can show "searching" [V].
Position Quality omits EHPE/EVPE/VDOP/TTFF; **no per-satellite data** (README: use Nordic UART or USB for the sky plot).
The flag/bit layout matches the SIG LNS 1.0.1 tables as far as I remember them [I]; the T114 author flagged the same
uncertainty for Navigation and the Control Point response layouts (NAVLINK.md 7: "not confirmed against the SIG spec"). **Verify against the SIG PDF
(files.bluetooth.com/download/lns_v1-0-1) in P0**; web search for the tables returned only the document link.

Gaps for a generic LNS client: 1 Hz only; location present with status 3 (a client must read the status bits, not just bit2);
bit 9 semantics are non-standard for "fix mode"; the address scheme (A5).

### A2. NavLink [V NAVLINK.md sections 4-6; `lib/navlink/navlink.h`, `navlink.cpp`]

Custom protocol (version byte 1, `kProtoVersion`). Transports carry the same byte stream:

* **BLE:** service `62d85b40-fb67-4348-9685-fee25e6a0001`, RX `...0002` (write, write-without-response), TX `...0003` (notify). Attributes require an **encrypted + authenticated (passkey) link, even with BLE PIN off** (`links.cpp:249-264`, `SECMODE_ENC_WITH_MITM`). MTU 247 expected; the device never requests anything; byte-stream semantics, so fragmentation is invisible; `max_frame` 240 (HELLO).
* **USB CDC:** same frames, interleaved with NMEA text; frame starts 0xC0, ends 0x00; device sends frames only after the first valid frame received, stops after 30 s of silence, host PINGs every 10 s; no pairing.
* Frame: `0xC0 | COBS(type u8, seq u8, payload, crc16 LE) | 0x00`; CRC-16/CCITT-FALSE (check 0x29B1); one request in flight; 2 s timeout then retry; response type = request|0x80, same seq, first payload byte = status (0 OK ... 11 INTERNAL); requests idempotent; unsolicited NAV_STATE 0x40 and EVENT 0x41 only after `STREAM_SET`; strings = u8 length + UTF-8; little endian; coordinates i32 degrees x1e7; altitude i16 m (-32768 unknown).

| Type | Name | Use for Atlas |
|---|---|---|
| 0x01 | HELLO `ver, client` -> ver, max_frame, features, max_wp, max_rt, max_pts, wp_count, rt_count, store_rev, free_bytes, device_id[8], model, fw | first request; gate everything on `features` (bits: 0 wp, 1 routes, 2 nav, 3 events, 4 track, 5 compass, 6 config, 7 LNS nav) |
| 0x02 / 0x03 | PING / STREAM_SET mask (bit0 nav state, bit1 events, bit2 idle heartbeat) | events give "store changed (rev)" |
| 0x10-0x12 | WP_PUT (count, records), WP_DEL (mode listed/all), WP_LIST (start u16, max u8) | **P2** |
| 0x20-0x26 | RT_BEGIN/POINTS/END (CRC-32, staged, atomic), RT_ABORT/DEL/LIST/GET | P4/P5 (route upload) |
| 0x30-0x33 | NAV_GOTO (stored id or temporary lat/lon), NAV_ROUTE, NAV_CTRL, NAV_STATE_GET | "Go to on the device" |
| 0x50/0x51 | CFG_SET/GET (arrival radius, corridor, alert distances, auto-advance, min heading speed) | optional |
| 0x60-0x63 | TRK_INFO, TRK_READ (start u32, up to 15 points of lat, lon, time u32, alt i16, flags), TRK_CLEAR, TRK_SET | P4 |

Records: **waypoint** = id u32 (host-chosen, **bit 31 = made on the device**), lat, lon, alt i16, radius u16, symbol u8 ("the rest is a host/UI convention"), flags u8 (bit0 hidden), name str <= 24 bytes UTF-8, control characters rejected, empty name rejected (`readWaypoint`, `navlink.cpp:169-185`). No time, no description, no comment, no uniqueness of names (put replaces by id only, `WaypointStore::put`).
**Route point** = lat, lon, flags, label <= 12 bytes. **Limits** (platformio.ini `-DNAVLINK_MAX_WP=128 -DNAVLINK_MAX_RT=16`, `NAV_MAX_ROUTE_PTS 1000`): 128 waypoints, 16 routes of up to 1000 points, state image at most 156 KB in two 160 KB flash slots at 0x9D000, atomic (header last), survives firmware updates; route legs over 200 km refused. Reported live in HELLO (`max_wp`, `max_rt`, `max_pts`, `free_bytes`).
**Track log** (0.7): 128 KB flash ring = **last 8,160 points** at about one point per 10 m (sooner in turns; HDOP <= 5; segments after 60 s without a fix); export via TRK_READ, 15 points per request, so a full log is about 545 requests [V math; time on BLE is [?], estimate 10-30 s at a 15-30 ms interval, I].
Standard outputs while navigating: LNS Navigation, LN Control Point, NMEA `WPL/RMB/XTE` out (USB and NUS); NMEA `WPL/RTE` **in on USB only** (0.10; BLE takes no NMEA input).

### A3. Security and pairing [V `links.cpp:146-191, 359-377`; README "Pairing"]

* IO capability DisplayOnly: the T114 shows a random 6-digit passkey per pairing (it wakes its screen); the central types it (so BlueZ calls the agent's `RequestPasskey`). Bonded afterwards (keys in T114 flash); reconnect needs no PIN.
* The T114 **asks the client to pair 1 s after connect** (`requestPairing`) and **drops an unpaired client after 60 s**. With BLE PIN on (default) an unpaired client gets no NMEA and no LNS notifications; with it off, NMEA/LNS flow unpaired but **NavLink and the Navigation/Control Point still need the passkey**.
* No identity key exchange (`kdist.id = 0`, a Windows workaround), static address: so BlueZ must treat it as a fixed address [I]; address = base address with bit 1 flipped; older firmware used other addresses, so a stale BlueZ cache looks like a new device (README "Address"). A firmware change that adds GATT attributes behind the same address may leave BlueZ with a stale GATT cache [?]; the safe advice is "remove the device in BlueZ and pair again after a T114 update".
* Wrong PIN: link dropped. "Forget paired" on the T114 erases its bonds, BlueZ keeps its key, and the next encryption fails until the host removes the device: the BondLost case Mesh Hop already handles [V `mesh-hop/docs/BLE.md` 5.2].

### A4. GPX and track storage [V `tools/navlink/gpx.py`, CLI]

GPX is **host-side only**: the device never sees XML. Reader: `wpt`, `rte`, `trk` (time/extensions/links ignored). `trk` becomes a route simplified with Ramer-Douglas-Peucker (10 m, tolerance x1.5 until it fits `max_pts`). Waypoints: name cut to 24 bytes; `ele` to alt; **`sym` is ignored in practice (the CLI always sends symbol 0**, `navlink_cli.py:200`). Ids: `crc32("gpx:<file name>:<kind>:<index>") & 0x7FFFFFFF`, so re-uploading the same file name replaces (a renamed file duplicates). Writer (`write_gpx`): GPX 1.1, `wpt` with ele and name only, one `trk` with a `trkseg` per segment start, `trkpt` with ele and time; **no `sym`, `desc`, `cmt`, `extensions`**. Track points on the device carry no speed, HDOP or accuracy.

### A5. Stable vs in flux, gaps, ambiguities

| # | Finding | Mark |
|---|---|---|
| 1 | `docs/NAVLINK.md` header still says "design, protocol version 1, **not implemented in the firmware yet**" while section 10 says 0.4-0.10 implemented. A second implementer cannot tell which is true without the roadmap. | V |
| 2 | Spec is good for requests (byte examples section 5.6, `tools/test/navlink_test.py` vectors) but **responses have no byte vectors**, and several details live only in code: TRK_READ per-frame limit (15), WP_LIST packs about 5 records per frame (43-byte maximum) with no "total fits" guarantee, RT_LIST entry layout is stated, `NAV_STATE` offsets are stated. A C++ client can follow the doc plus `navlink.py`; it should not need the firmware, but must read `navlink.py` for gaps. | V |
| 3 | **Waypoint model is thin**: no timestamp, no description, symbol is an unregistered u8 (host convention), name 24 bytes, no uniqueness. A round trip Atlas -> T114 -> Atlas loses time, description and symbol names unless Atlas keeps them locally by id. | V |
| 4 | **Id hazards for sync**: host-chosen u32; GPX ids depend on the file name; device marks use `0x80000000 | n` with n "not reused while a *later* one exists" (NAVLINK.md 6.2): deleting the newest mark lets the next mark reuse its id with different coordinates, while a host that already imported the old one keeps a stale record. Deletes have no tombstone; `store_rev` increments on change but is **not queryable as "changes since rev"**. Whether `store_rev` survives a reboot [?] (HELLO returns it; `parseState` restores `rev`? not checked). | V/I |
| 5 | NMEA `WPL` import names the id `crc32("nmea:"+name)`: a name already present **moves** that waypoint; names are therefore a second, implicit key (USB path). | V |
| 6 | One BLE client at a time. Anything else holding the link (a phone, BlueZ auto-connect of a *Trusted* device) makes the T114 invisible to Atlas. The launcher sets `Trusted=true` after every successful Pair() (`cp0_bluez_dbus_client.cpp:901-920`, [V]) which turns on BlueZ auto-connect (Mesh Hop documents the effect, `BLE.md` 3 risk 5 [V]). | V/I |
| 7 | LN Control Point response layouts and Navigation flags are "not confirmed against the SIG spec" (NAVLINK.md 7). Atlas should not depend on them (NavLink covers the same functions). | V |
| 8 | NavLink HELLO answers `BAD_PARAM` for a different `ver`; a trailing-bytes rule lets later versions append *response* fields, but **record arrays (waypoints, points) have no length prefix per record**, so adding a waypoint field needs new message types or a feature bit, not a quiet append. | V/I |
| 9 | LNS 1 Hz is fixed even when the GPS runs at 5 or 10 Hz; NUS carries every fix at the GPS rate. | V |
| 10 | USB-only features: NMEA input, no pairing. BLE-only: LN Control Point. Both: NavLink. A client must not assume a feature from the transport; use HELLO `features` and the DIS firmware string (>=0.4 waypoints, 0.5 routes, 0.7 track, 0.10 NMEA in). | V |
| 11 | README says Nordic UART NMEA over BLE is "full NMEA text" in 20-244 byte notifications: lines are split across notifications, so a client needs a stream splitter (Atlas has `NmeaSplitter`). | I |
| 12 | The T114 has no compass: heading only above 3 km/h (`LNS_HEADING_MIN_KMH`). | V |

**Is there a spec a second implementation can follow without reading firmware?** Mostly yes for requests; no for responses and edge cases.
Missing spec items to ask for or add to the T114 repo are in section 8.2.

---

## B. The Deck Atlas side

### B1. Architecture for position today [V]

* `core/gps_port.hpp`: injectable serial-port layer, **no send call by design**; `core/gps_link.hpp`: `GpsLink`, a non-blocking state machine ticked from the app's 100 ms LVGL timer (no thread) that finds a port, sniffs the speed, locks on two valid NMEA sentences, loses the port after 10 s of silence; `core/gps_fix.hpp`: `FixTracker` folds RMC/GGA/GSA/GSV into `Fix` (kind 0/2/3, lat, lon, alt, speed, course, hdop, sats, utc, `fix_ms`), `GpsStatus` (Kind Off/NoDevice/NoReceiver/NoAccess/Searching/Fix2D/Fix3D, stale after 5 s, sky, GSA, DOP, `GpsLinkFacts`); `core/gps_chip.*` (chip levels); `core/position_state.*` writes `position.state` (<= 1 Hz, atomic, in `$XDG_RUNTIME_DIR/applaunch`, `source=usb:...`); `ui/atlas_gps.cpp` starts the reader (`PosixGpsPorts`, or a fake feed in demo mode), draws the dot, chip and follow; `ui/atlas_gps_page.cpp` status page; settings keys `gps=off|auto`, `gps_port`, `gps_speed` (`core/settings.hpp`).
* **Thread model:** LVGL thread only for GPS; one `Worker` thread (`ui/worker.hpp`) for slow disk work, results marshalled back to the LVGL thread. A BLE source fits the Mesh Hop pattern: `sd_bus_process()` without waiting from the same 100 ms tick [V `bluez_backend.hpp`].
* **Places/tracks: none** (README "no places, tracks or area download yet"; roadmap item 2 in `docs/DEVELOPMENT.md`). The engine already has marker layers (2,000 markers, 32-byte labels, kinds incl. WAYPOINT, labels from zoom 14) and track layers (20,000 points, up to 8 layers) [V `cp0_map_overlay.h:15-25`, `cp0_map_widget.h:74-85`]. The track layer is append-only, so **no segment breaks** (a GPX with several `trkseg` draws a joining line) [I]: ask for a segment-break call or use one layer per segment.
* **Lifecycle:** GPS and `position.state` "work only while the app is in front" (README Known limits); the `.desktop` has no `X-Background` today. Track recording and a held BLE link while hidden need the multitasking contract (APP-CONTRACT section 13).
* **Tests/scenes harness:** 8,843 unit checks, 38 headless scenes at the QA sizes, a `FakeGpsPorts`, `gen_nmea.py` feeds, `DECKATLAS_GPS_FEED` demo mode, board tests in `tests/BOARD-TESTS.md`; `tests/test_package.cpp:56-63` **bans write/send/O_RDWR in the GPS sources** (listen-only invariant).

### B2. Where a BLE source plugs in

Introduce a small interface above `GpsLink`: `PositionSource { configure(); tick(now); GpsStatus status(now); GpsLinkFacts facts(now); }`. `GpsLink` (USB) implements it unchanged; new `BleLnsSource` builds a `Fix` directly from the LNS decoder and a link state from the BLE state machine. The app, chip, status page and `PositionStateWriter` already consume `GpsStatus`, so they need only: the new link states (BLE steps), `link.port = "ble:AA:BB:..."`, `link.device = "T114-GPS"`, `source=ble:<addr>`. The `NmeaSplitter`/`FixTracker` path stays for the optional Nordic UART feed (full sky plot, GPS rate) without new parsing code [I].

### B3. BLE stack on Linux boards: recommendation and precedent

**BlueZ over D-Bus with sd-bus loaded by `dlopen("libsystemd.so.0")`** (Mesh Hop's decision, `mesh-hop/docs/BLE.md` 2.3: nothing new in the shared build, no GLib loop in an LVGL app, "Bluetooth is not available" without bluetoothd). `hcitool`/raw HCI is deprecated and cannot do GATT well; `bluetoothctl` on stdin (Net Toolbox style) is too fragile for GATT. [V precedent, I recommendation]

How the other apps do it [V]:

| App | Stack | Pairing | Hardware-verified? |
|---|---|---|---|
| Mesh Hop (`core/ble/bluez_backend.cpp`, 1,071 lines, `IBleBackend`, `BleLink` state machine, `FakeBle`, mock BlueZ test) | sd-bus, own agent (`KeyboardOnly`, **not default**), `Device1.Pair`, `AcquireNotify` | passkey typed in the app's PIN box | **No**: simulated BlueZ only (0.5.0) |
| mmWave Radar (`core/bluez_backend.cpp`, 912 lines, `BleSys`) | sd-bus, discovery windows, backoff 2-30 s | none (no bonding) | **Yes** (HLK-LD2451, owner's board) |
| Launcher (`cp0_bluez_dbus_client.cpp`, GDBus) | default agent `KeyboardDisplay`; Settings > Bluetooth: Pair/Connect/Trust; `RequestPasskey` bridged to the UI; scan has no LE filter | passkey typed in the launcher | audio/HID yes |
| Cassette | PipeWire/PulseAudio via libpulse; reads `status.state bt_audio_dev`; "an app never pairs" (APP-CONTRACT 5b) | launcher pairs | yes |

Two copies of a BlueZ backend already exist (Mesh Hop, mmWave) and have drifted; a third copy in Atlas is the cheap path, a shared `apps/_common/bluez` the clean one (decision Q5).

* **Who owns the adapter:** bluetoothd owns it; every user may call `org.bluez` (D-Bus policy, no group needed) [V `BLE.md` 2.1]. Several clients can each hold a connection to *different* devices; the launcher is the default agent and keeps that role if apps register their own non-default agent (BlueZ asks the agent of the process that called `Pair()`). A GATT access on an unpaired link makes BlueZ ask the *default* agent (the launcher), so Atlas must `Pair()` first [V Mesh Hop doc].
* **bluetoothd availability:** Pi Zero 2 W, 3A+ (BT 4.2), 4B, 5 (BT 5.0), Orange Pi Zero 2W and HackBerry CM5 (BT 5.0) have Bluetooth hardware [V report 021 table; HackBerry hci0 up, 3A+ hci0 up, Orange Pi hci0 present/down in 021 probes]. Deck: BlueZ 5.82, bluetoothd active [V `BLE.md` 2.1]. x86 tablet: BlueZ is installed by the port (X3) [V report 028]. `Recommends: bluez`; without it Atlas keeps USB. Whether bluetoothd runs and `hci0` is powered on each board **[?, probe at P0]**; Atlas must never power the adapter on itself (mmWave rule).
* **Coexistence:** Zero 2 W and 3A+ share one radio between Wi-Fi and Bluetooth; the deck's keyboard is **Classic HID** [V], LE scans can make it stutter (Net Toolbox warning [V report 054 5.1]). Rules to copy from Mesh Hop/mmWave: scan only on a user request in a 10 s window, LE-only filter, stop before pairing, then connect by address; backoff 2/4/8/15/30 s; `Disconnect` on exit. **Cassette (A2DP) active while a T114 LNS link runs** [?]: LNS traffic is tiny, but A2DP + LE + Wi-Fi on a Zero 2 W's one chip is the stress case to test.
* **Multiple clients:** the T114 takes one central. Document "a phone connected to the T114 hides it from the deck, and the reverse" (same as MeshCore [V]). Also warn that the launcher's Trusted auto-connect can hold it (A5 #6).

### B4. UI additions (to be drafted as screens on a canvas first, per the owner's rule and `docs/APP-GUIDELINES.md`)

* Settings > GPS receiver: new row **Source** (USB / Bluetooth / Auto), a **Bluetooth GPS** page (found devices: name, signal, "paired"; scan row with the first-use warning; Pair with a 6-digit box "type the digits shown on the T114"; Forget), and a status line with the BLE step. Row affordance rule: chevron / grey info / action dot on every row.
* GPS status page: source line ("Bluetooth LNS: T114-GPS, fw 0.10.0, battery 83 %"), satellites used/in view and HDOP from Position Quality; **no sky plot over LNS** (state "Not sent by LNS" or fall back to the Nordic UART feed).
* **T114 device page** (P2): HELLO facts (model, fw, waypoints n of max, routes, free space, track points), **Send places**, **Receive waypoints**, Clear on device (asks), Go to (on the device).
* **Places** (P3): list (name, distance, symbol, chevron/dot), detail (rename, edit coordinates, delete, Send to T114, Show on map), "Add here" from the position, long-press / Ctrl+O menu. Map: waypoint marker layer, tap selects. A fourth **Places tab** vs a page in the Map menu depends on the tab strip at 320x480 (Q8).
* Settings keys (`settings.conf`, launcher-style): `gps_source=usb|ble|auto`, `gps_ble=<AA:BB:...>`, `gps_ble_name=<text>`; the address is not a secret but is private: never logged beyond the app log, never in position.state beyond `source=`.
* Scene sets: new scenes at 640x480, 480x320, 320x480, 480x640, 800x480, 720x720 (the QA sizes) for: no Bluetooth, scanning, found list, pairing box, connected-searching, locked, lost/reconnecting, BondLost, the device page with counts, Places list/detail/empty, import/send results, send errors (full, busy).

---

## C. Interoperability design

### C1. Data flow (text)

```
 T114 (nRF52840)                                        Deck (Linux, BlueZ)
 GNSS --> TinyGPS --> LNS 0x2A67/0x2A69 (1 Hz, notify) ---+
                  \-> NUS NMEA (every fix, optional) -----+--> BluezBackend (sd-bus, 1 thread)
 flash store: waypoints/routes/track <-> NavLink RX/TX ---+        |  (one BLE connection, one adapter user)
                                                                   v
                                                  BleLink state machine (scan/pair/connect/reconnect)
                                                    |            |                 |
                                              LnsDecoder     NmeaSplitter      NavLinkClient (HELLO, WP_*, TRK_*)
                                                    |        (FixTracker)            |
                                                    v            v                   v
                                            PositionSource -> GpsStatus      PlacesStore (GPX files + sync journal)
                                                    |                                |
                          chip, dot, follow, status page, position.state      map marker/track layers, Places UI
```

### C2. LNS to `position.state` and the GPS chip

| LNS | Atlas `Fix` / state | `position.state` |
|---|---|---|
| status 1 + bit 9 | `Fix3D` | `fix=3` |
| status 1, no bit 9 | `Fix2D` | `fix=2` |
| status 3 (last known) | stale: hollow dot, chip "stale" levels, `age` counted from last status 1 | `fix=0` (never publish last-known as a fix) |
| status 0 or no notification yet | `Searching` (connected, no fix) | `fix=0` |
| lat/lon sint32 x1e-7 | `lat`, `lon` | `lat`, `lon` |
| elevation sint24 x0.01 m | `has_alt`, `alt_m` (3D only) | `alt_m` |
| speed u16 x0.01 m/s | `speed_mps` | `speed_mps` |
| heading u16 x0.01 deg (only >= 3 km/h) | `course_deg` (< 0 when absent) | `course_deg` |
| UTC 7 bytes | `utc` ISO string | `utc` |
| PosQuality HDOP (x0.2) | `hdop` and `acc_m = accuracy_from_hdop` (HDOP x5 m, 3..100) | `hdop`, `acc_m` |
| sats in solution / in view | `sats_used`, `sats_view` | `sats_used`, `sats_view` |
| arrival time of the notification (CLOCK_MONOTONIC) | `fix_ms` (BLE jitter makes the device clock useless for age) | `mono_ms` |
| device address | `link.port = "ble:<addr>"`, `link.device = name` | `source=ble:<addr>` |

Stale rule: 5 s without a status-1 notification (the T114 sends 1 Hz) is stale; no notification for 10 s with the link up is "lost, reconnecting".
`link.sentences_per_s` becomes notifications per second. Decode defensively: unknown flag bits ignored, fields consumed in flag order, a short value drops the notification and counts a decode error [I].
Unit tests need a fake BLE peer that replays recorded notification bytes, including truncated ones.

### C3. Waypoints to a Places model

```
Place { local_id (u64), name (UTF-8, any length), lat, lon, ele (opt), time (created, opt), sym (string), desc/cmt (opt),
        radius_m (opt), group/source ("local" | "import:<file>" | "t114:<device_id>"),
        device links: map device_id(8 bytes) -> { wp_id (u32), last_sent_rev, device_name (<=24 bytes) },
        mtime, deleted (tombstone) }
```

* **Names:** T114 limit 24 bytes UTF-8 cut on a character boundary; Atlas keeps the full name locally and sends a cut copy, remembering that the cut happened. Control characters are stripped before send (device rejects them).
* **Symbols:** T114 symbol is u8 with no registry. Atlas keeps GPX `sym` strings and uses u8 0 until a table is agreed (Q on the T114 repo); a table of 8-16 symbols is proposed in section 8.2.
* **Time/description:** not carried by NavLink; kept only in Atlas. Waypoints received from the device get `time = import time`, marked "time unknown on device".
* **IDs and duplicates:** Atlas assigns `wp_id` for sends from a per-device counter stored in the sync journal (not crc of a file name), bit 31 clear. A received device waypoint is matched by `(device_id, wp_id)` first, else by (same name and within 5 m) as a duplicate; marks (`bit 31`) get names kept (`Mark 7`) and a note that ids may be reused (A5 #4), so a mark is re-validated by coordinates on every receive.
* **Elevation:** i16 metres (-32768 unknown); GPX `ele` rounds to metres.

### C4. Sync rules (staged)

P2: **explicit actions only**: "Receive waypoints" (device -> Atlas: add new, update ones whose coordinates or name differ after asking once in a summary "3 new, 2 changed"); "Send places" (Atlas -> device: selected or all; replaces by id; reports FULL before sending using HELLO limits). No automatic deletes either way.
P6: journal per device with last seen `store_rev`; **tombstones in Atlas**; conflict policy "device wins for marks, Atlas wins for places it created", always showing a preview; deletes propagate only when the user approves the preview. Needs T114 support (section 8.2): changes-since-rev, stable ids, timestamp.

### C5. Offline store and files

* **Canonical store: GPX 1.1 files** (the owner's interchange format and what both sides speak), under the shared neutral folder `~/.local/share/cyberdeckzero/` (the folder report 054 6.2 already designates; apps must not write into another app's folder [V]): `places/places.gpx` (all `wpt`), `tracks/<date-time>.gpx`, `routes/<name>.gpx`. Atlas-only data (sync journal, device links, tombstones, local ids) goes in `places/places.sync` (key=value or small JSON, atomic write via the existing `write_file_atomic`). Reason: GPX cannot carry our sync metadata portably and `<extensions>` are dropped by most tools, so keeping the journal beside the files stays lossless for third-party GPX.
* JSON-only store rejected: it adds a second format with no benefit; GPX read/write is needed anyway for P4.
* Import/export by USB stick or SD: the existing file browser (`core/browser.*`) with GPX files; export copies the GPX.
* Overlays for other apps (Mesh Hop): the report 054 6.2 `overlays/deck-atlas.csv` can be written from the places list later (decision outside this plan).
* **Privacy:** positions never leave the deck: no network path in BLE/NavLink code; BLE addresses and names of the user's device stay in `settings.conf` (0600) and are not logged beyond the app log; tracks are only written by user action; a test greps the BLE/NavLink sources for sockets and curl as `test_package.cpp` does for the GPS.

---

## D. Future: routes, GPX tracks, sync (architecture and recommendation)

* **GPX 1.1 library:** write a **small own tolerant pull parser + writer** (MIT, about 400-600 lines: elements `wpt/rte/rtept/trk/trkseg/trkpt/name/ele/time/sym/desc/cmt`, attributes `lat/lon`, entities, CDATA, namespaces by local name, BOM, size cap, streaming for 20,000-point files). Alternatives (expat MIT, pugixml MIT, tinyxml2 zlib) are fine licence-wise but add a dependency to every package and a DOM costs RAM on 512 MB boards for big tracks; use `gpx.py` and `paris.gpx` plus our own fixtures as golden tests, and round-trip against the T114 `write_gpx` output.
* **Track recording:** Atlas records from the `Fix` stream (any source) with the same decision rules as the T114's recorder (10 m, 25 degree turn, HDOP <= 5, new segment after 60 s without a fix; `lib/navlink/tracklog.h` `RecorderConfig`), implemented as our own MIT code from the documented rules; writes a GPX incrementally (append `trkpt`, close on stop) so a power cut keeps the file. Needs `X-Background=run` for recording while hidden (multitasking contract) [I].
* **Reading the T114 track:** TRK_INFO + TRK_READ (about 545 requests for a full log) into a GPX `trk` with `trkseg` per segment flag; skip damaged records (flag 0x80); the log is last 8,160 points (about 80 km), so tell the user when the log wrapped (`first_time`).
* **Routes to the T114:** device accepts up to 16 routes of 1,000 points, simplified by the host (RDP, growing tolerance) with labels of 12 bytes; Atlas ports `fit()` (own code) and refuses before upload if HELLO limits are exceeded.
* **Routing engine options (license-clean, offline, Pi-class)** [I from general knowledge; sizes and licences to be re-checked before any adoption]:

| Option | Licence | Fit |
|---|---|---|
| Valhalla (C++ library, tiles) | MIT | feasible on Pi 4/5 with a regional tile set; heavy preprocessing on a PC; too heavy for 512 MB boards; ships as a second process |
| OSRM | BSD-2 | RAM-hungry preprocessing and serving (graph in RAM); no |
| GraphHopper | Apache-2 (Java) | JVM on a Pi Zero 2 W: no |
| BRouter | MIT (Java) | good for hiking/bike, segment files (about 10-100 MB per 5-degree tile), JVM again: no on the small boards |
| **Own router** on a prebuilt compact graph | own MIT | OSM-derived road/path graph built on the PC from an extract (ODbL data, credit required), loaded with mmap, A* with a few hundred KB-few MB per city/region |
| Waypoint route, straight legs | own | immediate, no data licence issue |

  **Recommendation:** P5a = waypoint routes (tap points on the map, great-circle legs, length, export GPX `rte`, upload to T114); P5b (only if the owner wants roads) = a PC-side tool (`tools/`) that turns an OSM extract into a compact graph file the app mmaps, plus an own A* router; keep Valhalla as an optional external service on Pi 4/5/HackBerry, never required. OSM data is ODbL: attribution and the share-alike of derived databases apply to the graph file [I]; the owner decides whether graph files are distributed.
* **Sync direction/protocol needs for P6:** Atlas is the primary editor (screen, keyboard), the T114 is the field copy: places Atlas -> device (full set up to 128), marks device -> Atlas, tracks device -> Atlas (pull), routes Atlas -> device. Protocol needs: changes-since-rev or a store digest, tombstones or an id that is never reused, a timestamp per waypoint, and a TRK_READ "since time" (section 8.2).

---

## E. Risks, unknowns, and what only hardware can show

| # | Item | Why it matters | Mark |
|---|---|---|---|
| 1 | Passkey pairing through BlueZ with a DisplayOnly peripheral on our boards (agent `RequestPasskey`, 60 s agent timeout, T114's 60 s drop) | whole plan depends on it; Mesh Hop's version never met a real board | ? |
| 2 | Address type seen by BlueZ (public vs random static), bond persistence across T114 reboot, behaviour after T114 firmware update (stale GATT cache) | reconnect without a PIN | ? |
| 3 | LNS cadence and latency on BlueZ (notify arrives at 1 Hz? jitter?), MTU (expected 247), NavLink throughput (WP_LIST, TRK_READ about 545 requests), write-without-response vs `WriteValue` | UX of sync and responsiveness of the dot | ? |
| 4 | Reconnect after the T114 sleeps its screen (streaming continues), powers off (System OFF; only RST wakes), or goes out of range; BlueZ auto-connect after Trusted | "just works" expectation | ? |
| 5 | Range and power: BLE range handheld to a deck on the belt; T114 battery cost of an always-connected link; Zero 2 W power with scanning | field use | ? |
| 6 | Radio sharing: Zero 2 W / 3A+ with a Bluetooth Classic keyboard + Wi-Fi + LE link (key lag during scan/link); Cassette A2DP at the same time | owner rules about keyboard latency | ? |
| 7 | Concurrency with Meshtastic (wrapped upstream UI, draft) and Reticulum BLE (`python3-bleak` recommended, "not used by this version's pages") and Mesh Hop BLE: each may scan or hold the adapter; the T114 itself is single-client | conflicts are about one adapter and one peripheral, not about two clients to one adapter (BlueZ allows several) | I |
| 8 | Whether the launcher's Settings > Bluetooth can pair an LE-only T114 (scan has no LE filter; keyboard-less passkey entry via the OSK) | alternative to an Atlas-owned pairing page | ? |
| 9 | App hidden / launcher freeze: does the BLE link and track recording survive (APP-CONTRACT 13), and does the T114 stay held | background recording | ? |
| 10 | Boards: Orange Pi Zero 2W BT works under our image; HackBerry and Pi 5 desktop images may have another default agent running (wf-panel/blueman) racing the launcher's | pairing prompts | ? |

**Board tests to run (owner, short per the quality bar):** deck (Zero 2 W, 640x480) with the real T114: pair, LNS dot walking outdoors for 10 minutes, kill/restart T114, unplug/replug; one 800x480 Pi 4B/5 board; one portrait board; keyboard typing during connect and during a WP sync; Cassette playing during LNS. A phone connected to the T114 first (expected: invisible to the deck).

---

## F. Interface sketches

### F1. Decoder (pure, unit tested)

```
struct LnsLocationSpeed { bool speed, loc, elev, heading, utc; double v_mps, lat, lon, ele_m, hdg; Utc t; int status /*0,1,2,3*/; bool fix3d; };
bool decode_location_speed(const uint8_t*, size_t, LnsLocationSpeed&);   // false: too short for the flags
struct LnsQuality { int used=-1, view=-1; double hdop=-1; int status; };
bool decode_position_quality(...);
GpsStatus to_status(const LnsLocationSpeed&, const LnsQuality&, int64_t now_ms, const BleFacts&);
```

### F2. NavLink client (core, no LVGL; transport-agnostic)

```
class ByteLink { virtual size_t write(const uint8_t*, size_t)=0; virtual size_t read(uint8_t*, size_t)=0; };   // BLE (RX/TX) or USB
class NavLinkClient {   // one request in flight, 2 s timeout, 3 tries (as navlink.py)
  Result hello(Hello&);                               // gates features
  Result wp_list_all(std::vector<WaypointRec>&);      // pages of start/max, stops at total
  Result wp_put(const std::vector<WaypointRec>&);     // batches that fit max_frame
  Result wp_del(ids / all);  Result goto_wp(id);  Result trk_info(...);  Result trk_read_all(cb);
  Result rt_upload(...);                              // P5
};
```
Framing code (COBS, CRC-16, CRC-32) is written again in MIT C++ from the spec and checked against the byte vectors in NAVLINK.md 5.6 and `navlink_test.py`; **never copy from the firmware's GPL-adjacent files** (the repo is MIT, but `boards/` and `variants/` follow Meshtastic's GPL pin map; nothing there is needed).
Writes exist only in this module and only on explicit user actions; the LNS/GPS sources remain subscribe-only, and `test_package.cpp` gets a second list for the NavLink sources (writes allowed, sockets and curl banned).

### F3. Message table for Atlas first use

| User action | Messages | Result shown |
|---|---|---|
| Connect | pair; discover; subscribe 0x2A67/0x2A69; subscribe NavLink TX; HELLO; STREAM_SET 2 (events) | device page facts |
| Receive waypoints | WP_LIST pages | "3 new, 2 changed, 0 same" preview, then apply |
| Send places | check `max_wp`, `free_bytes`; WP_PUT in batches; WP_LIST to verify | "Sent 5; device has 22 of 128" |
| Go to | NAV_GOTO (id) | device page state line |

---

## G. Phased plan

Sizes: S = about a day of agent work plus board test, M = a few days, L = a week or more. Every UI phase is drafted as screens on a canvas and reviewed first.

### P0. Spike on hardware (S-M)
* **Scope:** a probe tool (not packaged; the Mesh Hop `ble_probe` pattern) that, on the deck and one more board, with the owner's T114: scans, pairs through our own agent with the passkey shown on the T114, connects, subscribes LNS and NUS, writes HELLO and WP_LIST over NavLink, logs MTU, notify rate, times, address type, reconnect after power cycle, behaviour with the keyboard and with Cassette. Plus the same HELLO/WP_LIST from a PC with `tools/navlink/navlink_cli.py --usb` to prove the firmware side independently of BlueZ.
* **Deliverables:** a short results report (facts for section E), the confirmed LNS/Navigation bit tables from the SIG PDF, a go/no-go on BlueZ passkey pairing, a decision on `Pair()` in Atlas versus the launcher page.
* **Tests:** the probe's own PC mock (Mesh Hop's `mock_bluez.py` pattern) for CI; board: the owner runs the numbered steps.
* **Depends on:** T114 (section 8.2, none blocking); launcher: confirm A5 #6 behaviour and whether its Bluetooth page can pair an LE-only device.
* **Risks:** pairing fails on BlueZ (fallback: pair in the launcher, Atlas only connects).

### P1. LNS position source (M)
* **Scope:** `PositionSource` interface; BlueZ backend (new copy or shared), `BleLink` state machine (scan window, pair, connect, reconnect, BondLost, adapter off), `LnsDecoder`, `BleLnsSource`; Settings: Source row, Bluetooth GPS page, PIN box; chip and status page BLE states; `position.state` with `source=ble:`; Atlas handles any LNS device, T114 specifics only via DIS/UUIDs.
* **Deliverables:** code, docs (USER-GUIDE, README, CHANGELOG, decisions), scenes at all QA sizes, `Recommends: bluez`.
* **Tests:** unit tests on the decoder with captured bytes and malformed values; the whole state machine on a **fake BLE peer** (scripted: pairing OK/wrong PIN/cancel, notifications at 1 Hz, silence, disconnect, address change); `test_package` extended (LNS sources have no write/CCCD-only); scenes; board: T5-style test with the T114 (walk, follow, restart).
* **Depends on:** launcher: none required; T114: none.
* **Risks:** radio sharing, battery of Zero 2 W, owner's keyboard latency. **Size M.**

### P2. Waypoints send/receive (M)
* **Scope:** `NavLinkClient` (framing, HELLO, WP_LIST/PUT/DEL, events), minimal `PlacesStore` (GPX wpt read/write, sync journal), the **T114 device page** with Receive/Send/Go to; error texts (FULL, BUSY, NOT_PERMITTED, timeout); USB transport optional (needs a read-write port layer, a separate decision, Q3).
* **Deliverables:** code, protocol doc in Atlas `docs/NAVLINK-CLIENT.md` (which messages are used, limits), fixtures, scenes.
* **Tests:** conformance vectors (NAVLINK.md 5.6 and `navlink_test.py`), a **fake NavLink device** (C++ port of `tools/test/navlink_sim.cpp` logic written fresh) for round trips incl. FULL, BUSY, retry on lost response, MTU 23 fragmentation; GPX golden files; scenes at all sizes; board: send 10 places, receive marks made with *Mark here*.
* **Depends on:** T114 firmware: frozen spec and response vectors would make this safer (section 8.2); none blocking. Launcher: none.
* **Risks:** id reuse of marks, 24-byte names, symbol loss. **Size M.**

### P3. Places UI (M-L)
* **Scope:** Places list and detail pages, add here, rename, delete, map marker layer and selection, import/export GPX via the file browser, Send selected, search/sort by distance, empty/full states.
* **Deliverables:** screens reviewed on a canvas first, code, docs, scenes at six sizes.
* **Tests:** model tests (sorting, distance, dedupe), scenes, app-design QA, board test of touch and keys.
* **Depends on:** none (engine marker layer enough: 2,000 markers). **Size M-L (many sizes).**

### P4 (later). GPX tracks (M-L)
Record from any source, list/show/export, read the T114 track log, track layer with segments (**launcher request: segment break in the track layer**), `X-Background` for recording. T114: optional "since time" read.

### P5 (later). Routes (L)
P5a waypoint routes + upload to the T114 (`RT_*` with CRC-32, RDP fit); P5b optional own router on a PC-prebuilt graph. Decisions on data licence and size.

### P6 (later). Sync (M-L)
Journal, tombstones, preview, conflict policy; needs T114 changes (section 8.2).

### 8.1 Requests for launcher-dev
1. Confirm in code and on a board whether Settings > Bluetooth can scan, pair and show a passkey prompt for an LE-only peripheral (no audio class), and document it.
2. Document, or make optional, `Trusted=true` after Pair for LE peripherals (BlueZ auto-connect holds a one-central device such as the T114 when Atlas is not running).
3. (P4) Map engine: a track-layer segment break (or per-layer style) so GPX with several segments draws correctly.
4. (P4) Confirm `X-Background=run` semantics for a held BLE link and an open file.
5. Optional: a `board.state` hint that BlueZ and `hci0` exist, so Atlas can say "Bluetooth is not available" without probing D-Bus.

### 8.2 Requests for T114 firmware / repo
1. Fix the `NAVLINK.md` status line (implemented through 0.10) and **freeze NavLink v1** with a version table (which firmware has which message).
2. Add **response byte vectors** (HELLO, WP_LIST, TRK_READ, RT_LIST, NAV_STATE) to `navlink_test.py` and a machine-readable vector file, so a C++ client can test without a device.
3. **Waypoint timestamp** and a **symbol table** (the 16 symbols the device UI could show), as new message types or a feature bit (record arrays have no per-record length, A5 #8). Optional description if cheap.
4. **Never reuse mark ids** (or expose a persistent counter), and add a **changes-since-revision** query or a store digest; state whether `store_rev` survives a reboot.
5. DIS: add serial/device id so a chooser can name the unit; keep the firmware string parsable.
6. Make "needs pairing" detectable (an authentication error on a protected read, or a readable status characteristic) so a client can tell "not paired" from "no data yet"; consider shorter feedback than a silent 60 s drop.
7. Consider a Service Changed indication or a documented "remove the device after a firmware update".
8. LN Control Point and Navigation: confirm layouts against the SIG spec (optional for Atlas).
9. Optional: NUS input channel or NavLink NMEA-free path stays as is; a BLE LNS rate setting (1 Hz fixed today).

### 8.3 Owner decisions (recommendation first)

1. **Pairing owner.** Pair inside Atlas (own non-default agent, PIN box) or only in the launcher? **Recommended: inside Atlas, and also accept a device already paired in the launcher.**
2. **Listen-only rule.** Keep "listen-only by construction" for GPS/LNS sources and allow writes only in a separate NavLink module on explicit user action? **Recommended: yes; sending is never automatic.**
3. **USB NavLink in P2?** Add a read-write USB path to the T114 (no pairing, faster tests) or Bluetooth only? **Recommended: BLE first as asked; USB only if P0 shows pairing problems.**
4. **Position over NUS too?** Also read the Nordic UART NMEA for the sky plot and 5-10 Hz? **Recommended: not in P1; add as an option in P1b after LNS works.**
5. **BlueZ code reuse.** Third copy in Atlas, or extract a shared `apps/_common/bluez` first (Mesh Hop and mmWave then migrate)? **Recommended: third copy now with a drift note, shared extraction as its own task later.**
6. **Canonical store.** GPX files plus a small sync journal in `~/.local/share/cyberdeckzero/places/`? **Recommended: yes.**
7. **Sync policy P2.** Explicit Send/Receive with a preview, no deletes propagated? **Recommended: yes; real sync only in P6 after the T114 changes.**
8. **Where Places live in the UI.** A fourth tab, or a page from the Map menu and Ctrl+O? **Recommended: a page from the menu at first (the tab strip is tight at 320x480); revisit in P3 drafts.**
9. **Waypoint limits.** Truncate names to 24 bytes silently, or warn per place? **Recommended: warn once in the send summary and keep the full name locally.**
10. **Scanning etiquette.** Scan only on request (10 s window, LE only, warning on Zero 2 W/3A+) and connect by remembered address? **Recommended: yes, same as Mesh Hop.**
11. **Routing.** After waypoint routes, build a PC-side graph tool with an own router, or keep Valhalla as an optional external service? **Recommended: own router later; no engine required on the boards; decide data licence handling then.**
12. **T114 firmware changes.** Ask the T114 owner to do section 8.2 items 1-4 before P2 starts? **Recommended: items 1 and 2 before P2, items 3 and 4 before P6.**
13. **Background.** Should a held BLE link and track recording run while Atlas is hidden (`X-Background=run`, needs the multitasking contract)? **Recommended: not before P4.**

---

## Not verified in this study
No hardware was touched. The SIG LNS tables (Navigation flags, Control Point opcodes, Position Status values) are from memory and the T114 doc; the SIG PDF was not retrievable by search. BlueZ behaviour with the T114 (passkey, address type, GATT cache) is inferred from Mesh Hop's documented BlueZ facts and the T114 source. Routing-engine sizes and licences are general knowledge to be re-checked at P5. `store_rev` persistence on the T114 was not traced.

## Owner rulings of 2026-12-05 (after the study)
1. **Pairing owner: launcher only.** Atlas never pairs; the T114 is paired in Settings > Bluetooth (passkey typed there). Consequence: P0 must prove the launcher can scan, pair and bond an LE-only DisplayOnly peripheral (item E8); if it cannot, a launcher-dev change comes before P1 (LE-only scan filter, passkey prompt for non-audio devices, no auto-Trust that holds the T114's only connection). Atlas connects by remembered address to a bonded device.
2. **Writes:** GPS and LNS stay subscribe-only; writes only in a separate NavLink module on explicit user action (Send).
3. **Decisions 4-13 accepted as recommended** (Nordic UART NMEA later; third BlueZ copy now, shared library later; GPX files plus a small sync file as the store; explicit Send/Receive with preview, no deletes until P6; Places as a page from the Map menu; warn once on names over 24 bytes; scan only on request; own router on a PC-built graph later; T114 spec fixes requested before P2; no held BLE link while hidden before P4).
4. **P0 spike board: seveninch (Pi 4B)** with the owner's T114.
