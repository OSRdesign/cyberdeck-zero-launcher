# 066: VHS network camera (Seeed XIAO ESP32S3 Sense): plan

Date 2026-12-15. A read-only plan: no repository file was changed, nothing was built, flashed or installed, no board was
touched. Public documentation was read on the web (listed in "Sources").
Subject: VHS (`apps/vhs` in `C:\CLAUDE\zero7\cyberdeck-zero-apps`, main 737fde2, VHS 0.8.0 published) and a new firmware
of our own for the XIAO ESP32S3 Sense.

**Owner decisions in force (the brief of 2026-12-15):**
- **(1) Our own firmware** for the XIAO, in a new public repository (PlatformIO, like `cyd-mmwave-radar` and
  `plant-a-seed`), giving MJPEG video, a snapshot, the settings and the microphone.
- **(2) The microphone from the start:** recordings have sound in sync with the picture.
- **(3) Inside VHS:** the remote camera is a camera source next to the USB cameras. Saved network cameras, the
  picture, photos, recording, time-lapse, Scenes, Edit and Merge all work as for a USB camera.

**Owner facts and questions added during the work (2026-12-15):**
- The owner **has a XIAO ESP32S3 Sense with the OV3660 sensor** (max 2048x1536, no autofocus). Real hardware tests are
  possible: flashing over USB-C from the Windows PC with PlatformIO, and seveninch (Pi 4B, 192.168.68.174) as the deck.
- Questions answered in section 3:
  - Must the camera share the router with seveninch?
  - Can it work without a router?
  - Can it work plugged into the deck as a USB camera?
  - Can seveninch join the camera's own network with a USB Wi-Fi dongle (wlan1) and keep its internet on wlan0?
- **The owner's dongle is USB ID 2357:0109.** It is **not** an ath9k_htc device, as the coordinator assumed (3.5).

**Tags:** [F] read in the code, the docs or a vendor page (named); [I] inference; [U] unknown, needs a probe or a board.
**"Rec (mine)"** marks my recommendation. None of my recommendations is an owner ruling; the owner's choices are
collected in section 12 (N1-N22).

**Read for this report:**
- Reports 062 (sections 0, 14.4) and 065 (format and depth).
- VHS docs: `docs/DEVELOPMENT.md`, `docs/SETTINGS.md`, `docs/decisions.md` (camera and sound choosers 0.1.2,
  "Later"), `app.json`.
- VHS source:
  - camera: `camera/{camera,capture,identity,v4l2_api,fake_camera}.hpp`, `capture.cpp` (open and identity);
  - pipeline: `live/pipeline.hpp`;
  - recording: `record/{recorder,avsync}.hpp`, `app/controller_rec.hpp`, `controller.cpp` (construction, REC start,
    the camera-loss rule);
  - sound: `audio/{sound_input,bt_capture,frame_sink,mic_match}.hpp`, `alsa/audio_capture.hpp`;
  - formats and UI: `modes/formats.hpp`, `ui/{capture_page,vhs_app}.cpp` (texts, Settings rows).
- Apps repo `docs/APP-JSON.md` (permissions).
- Launcher checkout `46f6c7f4` (2026-11-14, **stale**: newer launchers not checked):
  - `docs/APP-CONTRACT.md` (requests, `status.state`);
  - `ext_components/cp0_lvgl/include/cp0_lvgl_app.h` (`cp0_wifi_*`);
  - `src/cp0/cp0_lvgl_network.cpp` and `cp0_network_policy.cpp` (how Wi-Fi is driven).
- Firmware repositories on this PC:
  - `C:\CLAUDE\radar_cyd` (`cyd-mmwave-radar`: MIT, `platformio.ini` pinned to `espressif32@6.9.0`, `src/config.h`,
    README layout);
  - `C:\CLAUDE\testdongle\plant-a-seed` (MIT plus Commons Clause, `release/` binaries, a `no_local_paths.py`
    pre-script that keeps the builder's paths out of the binary).
- The local PlatformIO install: `espressif32@6.9.0` (Arduino core 2.0.17) and the pioarduino platform 55.03.39 (Arduino
  core 3.x, ESP-IDF 5.5). Both carry the board `seeed_xiao_esp32s3` with `memory_type: qio_opi` [F board JSON].

---

## 0. In short

- **How it plugs in (Rec (mine)):** the network camera sits **behind VHS's existing camera seam**. `NetCamera` is a
  `V4l2Api` that answers the V4L2 calls the way the fake camera already does (formats, sizes, controls, buffers),
  with frames from the network.
  - So the capture thread, the photo slot, the recording tap, the time-lapse sleep and lock, exposure and the controls
    page work unchanged, and Scenes, Edit and Merge see ordinary MJPEG or H.264 files.
  - The sound is a third kind of sound input beside the ALSA cards and Bluetooth (`NetAudioCapture`), fed into the
    same processing chain and recorder.
- **Protocol (Rec (mine)):** one HTTP request, `GET /av`, whose body is a stream of small binary records:
  - JPEG frames, 16 kHz mono S16 PCM chunks, clock records and 1 Hz stats;
  - every record carries the device's microsecond timestamp; video and sound come on one TCP connection, in order.
  - Beside it, `/stream` (plain multipart MJPEG for browsers, VLC and Home Assistant) and `/snapshot.jpg`, both cheap.
- **A/V sync:** both streams are stamped by the camera's own clock. The deck maps that clock onto its monotonic clock
  with a min-delay filter over clock records and hands the recorder the same kind of timestamps a USB camera gives.
  Sync then depends only on the camera's stamps [I].
- **Bandwidth [I, P0 measures]:**
  - 800x600 at 15 fps is about 4-6 Mbit/s; 1280x720 at 15 fps 6-11 Mbit/s; sound 0.26 Mbit/s.
  - The ESP32-S3 reaches 64 Mbit/s TCP in Espressif's shielded box [F]; a home room with the XIAO's small antenna:
    perhaps 10-25 Mbit/s [I].
  - The OV3660's real JPEG frame rates on the XIAO are unknown [U]: the first probe (F0) measures them.
- **Connection modes (section 3):**
  - Phase 1 is the camera on the home Wi-Fi (STA, found by mDNS or a typed address).
  - Plus, for no router, the camera's **own network (SoftAP)**, which seveninch joins with the owner's USB dongle on
    wlan1 while wlan0 keeps the internet. It is a documented one-time `nmcli` step; no launcher change.
  - USB webcam mode (UVC, maybe UAC) is a later spike: today's VHS would see it as an ordinary USB camera.
- **Pairing and security:**
  - Wi-Fi credentials go in once over USB serial (a PC terminal or the deck's Serial Console app), never in a repo.
  - VHS pairs by a press on the camera's BOOT button (a 60 s pairing window), which hands VHS a 128-bit token.
  - Every request carries the token; LAN addresses only; no TLS.
- **Firmware (Rec (mine)):**
  - ESP-IDF 5.x through PlatformIO (pioarduino), the `esp32-camera` and `mdns` components, I2S PDM.
  - Camera task and microphone task on core 1; the sender, Wi-Fi and HTTP on core 0.
  - PSRAM for the frames; the LED lit while streaming; HTTP OTA; no microSD in v1.
- **Effort [I]:**
  - firmware about 4-5 worker-days;
  - VHS about 8-10 worker-days;
  - board tests about 1 day plus about 1.5 owner-hours;
  - 9 screens need mockups and 22 owner decisions are listed (section 12).

---

## 1. What VHS has today, and what assumes a USB camera

### 1.1 The camera path [F]

| Stage | Where | What it does | Network camera |
|---|---|---|---|
| Discovery | `camera/camera.*` (`scan_cameras`, `pick_camera`, `CameraFinder`) | V4L2 nodes by capability (VIDEO_CAPTURE + streaming + MJPG or YUYV), by-id links first; `list()` for the chooser | a `CompositeFinder`: USB cameras plus the saved network cameras |
| Identity | `camera/identity.*` (`CamIdentity`) | `vid:pid:serial`, else `vid:pid@usb-path`, else `stable` = `sys:<path>`; never `/dev/videoN` | `stable` = `net:<device id>` (the camera's MAC tail); the rest of VHS keys by `stable_key()` already |
| Kernel seam | `camera/v4l2_api.hpp` | `open`, `close`, `ioctl`, `map`, `unmap`, `poll_in`: every call the capture code makes | **the plug-in point** (section 7.1) |
| Fake | `camera/fake_camera.*` (1364 lines) | a `V4l2Api` that behaves like a UVC camera: formats, sizes, intervals, S_FMT / S_PARM, the controls with their enumeration, REQBUFS / mmap / QBUF / DQBUF, poll, faults (unplug, busy, no access, EIO); `FakeCameraBus` routes by path | proves the seam is complete enough to emulate a camera |
| Capture thread | `camera/capture.*` (1133 lines) | the states (NoCamera, Streaming, Lost, NotBack, Turned, Busy, NoAccess, Failed), the photo slot, the tap, the warm-up (`kWarmupFrames` = 15), the mode switches, sleep and lock, exposure, controls. The identity comes from the finder's `CameraRef`; Capture reads no sysfs | unchanged, but the warm-up count per source (7.6) |
| Live view | `live/pipeline.*` | capture -> frame mailbox -> TurboJPEG decode -> picture mailbox -> UI | unchanged |
| Recording | `record/recorder.*`, `record/avsync.*` | `push_video(data, n, ts_us)` with CLOCK_MONOTONIC timestamps; sound through a `FrameSink` with gaps and clock pairs `(mono_ns, position)` every 2 s, fitted over 30 s; video waits for the sound up to `audio_wait_ms` 1500 at the start and `audio_stall_ms` 600 later; ring 2 s (512 MB boards) or 4 s | unchanged: the network source hands it the same kinds of timestamps |
| Camera lost while recording | `controller.cpp` 1302-1305 | `cam.losses > rec_->losses`: the scene stops (`RecStop::CameraLost`) | a short Wi-Fi drop must not count as a loss (7.7) |
| Sound input | `audio/sound_input.*`, `mic_match.*`, `bt_capture.*`, `controller.cpp` 1070-1195 | `SoundSource { None, CameraMic, Card, Bluetooth }`; the camera mic is the ALSA card on the same USB device | a new `SoundSource::Network` and `NetAudioCapture` (7.8) |
| Controls | `camera/basic_controls.*`, `controls_model.*`, `exposure.*`, `camera_store.*` | V4L2 controls by id; the four basic ones plus an enumerated "extra" list (`kMaxControlRows` 24); saved in `cameras.json` by the camera's keys, written at every open | the firmware publishes its controls; `NetCamera` answers QUERYCTRL with them (7.4) |
| Formats | `modes/formats.*`, `modes/select.*` | "The camera's 30 fps sizes" feed the Format rows (`CameraSizes`, `formats.hpp` 84) | the network camera lists 10-25 fps: a small rule change (7.6) |
| Texts | `ui/capture_page.cpp` 28-29, `ui/vhs_app.cpp` 892-899 | "No camera found" / "Plug the camera into a USB port...", "(not plugged in)" | network wording (section 8) |
| Permissions | `app.json` | `camera`, `microphone`, `additional_hardware` | add `"network": true` (APP-JSON key [F]) |

### 1.2 What 062 already said

Report 062 14.4 sketched the opposite direction, VHS **serving** a LAN stream (multipart MJPEG, `/snapshot.jpg`, a 128-bit
token, LAN only, no TLS). The same choices carry over to the camera's side here.

---

## 2. The hardware

### 2.1 XIAO ESP32S3 Sense [F Seeed wiki, unless marked]

| Fact | Value |
|---|---|
| Memory | 8 MB PSRAM, 8 MB flash. The PlatformIO board `seeed_xiao_esp32s3` sets `qio_opi` (octal PSRAM) [F local board JSON] |
| Camera | ships with OV5640 or OV3660 (the OV2640 is discontinued); fixed focus. **The owner's unit: OV3660** |
| Microphone | digital PDM microphone: clock **GPIO42**, data **GPIO41** |
| User LED | **GPIO21**, lit when the pin is low. **GPIO21 is also the microSD card's CS**: the LED and the card cannot be used independently |
| microSD | CS 21, SCK 7, MISO 8, MOSI 9; 32 GB FAT |
| Battery | charges a 3.7 V LiPo over USB-C; **no battery voltage sense** on the base and Sense boards (two pins would have to be wired) |
| Current | the webcam example: about 140 mA average, 347 mA peaks on USB-C; 155 / 366 mA on battery. Modem sleep 44 mA, light sleep 5 mA |
| Heat | Seeed's test: 63.6 C peak on the back without a heat sink, 53.5 C with two; working range -20 to 65 C. Heat sinks ship with camera models |
| Antenna | U.FL connector: **the external antenna must be fitted** [I: range is poor without it] |
| Radio | 2.4 GHz Wi-Fi and BLE 5 only (no 5 GHz) |
| USB | native USB (full speed) on the USB-C connector [F esp-usb docs: one full-speed peripheral, D+/D- on GPIO 20/19] |

### 2.2 The OV3660 in `esp32-camera` [F `sensors/ov3660.c`, master]

- **Sizes:** anything above QXGA is clamped to QXGA (2048x1536). The usable list: 640x480, 800x600, 1024x768,
  1280x720, 1280x1024, 1600x1200, 1920x1080, 2048x1536.
  - Binning is used at half the full size or less (1024x768 and below), which is faster and less noisy [F code].
  - The 16:9 sizes come out of the 4:3 array through the driver's ratio table (`ov3660_settings.h`, not read) [U: the
    crop or scale and the field of view].
- **JPEG:** yes (`PIXFORMAT_JPEG`). The JPEG timing is 50 MHz SYSCLK and 10 MHz PCLK (40 MHz at QXGA or a 16 MHz XCLK).
  **Frame rates are not given anywhere** [U: probe F0].
- **Controls the driver implements:** brightness, contrast, saturation, sharpness, denoise, gain ceiling, quality,
  colour bar, AGC on/off and gain, AEC on/off and value, AEC2, mirror, flip, special effects, white-balance on/off and
  mode, AWB gain, AE level, DCW, BPC, WPC, raw gamma, lens correction.
- **Autofocus:** none (all `af_*` NULL, "No autofocus support").
- **Ranges** (the firmware must publish them; VHS must not hard-code them):

  | Control | Range |
  |---|---|
  | brightness | -3..3 (others silently become 0) |
  | contrast | -3..3 |
  | saturation | -4..4 |
  | sharpness | -3..3 |
  | ae_level | -5..5 |
  | agc_gain | 0..64 |
  | aec_value | up to the sensor's VTS register |
  | special_effect | 0..6 |
  | wb_mode | 0..4 |
  | quality | 0..63, lower is better |

- **The frame buffer** [F `esp_camera.h`]:
  - `timestamp` is "since boot of the first DMA buffer of the frame" (the start of read-out, not the middle of the
    exposure: a fixed offset to calibrate, 4.4);
  - `CAMERA_GRAB_LATEST` keeps the newest frames;
  - two or more buffers are for JPEG only;
  - PSRAM is required beyond small JPEG sizes.
- **Licence:** `esp32-camera` is Apache-2.0 [F].
- An OV5640 unit would differ in sizes (up to 2592x1944), ranges and the possible autofocus. The firmware detects the
  sensor at start and publishes what it has, so VHS needs no per-sensor code [I].

---

## 3. How the camera connects (the owner's questions)

### 3.1 The modes

| Mode | What | How VHS sees it | For | Against |
|---|---|---|---|---|
| **(a) STA, home Wi-Fi** | The camera joins the home router like any device | The new network source; found by mDNS (`_vhs-cam._tcp`), a remembered address or a typed one | Nothing changes on the deck; any device on the LAN can watch; the deck keeps its normal network | Needs a router; the camera and the deck must be on one LAN, or at least routed (mDNS needs one segment); guest networks with client isolation block it [I] |
| **(b1) SoftAP, the camera's own network** | The camera makes a WPA2 network "VHS-CAM-1A2B"; the deck joins it | The same network source at the camera's fixed address (the AP's own, e.g. 10.44.0.1) | Works anywhere, no router | The deck's Wi-Fi is taken by the camera's network unless it has a second interface (3.4); no internet for the deck over that link |
| **(b2) The deck's hotspot** | The deck's Wi-Fi becomes an access point (NetworkManager); the camera joins it as STA | As (a) | No AP code on the camera; mDNS works | The deck loses its home Wi-Fi (its one radio is the AP) unless on Ethernet; **the launcher offers no hotspot** [F stale checkout: no hotspot code]; NetworkManager permission questions [U] |
| **(c) USB webcam** | The XIAO enumerates as a UVC camera (and perhaps a UAC microphone) over USB-C | **An ordinary USB camera**: today's discovery, controls and sound chooser, no network code | Zero VHS network code; no Wi-Fi at all | Full-speed USB limits the picture (3.6); a cable to the deck makes it a worse webcam than the FineCam; UVC plus UAC together is unverified; re-flashing needs the BOOT button in this mode |
| Wi-Fi Direct (P2P) | | | | Not offered by ESP-IDF as far as I know [I: not found in the Wi-Fi guide pages read]; Linux P2P through NetworkManager is fiddly. Not considered |

### 3.2 Answers

- **Must the camera share the router with seveninch?** In mode (a), yes: one LAN, the same subnet for mDNS. A typed
  address also works across routed subnets. In (b1) and (b2), no router is involved.
- **Can it work without a router?** Yes, with (b1) or (b2). For seveninch, (b1) with the owner's USB dongle is the clean
  way (3.4): internet stays on wlan0 (or Ethernet), the camera's network is on wlan1.
- **Can it work plugged into the deck?** Yes in principle with mode (c), as a USB camera, but with a small picture
  (3.6). The first phase does not build it.

### 3.3 One firmware, the mode chosen at start (Rec (mine))

- **Phase 1 builds (a) and (b1).**
  - The camera keeps up to three home networks (home, a phone hotspot, a deck hotspot), so (b2) works too, by hand.
  - The stored mode is `wifi` (default) or `ap`. In `wifi` mode, when none of the stored networks is found within
    30 s of start, the camera starts its own network until the next start (**auto-fallback**, decision N9). So the
    same camera works at home and in the field without a button.
  - The mode is set over USB serial or from VHS's network camera page (`POST /settings {"mode": "ap"}`).
- **SoftAP is AP-only, never AP+STA.** ESP-IDF: "the soft-AP will adjust its channel automatically to be the same as
  the channel of the station" [F `esp_wifi` API notes]. An AP+STA camera would hop channels when its station connects,
  dropping the deck, and share its airtime between the two links.
  - Its passphrase: 12 random characters generated at the first start (`esp_fill_random`), kept in NVS. It is shown
    only by the USB serial `info` command and in VHS's pairing result, never in a repo, a log or a report.
  - Its subnet is a setting, default `10.44.0.1/24` (Rec (mine)) rather than the usual ESP32 `192.168.4.1`. It must
    not overlap the home LAN: seveninch's home LAN is 192.168.68.x [F memory].
  - At most 2 clients.
- **Mode (c) is a separate later spike** (3.6). It needs TinyUSB in device mode, which takes the USB PHY away from the
  serial console [F esp-usb docs: "share a single PHY ... only one can operate at a time"], so it is its own boot mode.
- **What stays out of phase 1:** (c); a launcher hotspot or interface page; VHS switching the deck's Wi-Fi; AP+STA;
  Wi-Fi Direct; ESP-NOW.

### 3.4 Seveninch on the camera's network with a USB dongle (the recommended routerless set-up)

**The launcher today [F stale checkout 46f6c7f4]:**
- Wi-Fi is driven with `nmcli`: `nmcli dev wifi connect <ssid> password <pw>` with **no interface named**
  (`cp0_lvgl_network.cpp` 290).
- The status takes **the first Wi-Fi device** in `nmcli device status` (`cp0_network_policy.cpp` 122-125), and
  `find_wifi_interface` the first "up" one in name order.
- Apps get `status.state` `wifi=1`, `wifi_pct`. The requests an app can send are `hello, caps, toast, beep, volume,
  brightness, dim` (plus `screen` in newer launchers [F VHS docs]): **no Wi-Fi or connection request**.
- The toolkit's `cp0_wifi_connect(ssid, password)` exists in an app's process, but it takes no interface, so it cannot
  aim at wlan1.

So the launcher is a one-adapter design. A second adapter works if NetworkManager is told which profile belongs to which
adapter. The launcher's Settings page may then show or act on whichever adapter NetworkManager lists first [I].

**Rec (mine): a documented one-time manual step, no launcher change in phase 1.**
1. Pin the home profile to the built-in adapter (by its MAC, which survives renaming):
   `nmcli con modify <home profile> 802-11-wireless.mac-address <wlan0 MAC>`.
2. Make the camera profile for the dongle. The owner types the passphrase by hand on the deck, from the camera's USB
   `info`:
   ```
   nmcli con add type wifi con-name vhs-cam ifname '*' 802-11-wireless.mac-address <dongle MAC> \
     ssid VHS-CAM-1A2B wifi-sec.key-mgmt wpa-psk wifi-sec.psk '<typed>' \
     ipv4.method auto ipv4.never-default yes ipv4.ignore-auto-dns yes ipv6.method disabled \
     connection.autoconnect yes
   ```
   - `never-default` keeps the default route on wlan0 or Ethernet.
   - `ignore-auto-dns` keeps the camera's DHCP from taking DNS.
   - NetworkManager stores the passphrase root-only under `/etc/NetworkManager/system-connections`.
   - The step is written in the firmware README and in VHS's USER-GUIDE.
3. **VHS needs no interface binding** [I, standard Linux routing; checked on the board in B151 with
   `ip route get 10.44.0.1`]. The connected route `10.44.0.0/24 dev wlan1` is more specific than the default route, so
   a socket to 10.44.0.1 leaves through wlan1. This only holds while the two subnets do not overlap, which is why the
   subnet is a camera setting.
   - mDNS is not needed in this mode: the camera is the AP, at its fixed address, stored with the camera.
   - VHS's own mDNS query (7.3) still sends on every interface, so both modes are found.
- **Later, if the owner wants it on screen:** a generic launcher capability, "a second Wi-Fi adapter joins a named
  network without a default route" (launcher-dev; generic, never VHS-specific). Decision N10.
- **Zero 2 W and other one-radio boards:** the dongle needs the single micro-USB OTG port (an adapter or a hub). It
  draws its power from the board's 5 V [I: an RTL8192EU stick can take a few hundred mA]. The port is then not free for
  anything else; with a network camera that is fine. Without a dongle, a one-radio deck uses (a), or (b1)/(b2) and loses
  its home Wi-Fi meanwhile. Concurrent AP+STA on the built-in brcmfmac radio (a virtual `uap0`) is possible on some
  chips [U] but fragile with NetworkManager: not recommended.

### 3.5 The owner's dongle, 2357:0109

- **Identity [F usb.ids]:** "TL-WN823N v2/v3 [Realtek RTL8192EU]". The coordinator's guess (TL-WN821N v3 / TL-WN822N
  v2, Atheros AR7010 + AR9287, ath9k_htc) **does not match**: vendor 0x2357 is absent from ath9k_htc's table [F
  `ath/ath9k/hif_usb.c`, mainline].
- **Driver [F `realtek/rtl8xxxu/core.c`, mainline master]:** in-kernel **rtl8xxxu**:
  `{USB_DEVICE_AND_INTERFACE_INFO(0x2357, 0x0109, 0xff, 0xff, 0xff), .driver_info = (unsigned long)&rtl8192eu_fops}`,
  marked "Tested", and the probe clears the untested flag for 0x0109.
- **Firmware [F `rtl8xxxu/8192e.c`]:** `rtlwifi/rtl8192eu_nic.bin` (Debian's `firmware-realtek`). Whether Raspberry Pi OS
  on seveninch has it installed is [U] (B150 checks).
- **Modes:** `rtl8192eu_fops` has `.supports_ap = 1` in mainline [F]. Whether seveninch's kernel already has AP support
  for this chip is [U]. It does not matter here: the dongle is a plain **station** on the camera's network.
- **Caveats [I]:**
  - rtl8xxxu is a generic driver and some users report drop-outs with the 8192EU; the out-of-tree vendor driver
    (DKMS) is the usual fallback and should be avoided;
  - USB power saving can make the stick sleep;
  - 2.4 GHz only (as the camera);
  - B150 and B151 are the checks.

### 3.6 USB webcam mode (c): what the docs say

- **The USB peripheral [F esp-usb docs]:** "1 USB Full-Speed (USB 1.1) peripheral"; "Endpoint 0 and 6 additional
  endpoints configurable as IN or OUT"; "Up to 5 IN endpoints (including Endpoint 0) concurrently active".
- **UVC device (`usb_device_uvc`, example `usb/device/usb_webcam`) [F esp-iot-solution docs]:**
  - ESP32-S2/S3/P4, MJPEG frames;
  - about 512 KB/s isochronous, about 1216 KB/s bulk;
  - "Bulk mode may encounter compatibility issues on some Linux platform";
  - the example's frame list: 1280x720 at 15 fps (quality 14), 640x480 at 15 fps, 480x320 at 30 fps.
- **Picture [I]:** at 512 KB/s isochronous, 640x480 at about 15-25 fps or 800x600 at about 10-14 fps; 720p only at a
  low quality setting. Bulk doubles that if Linux's uvcvideo accepts it [U].
- **UAC device (`usb_device_uac`) [F]:** microphone and speaker over TinyUSB, any rate (example 48 kHz mono).
  - **No example combines UVC and UAC** [F: the example list has `usb_webcam`, `usb_dual_uvc_device`, `usb_uac`, none
    with both].
  - A composite would need our own TinyUSB descriptor [I]. Video IN plus audio IN plus a CDC console (notification
    IN and data IN) is four IN endpoints besides EP0: right at the limit [I].
- **How VHS would see it [I]:**
  - an ordinary UVC camera: listed by capability, named by its USB product string;
  - its sound, if UAC works, an ALSA card on the same USB device, so VHS's "Camera microphone" rule would pick it
    with no code (`mic_match.hpp`: same USB device above both nodes);
  - the controls page would show only what our UVC descriptor offers (probably nothing in a first cut);
  - the Format rows would need it to list 30 fps intervals, or the 7.6 rule change.
- **Unverified (a later spike, phase L1):**
  - uvcvideo on Raspberry Pi OS with bulk;
  - the real frame rates;
  - the UVC+UAC composite;
  - how to get back to flashing: the BOOT and RESET buttons by hand, or a TinyUSB CDC command [U].
- **Framework consequence:** the esp-iot-solution USB components are ESP-IDF components on `esp_tinyusb`. They do not mix
  with the Arduino core's own TinyUSB [I]. One more reason for ESP-IDF as the framework (6.1, N2).

---

## 4. Protocol

### 4.1 Options

| Option | Shape | For | Against | Rec (mine) |
|---|---|---|---|---|
| **P1** Multipart MJPEG + a separate audio endpoint | `GET /stream` (multipart/x-mixed-replace, `X-Timestamp` per part, as Espressif's CameraWebServer) and `GET /audio` (chunked PCM) | Every MJPEG viewer works; simplest firmware | Two TCP connections that stall independently, so sound and picture arrive out of step; the audio body has no per-chunk timestamps unless framed anyway; two sockets per client | No (as VHS's path) |
| **P2** One framed binary stream in an HTTP response | `GET /av?...` -> `200`, `Content-Type: application/x-vhs-av; version=1`, then records until either side closes | One connection: sound and picture in device order; exact timestamps on both; the sender can drop video but never sound; `curl` can dump it; one port, one auth header | Only our client reads it | **Yes, VHS's path** |
| P3 WebSocket | Binary frames over WS | Two-way on one socket | Masking and framing code on both sides for nothing: control is plain HTTP | No |
| P4 RTSP / RTP (RFC 2435 MJPEG + L16) | Standard | VLC, FFmpeg, Home Assistant | Heavy on both ends; RTP-JPEG strips the JPEG headers (rebuild needed); UDP loss on Wi-Fi breaks frames; RTCP for sync | No |
| **P5** Plain viewer endpoints beside P2 | `/stream` (video only, P1's form), `/snapshot.jpg` | Browsers, VLC, Home Assistant's MJPEG camera; about 100 lines | One more client to limit | **Yes, cheap** (N3) |

### 4.2 Records of `/av` (Rec (mine); little-endian)

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | magic `VHS1` |
| 4 | 1 | type: 1 HELLO (JSON), 2 JPEG, 3 PCM, 4 CLOCK, 5 STATS (JSON), 6 EVENT (JSON: size changed, control changed, going away), 7 END (JSON reason) |
| 5 | 1 | flags (JPEG: bit 0 = first frame after a size change; PCM: bit 0 = samples were lost before this chunk) |
| 6 | 2 | header length (24; a reader skips any extra bytes, so the header can grow) |
| 8 | 4 | payload length |
| 12 | 4 | sequence number per type |
| 16 | 8 | device time in microseconds since boot (`esp_timer`): JPEG = the frame buffer's timestamp; PCM = its first sample; CLOCK = the moment of sending |

- **PCM payload:** the u64 sample position of the first sample (counted since the stream started), then S16LE samples.
- **JPEG payload:** the JPEG as the sensor made it (size and settings come in HELLO and EVENT).
- **HELLO** (first record):
  - device id, name, firmware version, sensor, boot id (random at each boot);
  - the size and rate in force, the JPEG quality;
  - audio rate, channels and format;
  - the clock's tick.
- **STATS** (1 Hz): RSSI, frames sent and dropped, sender queue, free heap and PSRAM, chip temperature, uptime.
- **Request:** `GET /av?video=1&audio=1&size=1280x720&fps=15` with `Authorization: Bearer <token>`.
  - `video=0` gives sound only: VHS's Microphone page, and later the wireless-mic use (N16).
  - The body is raw bytes until close (no chunked encoding) [Rec (mine)]. The deck's client also accepts chunked, in
    case the HTTP server makes it so (about 40 lines).
- **Overhead:** 24 bytes per record: nothing next to 30-200 KB frames.

### 4.3 Other endpoints (all but `/pair` need the token)

| Endpoint | Does |
|---|---|
| `GET /info` | id, name, firmware, sensor, the size list with each size's highest rate, audio facts, the mode (`wifi` / `ap`), RSSI, address, uptime, chip temperature |
| `GET /controls`, `POST /controls` | the control list (id, name, kind Number / Switch / Menu, min, max, step, default, value, menu entries), and `{id: value}` writes; the answer is the list again |
| `POST /settings` | name, mode, AP subnet, the stored networks (only over USB serial for passwords: see 5.1), frame-rate cap, JPEG quality |
| `POST /pair` | only during the 60 s pairing window after a 3 s BOOT press: answers the token once (5.2) |
| `GET /stream`, `GET /snapshot.jpg` | plain viewers (P5); the token in the header, or `?t=<token>` when allowed (N8) |
| `POST /update` | OTA firmware image (6.5) |
| `POST /reboot` | restart |

**Clients:** one stream at a time (`/av` or `/stream`); a second gets `409 Busy`. `/snapshot.jpg`, `/info` and
`/controls` always answer. Rec (mine): first come, first served, no pre-emption (N11).

### 4.4 Timestamps and A/V sync

- **On the camera:**
  - **Video:** the frame buffer's timestamp, the start of read-out [F]. The middle of the exposure is earlier by a
    roughly constant amount (part of a frame period) [I]. The firmware subtracts a calibration constant
    `video_bias_us`, measured once with a clap (B138).
  - **Sound:** each I2S read of 512 samples (32 ms at 16 kHz) is stamped as "the time of the read's return minus the
    samples' duration minus the DMA buffer's depth" [I]; the position counts samples, lost ones included.
- **On the deck (`ClockMap`, pure, unit-tested):**
  - **Offset:** CLOCK records come every second, `offset = min(arrival_mono - device_send_us)` over a 30 s window.
    Using the least-delayed record leaves only the smallest one-way latency in the offset, a few ms on a LAN [I].
  - **Drift:** the offset may move by at most 1 ms a second, so crystal drift is followed (tens of ppm: about 0.1 s an
    hour [I]) and jitter is not. The offset is never stepped while a stream lasts.
  - **Video:** a JPEG's deck time = device time + offset, written into the emulated V4L2 buffer's timestamp
    (CLOCK_MONOTONIC, as uvcvideo gives). The capture thread, the tap and the recorder take it as from a USB camera.
  - **Sound:** `NetAudioCapture` writes the samples into the `ProcessingSink`. It reports a gap when the position jumps
    (`on_gap`) and gives a clock pair (device time of a chunk + offset, its position) every 2 s (`on_clock`).
    `AvSync` fits its line over them as for an ALSA card.
- **Why sync holds:** picture and sound go through the same mapping, so a mapping error moves both alike. The sync is
  then the camera's own stamping error (a constant, calibrated) plus jitter averaged by AvSync's 30 s fit [I]. The aim
  is within ±40 ms on the clap test.
- **The network camera's picture with a deck sound card or headset** (allowed by the chooser) is in sync to the
  offset's latency error plus the bias, about 10-30 ms [I] (B139).
- **A camera restart** (a new boot id) or a backwards device time ends the stream; VHS reconnects as for a loss.

### 4.5 Reconnect, timeouts, latency

| What | Value (Rec (mine)) | Why |
|---|---|---|
| Connect timeout | 2 s | LAN |
| HELLO timeout | 3 s | camera start |
| Stall | no record for 3 s: close and reconnect | CLOCK every 1 s |
| Retries | at once, then every 2 s | |
| Short drop while recording | held up to 10 s (N6): the scene goes on, the gap is silence and a held picture | 7.7 |
| Not reachable | after 5 s the "not reachable" state (Capture's `lost_hold_ms`); retries go on | the NoCamera page's "shows the picture as soon as it appears" |
| Wi-Fi power save | `WIFI_PS_NONE` while streaming | ESP-IDF: the default `WIFI_PS_MIN_MODEM` delays receive "the same as the DTIM cycle" [F] |
| TCP | `TCP_NODELAY` on the camera; send timeout 3 s | |
| Sender priority | sound first, then the newest frame only | a stall drops video frames, never sound |

**Latency [I]:** exposure and read-out about 1 frame (40-70 ms), the send of a 60-100 KB frame at 10-15 Mbit/s 40-80 ms,
the deck's decode and draw 30-60 ms: about 150-250 ms glass to glass. For the live view only; recordings carry the
timestamps.

### 4.6 Bandwidth

Formula: KB per frame x 8 x fps / 1000 = Mbit/s. JPEG sizes are [I], for an indoor scene at quality 12, to be measured in
F0.

| Size | KB a frame [I] | 10 fps | 15 fps | 20 fps | 25 fps |
|---|---|---|---|---|---|
| 640x480 | 20-35 | 1.6-2.8 | 2.4-4.2 | 3.2-5.6 | 4.0-7.0 |
| 800x600 | 30-50 | 2.4-4.0 | 3.6-6.0 | 4.8-8.0 | 6.0-10 |
| 1024x768 | 45-75 | 3.6-6.0 | 5.4-9.0 | 7.2-12 | 9-15 |
| 1280x720 | 50-90 | 4.0-7.2 | 6.0-11 | 8-14 | 10-18 |
| 1600x1200 | 100-170 | 8-14 | 12-20 | - | - |
| 2048x1536 (photo) | 150-280 | 12-22 | - | - | - |

- **Sound:** 16 kHz mono S16 0.256 Mbit/s; 32 kHz 0.512 Mbit/s.
- **Budget:** Espressif's ESP32-S3 TCP TX is 64.28 Mbit/s ("Default" rank) and 83.93 Mbit/s ("Iperf" rank), single stream
  in a shielded box [F]. A room with the XIAO's antenna: 10-25 Mbit/s [I]. Rule: stay under half of what F0 measures in
  the owner's home.
- **Rec (mine) [I, to confirm in F0]:**
  - VHS's own Format row decides the size: seveninch's default H.264 720p asks 1280x720;
  - a frame-rate cap per camera, default "as fast as the size allows, at most 20 fps";
  - JPEG quality "Normal" (12);
  - the plain-viewer default 800x600.
- **Deck storage:** MJPEG copy at 6 Mbit/s is about 2.7 GB an hour; H.264 from the deck's encoder as for any camera.
- **Deck CPU:** 720p MJPEG decode at 15 fps is about a quarter of the 30 fps cost (0.44 core on a Pi 4B, plan 062) [I].

### 4.7 Sound format (Rec (mine))

- **16 kHz mono S16 raw PCM:**
  - the camera's I2S PDM gives it directly;
  - no encoder on the camera;
  - the deck makes AAC as it does for the FineCam's 16 kHz microphone.
- **32 kHz** for music is a setting (the PDM microphone runs at 64x oversampling: 2.048 MHz [I: within the usual PDM
  microphone clock range, to check]). Decision N5.
- **Not recommended:** compression on the camera (ADPCM, Opus). It saves 0.2 Mbit/s against a 5-10 Mbit/s video
  stream.

---

## 5. Set-up, discovery, pairing, security

### 5.1 Wi-Fi credentials (never in a repository)

- **No credential is compiled in.** The firmware keeps them in NVS. The repository has no `secrets.h`; `.gitignore`
  covers `.pio/` and any local files.
- **Phase 1 (Rec (mine)): a USB serial console**, a line protocol with a human form and a JSON form.
  - It is reachable from a PC terminal (`pio device monitor`) or from the deck's **Serial Console** app (the XIAO's
    native USB shows as a CDC serial device, VID 0x303a, as Serial Console's demo already lists an S3 [F
    `serial-console/src/core/demo.cpp` 366-367]).
  - Commands: `info`, `scan`, `wifi add <ssid>` (asks for the password **without echo**; never echoed or logged),
    `wifi list`, `wifi forget <ssid>`, `mode wifi|ap`, `ap subnet <a.b.c.1>`, `name <text>`, `token new`,
    `token show`, `reboot`.
- **Phase 2 (decision N7): the guided set-up inside VHS.**
  - Plug the camera into the deck; VHS sees the 0x303a serial device and asks "Set up this network camera?".
  - It offers the deck's current Wi-Fi name; the owner types the password; then a name.
  - VHS reads back the id, token, address and AP passphrase.
  - About 500 lines plus pages; it saves the PC step but is not needed for the main path.
- **Not recommended:**
  - a captive portal on the camera's AP (the deck would have to join the AP to use it);
  - BLE provisioning (Espressif's protocomm with its own crypto; a phone app);
  - Improv (no field for our token).

### 5.2 Discovery and pairing

- **mDNS:** the camera announces `_vhs-cam._tcp` with TXT `id`, `name`, `fw`, `sensor`, `mode`, and the host name
  `vhs-cam-1a2b.local`.
- **VHS's own one-shot mDNS query** (UDP 5353, about 250 lines, every interface, no new package).
  - Rec (mine) over `avahi-browse` (avahi-utils is not a given) and over `.local` resolution (nss-mdns is installed on
    Raspberry Pi OS, not on every board [I]).
  - Whether mDNS crosses the owner's mesh nodes (192.168.68.x looks like a TP-Link Deco [I]) is [U] (B133).
- **Pairing by the BOOT button (Rec (mine)):**
  - In VHS, "Add network camera" lists the cameras found (or takes a typed address) and says "Hold the camera's BOOT
    button for 3 seconds."
  - The camera's LED blinks fast for 60 s, during which `POST /pair` answers the token once.
  - VHS stores it and asks for a name.
  - Physical access is the proof. The token is not sent before the press.
  - BOOT is GPIO0 and readable while the app runs; holding it at a reset still enters the ROM download mode [I: the
    usual ESP32-S3 behaviour], so the 3 s hold must start after the start-up.
- **Typed address and token:** for the odd case (mDNS blocked, button unreachable): the token from the USB `info`.
- **Remembered address first:** the stored camera is tried at its last address, then by mDNS. In AP mode it is at the
  AP's fixed address.

### 5.3 Security (Rec (mine); "not an open stream", LAN only)

- **Token:** 128 bits from the hardware RNG at the first start (NVS); `Authorization: Bearer` on every request.
  - Failed attempts are limited to one a second.
  - `token new` over USB serial (or "Forget" plus re-pairing in VHS) replaces it.
- **LAN only:** the camera refuses clients whose source address is not private (RFC 1918, link-local). No UPnP, no
  cloud.
- **No TLS:**
  - certificates on a camera and a deck with no CA are more work than the threat;
  - the WPA2 link encrypts the air;
  - anyone with the Wi-Fi password and a sniffer could read the token [I].
  - That is accepted for a hobby LAN and written in the README.
- **The deck:** VHS keeps the token in `~/.config/vhs/network-cameras.json` with mode 0600, never in `settings.json`.
  It never logs the token (the launcher's `nmcli` code redacts the password the same way [F `cp0_lvgl_network.cpp`
  221]).
- **Plain viewers:** `?t=<token>` in a URL lands in browser history and server logs. Rec (mine): allowed (Home
  Assistant and VLC need it), with a README warning (N8).
- **OTA:** token-protected (6.5).
- **Privacy:** the camera's LED is lit while any stream runs (6.4). VHS shows the camera's name in the chip.

---

## 6. Firmware

### 6.1 Framework (decision N2)

| Option | For | Against | Rec (mine) |
|---|---|---|---|
| **ESP-IDF 5.x via PlatformIO** (`framework = espidf`, the pioarduino platform already installed here) | Every part used is an IDF API anyway (`esp_camera`, `esp_http_server`, I2S PDM, `mdns`, NVS, OTA); `sdkconfig` can be tuned (lwIP and Wi-Fi buffers, PSRAM); IDF components from the registry; mode (c) later needs `esp_tinyusb`, which the Arduino core's TinyUSB blocks | Unlike the two existing repos (Arduino); more boilerplate (Wi-Fi events, NVS) | **Yes** |
| Arduino core 3.x on pioarduino | Familiar (`WiFi`, `Preferences`, `ESPmDNS`, `ESP_I2S`); IDF 5.5 underneath | The precompiled core fixes most `sdkconfig` choices unless rebuilt; USB device mode collides with the core's TinyUSB | Fallback if F0 finds IDF friction |
| Arduino core 2.0.17 (`espressif32@6.9.0`, as `cyd-mmwave-radar`) | Most XIAO examples were written for it | IDF 4.4, older `esp32-camera` and I2S drivers, end of life; no `sdkconfig` tuning | No |

The pioarduino platform is a community fork [I]: pin its exact release in `platformio.ini`, as `cyd-mmwave-radar` pins
6.9.0 [F].

### 6.2 Repository (decision N1)

- **Name:** Rec (mine) `vhs-netcam` (a network camera for VHS; the XIAO is the first board env). Alternatives:
  `xiao-vhs-cam`, `cyberdeck-netcam`.
- **Licence:** Rec (mine) **MIT**, as VHS and `cyd-mmwave-radar` [F]. `plant-a-seed` adds Commons Clause [F]; that does
  not fit a protocol meant to be reused. The dependencies keep theirs: `esp32-camera` and ESP-IDF Apache-2.0.
- **Layout (from the two repos):**
  ```
  README.md  LICENSE  PROTOCOL.md  CHANGELOG.md  platformio.ini  no_local_paths.py  partitions.csv
  src/  main.cpp  config.h (pins, defaults)  store.*  wifi.*  serial_cli.*  camera.*  mic.*  stream.*  http_api.*
        pairing.*  led.*  ota.*  frame.* (the record format, pure)  controls.* (descriptor, pure)
  src/idf_component.yml (esp32-camera, mdns)
  test/ (pio test -e native: frame, controls, CLI parser, auth)
  tools/check_cam.py (endpoint checks from a PC or a deck)  tools/fake_netcam.py (a fake camera for manual VHS tests)
  release/ (bootloader, partitions, firmware, a merged factory image; the esptool line in the README)
  docs/img/
  ```
- **Build hygiene:**
  - `no_local_paths.py` as `plant-a-seed` does: the builder's folders out of the binary [F];
  - `-ffile-prefix-map`;
  - a CI job (`pio run`, `pio test -e native`);
  - no credentials anywhere.

### 6.3 Tasks, cores, memory

| Task | Core | Priority [I] | Does |
|---|---|---|---|
| `cam` | 1 | 6 | `esp_camera_fb_get` (2 buffers in PSRAM, `CAMERA_GRAB_LATEST`); copies the JPEG into a "latest frame" slot (PSRAM, double-buffered), returns the buffer at once; applies the frame-rate cap; runs only while a stream or a snapshot wants frames (the sensor is stopped between: time-lapse sleep) |
| `mic` | 1 | 7 | I2S PDM RX, 16 kHz, 512-sample reads into a 2 s ring (64 KB); stamps and counts; runs while a stream wants sound |
| `send` | 0 | 5 | One client: HELLO; then a loop: all queued PCM, the newest JPEG if newer than the last sent, CLOCK every 1 s, STATS every 1 s; a send failing for 3 s ends the client |
| HTTP server | 0 | 5 | `esp_http_server`: control endpoints; `/av` and `/stream` hand the socket to `send` |
| Wi-Fi, lwIP, mDNS | 0 | IDF's | STA with a stored network list, or AP; reconnects; power save off while streaming |
| `cli` | 1 | 2 | USB serial console |
| `led` | 1 | 1 | the patterns (6.4) |

- **PSRAM (8 MB):**
  - frame buffers 2 x about 630 KB at QXGA (W x H / 5 [I: the driver's JPEG buffer rule]);
  - the latest slot 2 x 630 KB;
  - the sound ring 64 KB;
  - about 2.6 MB used.
- **Internal RAM (512 KB):** Wi-Fi and lwIP buffers about 120-150 KB [I], task stacks about 40 KB.
- **Throttling:** the chip's temperature sensor goes into STATS. Over 75 C the frame-rate cap halves and an EVENT tells
  VHS, which shows a toast. Decision N17.

### 6.4 LED, microSD, battery

- **LED (GPIO21, lit low) (N12):**
  - slow blink: no network or set-up needed;
  - short blinks: joining;
  - off: connected and idle;
  - **on while streaming** (the privacy light);
  - fast blink: pairing window.
- **No microSD in v1:** it shares GPIO21 with the LED [F]. Recording on the card when Wi-Fi is lost is a later option
  (L3).
- **Battery:** charging works (a 3.7 V LiPo); no level reading without two wires [F]. Rough life [I]: 1000 mAh / about
  150-250 mA, about 4-6 h. Some power banks switch off under about 100 mA; at about 140 mA average this one should not
  [I].

### 6.5 OTA and release

- **Partitions:** two app slots of about 3 MB each, NVS and otadata in 8 MB [I: the IDF two-OTA layout].
- **`POST /update` with the token** writes the other slot, checks it and switches (with rollback on a failed first
  start). Rec (mine): updates from a PC (`curl` or `tools/check_cam.py --update`); VHS-driven updates later (N13).
- **Release:**
  - the GitHub release carries the merged factory image and its esptool line;
  - first flash over USB-C (`pio run -t upload`);
  - the native USB normally resets into download mode by itself; a crashed or USB-mode firmware needs BOOT held while
    RESET is pressed [I].

---

## 7. VHS changes

### 7.1 The seam: a camera behind `V4l2Api` (Rec (mine))

| Option | Shape | For | Against |
|---|---|---|---|
| **A. `NetCamera : V4l2Api`** | `NetCamera` answers the V4L2 calls the capture thread makes, like `FakeCamera`: QUERYCAP, ENUM_FMT (MJPG), ENUM_FRAMESIZES / FRAMEINTERVALS (the camera's sizes and rates), S_FMT / S_PARM (sent to the camera), QUERYCTRL / QUERYMENU / G_CTRL / S_CTRL (the camera's controls), REQBUFS / mmap / QBUF / DQBUF (buffers filled from the stream), STREAMON / OFF (open and close `/av`), `poll_in` (a frame ready). A routing `V4l2Api` sends `net:` paths to it and the rest to the kernel, as `FakeCameraBus` routes by path [F] | Every tested piece of `Capture` (states, photo slot, tap, warm-up, mode switches, time-lapse sleep and lock, exposure, controls) works as is. The fake camera's emulation core can be shared (one refactor). Recording, Scenes, Edit and Merge see the same files. Each step is tested against the fake server | The network has to speak in errnos; a few V4L2-shaped assumptions leak (30 fps, warm-up, "plug in" texts), each handled in 7.6 |
| B. A `FrameSource` interface | `Capture` becomes `V4l2Source`; a new `NetSource` | Network states are first-class | Reimplements or splits the 1133-line capture thread (photo slot, tap, warm-up, sleep, lock, exposure, controls): the heart of a working app, and about twice the code |

**Errno map (option A) [I]:**

| Network event | V4L2 answer | Capture state | Shown (proposed, section 8) |
|---|---|---|---|
| Unreachable or timeout at `open` | `-1` ENOENT | NoCamera (retried every `retry_ms`) | "Garden cam is not reachable" |
| HTTP 401 | EACCES | NoAccess | "Garden cam refused VHS: pair it again" |
| HTTP 409 | EBUSY | Busy | "Garden cam is in use by another device" |
| Stream lost, within the hold | no frame (`poll_in` 0) | Streaming (no frames) | "Reconnecting..." over the last picture |
| Stream lost, past the hold | ENODEV at DQBUF | Lost, then NotBack | "Garden cam is not reachable" |
| A camera restart (new boot id) | ENODEV | Lost; back within `back_window_ms` 10 s with the same id: Streaming at once (as a replug) | toast "Garden cam restarted." (proposed) |

**Sizes:**
- **Live view:** `NetCamera` streams at the size S_FMT asked. Each frame's size is checked (Capture's `expect` filter
  [F]).
- **Photo:** the Light mode's hold switches to the photo size (QXGA on the OV3660) and back, as on a USB camera.
- **Lines [I]:**
  - about 900 for `NetCamera` and its transport;
  - about 200 to pull the shared emulation core (formats, controls, buffers) out of `fake_camera.cpp`, which then
    uses it too.

### 7.2 Finder, chooser, identity, stores

- **`CompositeFinder`:** `list()` = the USB cameras (`scan_cameras`) plus the saved network cameras, each with its last
  known state (reachable or not, from a background check every 10 s while the chooser shows). `find()` follows
  `camera_id` as today.
  - A remembered network camera that does not answer within 1.5 s while a USB camera is there falls back with the
    existing toast pattern, reworded "Garden cam is not reachable: using UGREEN FineCam." (proposed).
- **Identity:** `CamIdentity::stable` = `net:1a2b3c`, `product` = the camera's name, `manufacturer` "Seeed Studio" and
  the model in EXIF (the board, the sensor).
  - `camera_id`, `camera_sizes` and `cameras.json` key by `stable_key()` already [F SETTINGS.md]: no format change.
  - `camera_control_keys` falls back to the stable key [F camera_store.hpp]; the unit test checks it.
- **New file:** `~/.config/vhs/network-cameras.json` (0600, atomic, tolerant like the others):
  - its contents: `version`, and per id: `name`, `host` (mDNS), `address` (last), `port`, `ap_address` when in AP
    mode, `token`, `model`, `sensor`, `added`;
  - at most 16 cameras;
  - SETTINGS.md gains its section.
- **The chip and C:** cycle through the cameras that are there (USB and reachable network cameras), as today [F
  decisions.md 0.1.2].
- **`app.json`:** `"network": true`; the description and summary mention network cameras.

### 7.3 Discovery and pairing on the deck

- **`core/net/mdns.*`:** one query for `_vhs-cam._tcp.local` PTR, then SRV / TXT / A; answers within 1.5 s; sent on
  every up interface (IP_MULTICAST_IF). Pure parsing, unit-tested with captured packets.
- **`core/net/pairing.*`:** `POST /pair` polled for 60 s after "Pair" is pressed; on an answer, `GET /info` with the
  token, then the name.

### 7.4 Controls: the camera's list on the existing pages

- The firmware publishes its controls (`GET /controls`). `NetCamera` gives each a V4L2 id:

  | Firmware control (OV3660) | V4L2 id (VHS's name) | Kind and range [F 2.2] |
  |---|---|---|
  | brightness | `V4L2_CID_BRIGHTNESS` (Brightness) | Number -3..3 |
  | contrast | `V4L2_CID_CONTRAST` | Number -3..3 |
  | saturation | `V4L2_CID_SATURATION` | Number -4..4 |
  | sharpness | `V4L2_CID_SHARPNESS` | Number -3..3 |
  | hmirror / vflip | `V4L2_CID_HFLIP` (Mirror) / `V4L2_CID_VFLIP` | Switch (whether VHS's `excluded()` list drops VFLIP as "orientation" is [U]) |
  | special_effect | `V4L2_CID_COLORFX` (Colour effects) | Menu: None, Negative, Black & White, Red, Green, Blue, Sepia |
  | whitebal + wb_mode | `V4L2_CID_AUTO_N_PRESET_WHITE_BALANCE` (`white_balance_preset`, already in VHS's known list [F fake_camera.hpp]) | Menu: Auto, Sunny, Cloudy, Office, Home |
  | exposure_ctrl + aec_value | `V4L2_CID_EXPOSURE_AUTO` (Manual / Aperture priority) + `V4L2_CID_EXPOSURE_ABSOLUTE` | so VHS's Exposure row (stops, from the picture's luma) and the time-lapse lock work; whether `aec_value` is proportional to the shutter time is [U] (B141) |
  | ae_level | `V4L2_CID_AUTO_EXPOSURE_BIAS` (Exposure bias) | Number -5..5 |
  | gain_ctrl + agc_gain | `V4L2_CID_AUTOGAIN` + `V4L2_CID_GAIN` | Switch, Number 0..64 (paired, as `kPairs` does [F]) |
  | quality, frame-rate cap | private ids | on the network camera's own page instead (N4) |
  | denoise, gain ceiling, AEC2, DCW, BPC, WPC, raw gamma, lens correction | not listed | firmware defaults |

- **Pages:** about 11 rows, under `kMaxControlRows` 24 [F]. The white-balance Kelvin, zoom and power-line rows do not
  show: the camera has no such control. A control the firmware adds later gets a private id and its own name with no
  VHS change [F: the extra machinery shows a driver's own controls by name].
- **Saving:** `cameras.json` keeps what the user changed, written at every open as for UVC; the firmware also keeps its
  last settings for plain viewers.

### 7.5 Photo, recording, time-lapse, Scenes, Edit, Merge

| Feature | On a network camera |
|---|---|
| **Photo (Instant)** | the next frame of the stream (the Video or Photo size, as today) |
| **Photo (Light)** | hold at the photo size (2048x1536 on the OV3660): the stream switches, the photo is taken after the warm-up, then back. Rec (mine): Light is the default on network cameras (the preview's size is small); the board's SoC rule otherwise picks Instant on a Pi 4B [F SETTINGS.md `photo_mode`]. Decision N18 |
| **Recording, MJPEG copy** | the camera's JPEGs into MKV with AAC from the camera's sound (the existing path, `FrameSrc::Mjpeg`) |
| **Recording, H.264** | the deck decodes the camera's JPEG and encodes (hardware on seveninch), as for a USB camera |
| **Time-lapse** | `set_asleep(true)` is STREAMOFF: VHS closes `/av` and the camera stops its sensor (low power); the wake is STREAMON plus the camera's start. Rec (mine): the wake lead for a network camera is 4 s instead of 1.5 s [I: connect + sensor start + warm-up; B142 measures]. The lock is the exposure and white-balance switches (7.4) |
| **Scenes, Edit, Merge, Convert, Copy** | unchanged: the files are VHS's own MKV / MP4. A network scene's MJPEG has a variable frame rate with gaps, which Edit and Merge already handle (report 065 1.3) |

### 7.6 V4L2-shaped assumptions to fix (small, generic)

1. **The 30 fps sizes** (`CameraSizes`, `formats.hpp` 84 [F]).
   - A network camera lists 10-25 fps, so no size would qualify.
   - Rule: the sizes at the camera's highest listed rate when it lists no 30 fps size. This also helps a UVC camera
     that tops out at 15 or 25 fps.
   - The Format rows add "about 15 fps" for such sizes (proposed).
2. **`kWarmupFrames` = 15** [F]: 15 frames are 3 s at 5 fps (QXGA). Rule: a warm-up per camera. The network camera's
   firmware already drops its own settle frames after a size change, so 3 frames (`CaptureConfig::warmup_for(ref)`,
   one call site).
3. **The time-lapse wake lead** (above).
4. **Texts:** "Plug the camera into a USB port", "(not plugged in)" and the replug hint have network forms (section 8).
   `replug_hint` is false for `net:` (its bus driver is empty).
5. **`exposure_auto_priority`:** absent on the network camera, which the code already handles.

### 7.7 Wi-Fi drops

- **Hold:**
  - `NetCamera` hides a drop for up to `hold_ms`: frames stop, `poll_in` times out, no errno;
  - the transport reconnects meanwhile;
  - when it is back, the stream goes on in the same Capture session (same `gen`), so a recording goes on.
- **`hold_ms`:**
  - while recording: 10 s (N6);
  - otherwise: 3 s, then ENODEV, so the live view shows "not reachable" quickly.
- **The scene across a drop:**
  - the video has a gap (MKV with variable frame rate: playback holds the last picture);
  - the sound gets silence for the lost samples, so sync is kept;
  - the camera's sample position and the device time give the lost length (same boot id);
  - after a camera restart the length is unknown, so the scene ends (`RecStop::CameraLost`, the existing path).
- **While held:**
  - the REC timer runs;
  - the REC tag adds "Waiting for Garden cam" (proposed);
  - a toast at the end: "Garden cam was away for 6 s: the scene has a gap." (proposed).
- **Past the hold:** the loss ends the scene as for an unplugged camera, with the network toast "Garden cam is not
  reachable: the scene was saved." (proposed).
- **The recorder under bursts [I]:**
  - after a stall, sound and frames arrive together, in device order;
  - the writer's interleave (video waits for the sound up to `audio_stall_ms` 600 [F]) sees them in order;
  - the unit test replays a 2 s pause and a burst through the fake server and checks the packet order and the clap
    (V2).

### 7.8 Sound input

- **`SoundSource::Network`:** "Camera microphone" means the network camera's own microphone when the camera in use is a
  network camera.
  - `plan_sound_input` gets a `NetMic` beside the `MicCard`.
  - The chooser's first row reads "Camera microphone", with the detail "Over Wi-Fi - 16 kHz" (proposed).
  - The other cards, the headsets and "No sound" stay as today.
- **`core/audio/net_capture.*` (`NetAudioCapture`):** the same shape as `BtInputCapture` [F]: a thread, a `FrameSink`,
  `CaptureOptions` (`on_period` for the meter, `on_gap`, `on_clock`).
  - While recording it rides on the camera's `/av` (one connection).
  - On the Microphone page (the camera is released while Settings shows [F SETTINGS.md]) it opens `/av?video=0`.
- **Processing:** the `ProcessingSink` (soft gain, low cut, limiter, mute, the meter) works unchanged.
  - The PDM microphone is quiet and has a DC offset [I]: the DC blocker and Soft gain cover it.
  - There is no hardware level control (the Input level row does not show).
- **Mixed cases:**
  - a network camera's picture with a deck card or a headset: allowed (4.4, B139);
  - a USB camera with a network camera's microphone (a wireless microphone): later (N16).

### 7.9 Headless harness: a fake network camera

- **`core/net/fake_netcam.*`** (C++, in-process): an HTTP server on 127.0.0.1 with a random port, speaking 4.2 and 4.3.
  - **Picture:** the fake camera's test card as JPEG, with the frame number drawn, as `test_decoder_step` does [F
    DEVELOPMENT.md E6].
  - **Sound:** a 440 Hz tone and a "clap": a white frame and a tone burst at the same instant.
  - **Faults:** pause N ms; drop the connection; 401; 409; a slow link (kbps); a restart (new boot id); clock drift
    (ppm) and jitter; a size change; refuse `/pair` outside the window.
- **Hooks for the scenes** (with `VHS_FAKE`):
  - `VHS_FAKE_NET="Garden cam:ok,Porch:unreachable"` (saved network cameras and their behaviour);
  - `VHS_FAKE_NET_FAULT=drop@4000` and the like;
  - `VHS_FAKE_MDNS=...`.
- **`tools/fake_netcam.py`** in the firmware repository: the same protocol in Python, for trying VHS on a deck without
  the camera, and for plain viewers.

### 7.10 Code map (new and changed)

| Path | New / changed | Lines [I] |
|---|---|---|
| `core/net/proto.*` (records, JSON of HELLO / info / controls, the control id table) | new, pure | 450 |
| `core/net/clock_map.*` | new, pure | 120 |
| `core/net/http_client.*` (blocking HTTP/1.1 over a socket: GET / POST, headers, chunked or raw body, timeouts) | new | 300 |
| `core/net/net_camera.*` (the V4L2 emulation and the transport) | new | 900 |
| `camera/uvc_emu.*` (shared with `fake_camera.*`) | refactor | 200 moved |
| `core/net/{net_store,mdns,pairing}.*` | new | 600 |
| `core/net/fake_netcam.*` | new (tests) | 600 |
| `core/audio/net_capture.*`, `sound_input.*` | new, changed | 350 |
| `camera/camera.*` (`CompositeFinder`), the routing `V4l2Api` | changed, new | 250 |
| `camera/capture.*` (warm-up per camera), `modes/formats.*` / `select.*` (rates), `timelapse/*` (wake lead) | changed | 120 |
| `app/controller*.cpp` (network cameras in the lists, pairing flow, hold, toasts, the sound plan) | changed | 500 |
| `ui/*` (section 8) | new, changed | 1000 |
| Tests (`test_net_*.cpp`) and scenes | new | 1500 + scenes |

---

## 8. UI (the owner designs the screens; none is designed here)

### 8.1 Screens and states

1. **Settings > Camera pick list** with network cameras: the USB cameras, then the saved network cameras (name; state
   "Wi-Fi", "Camera network" or "Not reachable"), then a row **"Add network camera"**. The row affordance rule applies
   (chevron / grey info / action dot on every row [memory rule]).
2. **Add network camera:**
   - a list of the cameras found on the network (name, model, "New" or "Saved"), refreshed;
   - "Enter an address" (an address field, a token field: the keyboard first, the on-screen keyboard only without one
     [memory rule]);
   - an empty state: "No network camera found. Check that the camera is on and on the same Wi-Fi." (proposed);
   - a help line for the USB serial set-up.
3. **Pairing:** "Hold the BOOT button on Garden cam for 3 seconds." with a 60 s countdown and Cancel; then "Paired."
   and the name field. Failures: "The button was not pressed in time." / "Garden cam did not answer." (proposed).
4. **Network camera page** (from the pick list):
   - name (rename), address, the mode (Home Wi-Fi / Camera network);
   - signal, frames per second, temperature (live while it streams);
   - **Picture quality** (High / Normal / Low), **Frame rate** (Fastest / 15 / 10 / 5 fps);
   - **Forget this camera** (asks).
5. **Capture page, network states** (the picture area and the NoCamera page's variants):
   - "Connecting to Garden cam..." (spinner or text);
   - "Reconnecting..." over the last picture dimmed (as Lost);
   - "Garden cam is not reachable. Check that it has power and the same Wi-Fi." with Scenes and Settings;
   - "Garden cam refused VHS: pair it again.";
   - "Garden cam is in use by another device.";
   - a weak-signal or dropping-frames toast ("Weak Wi-Fi: Garden cam is dropping frames.").
6. **Camera chip:** a network glyph beside the name (design: the Wi-Fi bars or a small antenna).
7. **REC tag while held:** "Waiting for Garden cam" and the end toasts (7.7).
8. **Sound input chooser:** the "Camera microphone" row's detail for a network camera.
9. **Format page:** the rate note on network sizes.

### 8.2 Design questions for the owner

- D1: The network camera's own page: a page of its own, or rows under Camera controls?
- D2: Where "Add network camera" lives: a row of the Camera pick list (Rec (mine)) or a Settings row?
- D3: The glyph that tells a network camera from a USB one (chip, pick list, Scenes rows?). Should Scenes rows show
  which camera recorded a scene? Not today [F]. Rec (mine): no.
- D4: Show the live signal and fps on the capture page, or only on the network camera's page? Rec (mine): only the
  weak-signal toast on the capture page.
- D5: The hold while recording: what the REC tag says, and whether a beep or toast marks the return.

---

## 9. Tests

### 9.1 Without the camera (the PC; deck-verifier on a deck)

- **Firmware host tests** (`pio test -e native`): the record encoder (byte layout, header length, sequence numbers),
  the control descriptor JSON, the CLI parser (the password never echoed), the token check and the private-address
  rule, the LED pattern table.
- **VHS unit tests** (new groups `net`, `netcam`, `netaudio`):
  - the record parser (split reads, garbage, a long header, chunked bodies);
  - `ClockMap` (jitter, drift, a stall, a restart);
  - the mDNS parser;
  - `NetCamera` against the fake server: every V4L2 call, every row of the errno map, the hold, the size switch, the
    controls round trip, the photo hold, sleep and wake;
  - `NetAudioCapture` (gaps, clock pairs);
  - `network-cameras.json` (0600, tolerant read, no token in any log line: grep the captured stderr);
  - the Format rule at 15 fps;
  - the warm-up per camera.
- **End to end on the fake server:** record 20 s through the real recorder (MJPEG copy and x264), then:
  - probe the file;
  - the clap in sync within one AAC frame;
  - a 2 s drop in the middle: the scene goes on, the gap is silence of the right length, sync after the gap;
  - a restart: the scene ends cleanly;
  - Edit (a cut across the gap) and Merge of two network scenes;
  - a time-lapse of 10 frames with sleep.
- **Headless scenes** (each also `-small` 480x320 and `-narrow` 320x480, and the Square class):
  - `netcam-picklist`, `netcam-add` (found list and empty), `netcam-pair`, `netcam-page`;
  - `netcam-connecting`, `netcam-reconnecting`, `netcam-unreachable`, `netcam-refused`, `netcam-busy`;
  - `netcam-rec-hold`, `netcam-sound-input`, `netcam-format`, `netcam-cjk` (a camera named in CJK).
- **Without hardware on a deck:** `tools/fake_netcam.py` on the PC or the deck stands in for the camera (the
  deck-verifier's flow, LAN or loopback).

### 9.2 Hardware needed

- **Must have:**
  - the owner's XIAO ESP32S3 Sense (OV3660) **with its U.FL antenna fitted** and the heat sink;
  - a USB-C data cable;
  - a USB charger or power bank for placing it;
  - seveninch (Pi 4B, 800x480) with VHS;
  - the home 2.4 GHz Wi-Fi without client isolation.
- **For the routerless set-up:** the TP-Link dongle 2357:0109 on seveninch.
- **Optional:** a LiPo cell (battery run), a phone or PC browser (plain viewer), a second deck (Busy), Home Assistant
  (`/stream` check).

### 9.3 Board tests (B132-B152; seveninch + the owner's XIAO; about 90 minutes)

| # | Step | Expect |
|---|---|---|
| B132 | `tools/check_cam.py <addr>` from the PC (token from a file) | `/info` lists OV3660 and the sizes; a request without the token is 401; a 30 s `/av`: fps per size and quality, Mbit/s, PCM continuous, CLOCK every 1 s, timestamps rising; numbers kept for the docs |
| B133 | VHS: Settings > Camera > Add network camera | The camera is found by mDNS (else typed address); pairing by BOOT 3 s works; the name is kept; `network-cameras.json` is 0600 and holds the token; no token in `journalctl` / the VHS log |
| B134 | Live view at 640x480, 1280x720 and 1600x1200 for 1 min each | Picture smooth; the stats line's fps against B132; latency by eye (a stopwatch on a phone filmed: about 150-300 ms [I]) |
| B135 | Photo, Instant and Light | The Light photo is 2048x1536 with EXIF Make / Model; back to the preview within 3 s |
| B136 | 2 min MJPEG copy 720p with the camera microphone, a clap at 0:05 and 1:55 | Plays; the clap in sync at both ends (within 40 ms; `ffprobe` frame and sound times); Scenes row normal |
| B137 | 2 min H.264 720p (seveninch's hardware encoder) | Plays; same sync |
| B138 | The clap test for `video_bias_us`: film a clap close to the camera, read the offset, set the constant, repeat | Offset under 20 ms after calibration |
| B139 | The network camera's picture with seveninch's USB sound card (or a headset) | Sync within 40 ms |
| B140 | (a) Recording; carry the camera out of range (or switch the router's Wi-Fi off) for 5 s, then back. (b) Recording; unplug the camera's power for 5 s, plug it back | (a) "Waiting for ..." while away; the scene goes on with a gap of silence of the right length; the clap after the gap is in sync. (b) The restart has a new boot id: the scene ends cleanly with the toast, the file plays |
| B141 | Camera controls page: each row; Exposure stops; Mirror and Flip | Each change shows in the picture; values kept after closing and reopening VHS |
| B142 | Time-lapse 30 s interval, 5 shots, then 1 s interval, 20 shots | Sleep and wake between shots (the LED off between them); the movie has every shot; measure the wake time for the lead |
| B143 | Edit a network scene across the gap of B140; Merge two network scenes | As for USB scenes |
| B144 | Microphone page with the network camera | The meter moves; Soft gain, Low cut, Mute act |
| B145 | Plain viewer: `http://<addr>/stream?t=...` in a PC browser while VHS is closed; then open VHS | The browser shows the stream; VHS shows "in use by another device" until the browser closes |
| B146 | 30 min stream at 720p (owner by the camera) | Temperature in STATS (heat sink on); no throttle event under 75 C, or it shows its toast; no disconnect |
| B147 | OTA: `check_cam.py --update release/firmware.bin` | The camera restarts on the new version; VHS reconnects |
| B148 | The camera on battery for a recording (optional) | It runs; time noted |
| B149 | VHS with the FineCam or C270 also plugged | Both in the chooser; C switches between USB and network; each keeps its controls |
| B150 | **Dongle check (seveninch, read-only):** `lsusb \| grep 2357:0109`; `lsusb -t` (Driver=rtl8xxxu); `dmesg \| grep -i -E 'rtl8xxxu\|8192eu'` (firmware loaded); `ls /lib/firmware/rtlwifi/rtl8192eu_nic.bin*`; `dpkg -S rtl8192eu_nic.bin`; `uname -r`; `iw dev` (wlan0 brcmfmac and wlan1, their MACs); `iw phy <phyN> info` (managed and AP among the interface modes); `nmcli device status`; `ip route` (one default route) | Driver and firmware present, two Wi-Fi devices, wlan1 not yet used. A missing firmware package is a `sudo apt install firmware-realtek` step for the owner |
| B151 | **Camera network:** camera `mode ap` over USB serial; on seveninch the two `nmcli` steps of 3.4 (the owner types the passphrase); then `ip route get 10.44.0.1` and `ping -c3 10.44.0.1`; `curl -s -o /dev/null -w '%{http_code}' http://10.44.0.1/info` (401 without the token); VHS: pair at 10.44.0.1 and record 2 min | Route through wlan1, the default route unchanged (internet still works: `ping 1.1.1.1` through wlan0 or eth0); VHS records with sound; the launcher's Wi-Fi indicator still shows the home network (to note: which adapter it shows) |
| B152 | Auto-fallback: switch the home Wi-Fi off (or carry the camera out of range), restart the camera | After 30 s the camera's own network comes up; seveninch's wlan1 joins it by itself; VHS finds the camera at its AP address |

### 9.4 What the owner does by hand, and what can be automated

| By hand (the owner) | Automated (agents) |
|---|---|
| Plug the XIAO into this PC (and into seveninch for B150-B152); fit the antenna and heat sink | Build the firmware (`pio run`), its host tests, the release images |
| The **first flash**: Claude can run `pio run -t upload --upload-port COMx` from this PC once the board is plugged in. If it does not connect, the owner holds BOOT, taps RESET and releases BOOT | Build VHS (`build.sh host`, `cross`), unit tests, scenes, the `.deb` |
| **Type every Wi-Fi password and the AP passphrase himself** (the serial console, `nmcli` on seveninch). Never in a chat, a file, a report or a repository | Deploy VHS to seveninch over ssh and run the read-only checks (deck-verifier); B150 is read-only |
| Press the BOOT button for pairing; set the token file for `check_cam.py` (or let VHS pair) | `check_cam.py` against the camera from the PC or the deck (fps, Mbit/s, timestamps, auth refusal) |
| Physical steps: clap, walk out of range, unplug the camera's power, place it, watch the LED, touch tests on the deck | `ffprobe` of the recordings for the A/V offsets, screenshots, logs, the stats lines |
| `sudo apt install firmware-realtek` if B150 finds it missing; the `nmcli` profile of 3.4 | |

---

## 10. Phases and tasks

### 10.1 Order

- **F0 probe** (first, before any plan detail is final): a throw-away firmware on the owner's camera.
  - OV3660 init and detection; JPEG size and frame rate per size at quality 10 / 12 / 15 over 10 s (serial log);
  - the PDM microphone's level at 16 kHz;
  - TCP throughput to seveninch (`nc` on the deck);
  - the chip temperature after 10 min;
  - whether the IDF build on pioarduino works for camera + mic.
  - The results replace the [I] numbers of 4.6 and 6.3.
- **Phase 1 (VHS 0.9.0, firmware 0.1.0):** modes (a) and (b1), pairing, the network source, sound, the plain
  endpoints, OTA.
- **Later:**
  - L1: USB webcam mode spike (3.6);
  - L2: the guided set-up in VHS (5.1);
  - L3: microSD recording on the camera during a drop;
  - L4: a wireless-microphone use of a network camera with a USB camera;
  - L5: OTA from VHS;
  - L6: a battery reading (two wires);
  - L7: other ESP32-S3 camera boards (Freenove, ESP32-S3-EYE) as more envs;
  - L8: a launcher capability for a second Wi-Fi adapter.

### 10.2 Tasks

| # | Task | Tier | Size [I] | After |
|---|---|---|---|---|
| F0 | Probe firmware and measurements (above); owner about 30 min | Medium | ~300 lines, 1 day | none |
| F1 | Repo skeleton: `platformio.ini` (pinned pioarduino, `seeed_xiao_esp32s3`, `qio_opi`, partitions), `no_local_paths.py`, LICENSE, README, PROTOCOL.md, CI | Light | ~200 | F0 |
| F2 | `store`, `serial_cli` (password without echo), `wifi` (STA list, AP mode with generated passphrase and subnet, auto-fallback, power save off while streaming), `mdns`, `led` | Medium | ~650 | F1 |
| F3 | `camera`: XIAO pins, sensor detection (OV3660 / OV5640 / OV2640), size and rate table per sensor (from F0), the control descriptor (ranges per sensor), grab task with the latest slot, the rate cap, start and stop | Medium | ~550 | F1 |
| F4 | `mic`: I2S PDM RX 16 / 32 kHz, the ring, stamps, positions, lost counts | Medium | ~220 | F1 |
| F5 | `stream`: `/av` (records, sound first, newest frame, CLOCK, STATS, EVENT, one client, 409), `/stream`, `/snapshot.jpg`; auth (Bearer, `?t=`), private-address rule, rate limit | Careful | ~650 | F2-F4 |
| F6 | `http_api`: `/info`, `/controls`, `/settings`, `/pair` (BOOT 3 s window), `/update` (OTA with rollback), `/reboot`; temperature and throttle | Medium | ~450 | F5 |
| F7 | Host tests; `tools/check_cam.py`; `tools/fake_netcam.py`; release images | Medium | ~700 | F5, F6 |
| V1 | `core/net/proto.*`, `clock_map.*`, `http_client.*` (pure parts first) and their tests | Medium | ~870 + 500 test | PROTOCOL.md |
| V2 | `core/net/fake_netcam.*` (the fake server, faults) | Medium | ~600 | V1 |
| V3 | `camera/uvc_emu.*` (from `fake_camera.*`), `core/net/net_camera.*` (emulation, transport, errno map, hold), routing `V4l2Api` | Careful | ~1100 | V1, V2 |
| V4 | `CompositeFinder`, `network-cameras.json`, identity and EXIF, chooser rows, the chip, `app.json` | Medium | ~450 | V3 |
| V5 | `NetAudioCapture`, `SoundSource::Network`, the sound plan and chooser, REC and Microphone page wiring | Medium | ~400 | V3 |
| V6 | The generic fixes of 7.6 (rates, warm-up per camera, wake lead) and the recording hold and toasts (7.7) | Careful | ~300 | V3 |
| V7 | `mdns.*`, `pairing.*`, the Controller's add, pair, rename and forget flows | Medium | ~650 | V4 |
| V8 | UI of section 8 (pick list, add, pairing, network camera page, capture-page states, chooser detail, Format note) and scenes | Heavy (UI breadth over 6 sizes) | ~1000 + scenes | mockups, V4-V7 |
| V9 | Docs: README, USER-GUIDE (set-up, the dongle step), DEVELOPMENT, SETTINGS (`network-cameras.json`), decisions, CHANGELOG; BOARD-TESTS B132-B152 | Light | | all |
| B | Board tests (9.3) with the owner | deck-verifier | ~1 day + owner ~1.5 h | F7, V8 |

- **Total [I]:** firmware about 3,700 lines (4-5 worker-days with F0); VHS about 6,300 lines with tests (8-10
  worker-days); board tests about 1 day.
- **Before the mockups:** F0-F7 and V1-V7 can be built and tested (the engine and the flows); only V8 waits.

---

## 11. Risks

- **The OV3660's frame rates on the XIAO** are unknown [U]. If 720p JPEG runs at only 5-8 fps, 1024x768 (binned) is the
  better recording size. F0 decides before the defaults are fixed.
- **Home Wi-Fi throughput and mesh behaviour** [U]: a mesh may route the camera through a node, and mDNS between nodes
  is not certain. A typed or remembered address is the fallback.
- **Heat:** 63.6 C peak without a heat sink in Seeed's test [F]; continuous streaming is the worst case. The heat sink
  is required, the temperature is reported, and the throttle is the safety net.
- **The V4L2 emulation** carries network meaning in errnos. Mitigations:
  - the errno map is one table, unit-tested row by row against the fake server;
  - the capture thread is untouched apart from the warm-up hook.
- **Bursts after a stall** and the recorder's interleave [I]: covered by the replayed-stall test (V2) and B140.
- **The A/V bias** of the frame buffer's timestamp [I]: calibrated once (B138). A different sensor (OV5640) may need its
  own constant (per sensor in the firmware).
- **pioarduino and ESP-IDF via PlatformIO** are community-maintained [I]. Mitigations: pin the release; Arduino 3.x as
  the fallback (6.1).
- **Security is LAN-grade:** the token is readable by anyone with the Wi-Fi key and a sniffer; tokens in URLs leak to
  history. Documented, not solved.
- **The dongle:** rtl8xxxu stability with the 8192EU [U]; firmware package [U]; NetworkManager managing two Wi-Fi
  devices while the launcher assumes one [F stale]. The Settings page may show the wrong adapter after B151 [I].
- **Battery and power banks:** life about 4-6 h on 1000 mAh [I]; some banks cut out at low current [I].
- **The BOOT button** must be reachable with the camera board fitted [I]; else pairing falls back to the token over USB.
- **Privacy and law:** a remote camera with sound records other people. The LED and the README say so; VHS's own
  rules are unchanged.

---

## 12. For the owner

### 12.1 Screens that need mockups (the owner designs them)

1. Settings > Camera pick list with network cameras and "Add network camera" (all classes).
2. Add network camera: the found list, the empty state, "Enter an address" (address and token).
3. Pairing: the BOOT instruction with the countdown, success with the name field, the failures.
4. The network camera page (name, address, mode, signal, fps, temperature, Picture quality, Frame rate, Forget and its
   question).
5. Capture page network states: connecting, reconnecting over the last picture, not reachable, refused, busy, the
   weak-signal toast.
6. The camera chip with the network glyph.
7. REC while the camera is away ("Waiting for ...") and the end toasts.
8. The sound input chooser's "Camera microphone" row for a network camera.
9. The Format page's rate note.

### 12.2 Decisions (each with my recommendation; none is decided)

| # | Question | Rec (mine) |
|---|---|---|
| N1 | Repository name and licence | `vhs-netcam`, MIT |
| N2 | Firmware framework | ESP-IDF 5.x via PlatformIO (pioarduino, pinned); Arduino 3.x as the fallback |
| N3 | Protocol | `/av` framed stream for VHS, plus `/stream` and `/snapshot.jpg` for other viewers |
| N4 | Picture defaults | VHS's Format row sets the size; frame-rate cap "fastest up to 20 fps"; quality Normal (12); plain viewers 800x600; quality and rate on the network camera's page |
| N5 | Sound | 16 kHz mono 16-bit raw; 32 kHz as a setting |
| N6 | A Wi-Fi drop while recording | Hold up to 10 s, then end the scene; a camera restart ends it at once |
| N7 | Wi-Fi set-up in phase 1 | USB serial console (PC or the deck's Serial Console app) plus BOOT-button pairing in VHS; the guided set-up in VHS later (L2) |
| N8 | Plain viewers | On, with `?t=<token>` allowed and a README warning |
| N9 | Connection modes in phase 1 | Home Wi-Fi (up to 3 networks) and the camera's own network, with auto-fallback after 30 s; AP-only, never AP+STA |
| N10 | Seveninch on the camera's network | The USB dongle on wlan1 with the documented `nmcli` step (no default route, pinned by MAC); a launcher capability only later (L8) |
| N11 | Several clients | One stream at a time, first come first served; snapshot and info always |
| N12 | The LED | On while streaming (privacy light); no microSD in v1 |
| N13 | Firmware updates | HTTP OTA with the token from a PC; from VHS later (L5) |
| N14 | AP subnet default | 10.44.0.1/24, a setting (not 192.168.4.1) |
| N15 | USB webcam mode | A later spike (L1), not in phase 1 |
| N16 | A network microphone with a USB camera | Later (L4) |
| N17 | Heat | Report the temperature; halve the frame-rate cap over 75 C and show a toast |
| N18 | Photo mode on network cameras | Light by default (the photo at 2048x1536) |
| N19 | Where "Add network camera" lives | A row at the end of the Camera pick list |
| N20 | Recording hold wording and signal display | Per the mockups (8.2 D4, D5) |
| N21 | Release numbers | VHS 0.9.0; firmware 0.1.0 |
| N22 | The order | F0 on the owner's camera first; then firmware and VHS engine in parallel; mockups during that; V8 last |

---

## Sources

- Seeed Studio wiki, "Getting started with XIAO ESP32S3 (Sense)" (`wiki.seeedstudio.com/xiao_esp32s3_getting_started/`):
  memory, sensors, microphone pins, LED and SD pins, battery, current, heat, antenna.
- `espressif/esp32-camera` (README; `driver/include/sensor.h`, `esp_camera.h`; `sensors/ov3660.c`, master).
- ESP-IDF ESP32-S3 docs: "Wi-Fi Performance and Power Save" (throughput table, power save); `esp_wifi` API reference
  (AP+STA channel note).
- esp-usb docs, "USB Device Stack" for ESP32-S3 (full speed, endpoints, shared PHY).
- esp-iot-solution docs: `usb_device_uvc`, `usb_device_uac`; the `usb_webcam` README; the `examples/usb/device` listing.
- Linux mainline: `drivers/net/wireless/realtek/rtl8xxxu/core.c` and `8192e.c`;
  `drivers/net/wireless/ath/ath9k/hif_usb.c`; `usb.ids` (the usbids mirror).
- Local: the VHS source and docs, the launcher checkout, `radar_cyd`, `plant-a-seed`, the PlatformIO install.

## Not verified

- The OV3660's JPEG frame rates and sizes per quality on the XIAO; the PDM microphone's level, noise and best rate.
- Real Wi-Fi throughput and mDNS in the owner's home; the latency figures.
- The `video_bias_us` value; `aec_value`'s linearity; VFLIP passing VHS's `excluded()` list.
- Seveninch's kernel and firmware for the dongle; rtl8xxxu stability; the launcher's behaviour with two Wi-Fi
  adapters (the launcher read is the stale checkout of 2026-11-14).
- Everything about USB webcam mode on Linux (bulk, rates, UVC+UAC, flashing back).
- That the BOOT button is reachable on the assembled Sense and readable as GPIO0 during run time.
