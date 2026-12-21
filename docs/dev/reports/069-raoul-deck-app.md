# 069 - Raoul on the deck: a thin-client launcher app (design study)

Date: 2026-12-19. Status: **study only**. No code, no commit, no hub change, no board touched.

Owner decisions this study starts from: the deck app is a **thin client** of the Raoul hub that runs on bee (speech to
text, wake word, speech synthesis, the Claude brain, Home Assistant and memory stay on the hub); a **local engine**
(Whisper / Piper / `claude` CLI on a Pi 5) may come later behind the same app interface; **any** USB camera, **any**
audio input and output (USB mic, webcam mic, Bluetooth headset, USB / analog / HDMI speaker).

Sources (all read on 2026-12-19, details in Appendix A):

- Raoul: `C:\CLAUDE\RAOUL` (README, `hub/hub.py`, `wifilink.py`, `mcp_server.py`, `brain.py`, `hubctl.py`, `sounds.py`,
  `test_logic.py`, `firmware/src`, `firmware/assets`, `deploy/*.service`). **It is not a git repository and another
  session was editing `hub.py` while this was written: every `hub.py` line number is of that snapshot.**
- Launcher: `docs/APP-CONTRACT.md` at `github/main` 013c56fe (the local checkout is behind, at #176).
- Apps repo `main` 720c45d: VHS 0.9.1 sources, Home Assistant 0.3.1 (libcurl WebSocket), `_common/headless`,
  `docs/APP-GUIDELINES.md`.
- Memory notes: launcher app SDK, Cassette (Bluetooth facts), VHS, VHS network camera, launcher 0.10.1.

Words: **hub** = the Raoul hub process (`hub.py`); **board** = what the hub drives (ESP32-S3 "Raoul", M5Stack Core2
"Raoul 2"); **deck** = any cyberdeck launcher board running the app; **brain** = `brain.py`, the hub's own Claude
session "home".

---

## 0. What exists: the facts this design rests on

### 0.1 One hub per board

| Instance | Board | HTTP API (127.0.0.1 only) | Notes | Source |
|---|---|---|---|---|
| `raoul-hub` + `raoul-brain` | ESP32-S3 (LAFVIN), camera | 8765 | Parakeet STT (`RAOUL_STT=parakeet`), `RAOUL_LINK=wifi`, mirrors hook events to 8767 | `deploy/raoul-hub.service` line 8; README 5-11 |
| `raoul2-hub` + `raoul2-brain` | M5Stack Core2, no camera, touch = button | 8767 | borrows the first hub's STT (`RAOUL_STT=http://127.0.0.1:8765`), shares its memory | `deploy/raoul2-*.service`; README 24-28 |

`Board` (`hub.py:91-216`) owns **one** link (USB or Wi-Fi) and turns frames into queues. `_open()` (`hub.py:112-117`)
tries USB, then `wifilink.connect()`. Any object with `read()`, `write()`, `close()` and `name` works as a link
(`UsbLink` `hub.py:66-88`, `WifiLink` `wifilink.py:31-59`). **A deck as "third board" = a third hub instance with a third
kind of link.** Claude Code sessions on the PC talk to the first Raoul only (README 28).

### 0.2 The frame protocol

Every frame: `A5 5A`, one kind byte, payload length u32 little-endian, payload (`firmware/src/main.cpp:2-5`). The hub
accepts the kinds `ABIHXK` from a board and refuses lengths over 4,000,000 bytes (`hub.py:165-207`).

**Board to hub**

| Kind | Payload | Source |
|---|---|---|
| `A` | microphone, **16 kHz signed 16-bit little-endian mono, 320 samples = 20 ms = 640 bytes per frame, sent all the time** | `main.cpp:17, 74-84`; hub queue of 500 frames, oldest dropped (`hub.py:99, 181-184`) |
| `B` | 1 byte, `1` pressed / `0` released (40 ms debounce). **All gesture logic is the hub's** | `main.cpp:86-93`; `hub.py:902-933` |
| `I` | JPEG of one snapshot; empty = no picture | `main.cpp:189-206` |
| `H` | status text, answer to `?`: `raoul 3 played=.. junk=.. wifi=.. rssi=.. up=<seconds> reset=.. p12=..`. The hub watches ` up=`: a smaller value means a restart, then it resends the settings (`V`) | `main.cpp:300-309`; `hub.py:189-203, 374` |
| `X` | 240x280 RGB565 screenshot (for `/screen`) | `main.cpp:297`; `hub.py:1083-1091` |
| `K` | crypto self-test answer, USB only | `main.cpp:227-240` |

**Hub to board**

| Kind | Payload | Source |
|---|---|---|
| `?` | every 5 s: the hub is alive | `hub.py:135-137` |
| `F` | face: `state\ttitle\tbody\ttop\tseconds\tdots`, UTF-8, cut at 600 bytes (a multibyte character can be cut). Title at most 18 characters, body at most 2 lines of 26, top at most 22, `seconds` = countdown ring, `dots` = one letter per session (`a` asks, `b` busy, `g` idle; capital = the one with the voice) | `hub.py:402-418`; `firmware/src/ui.h:326-381` |
| `L` | 3 bytes RGB, sent with each new face: off, live (40,0,0) red, think (30,18,0), talk (0,8,40) blue, ready (0,4,1), ask (40,24,0) | `hub.py:30-31, 419-421` |
| `P` | speaker, 16 kHz s16le mono, **2048-byte pieces (64 ms)**, kept **at most 0.3 s ahead** of real time; the hub applies the volume (a factor of at most 1.0) | `hub.py:619-635` |
| `Q` | stop speaking: flush | `hub.py:626-628`; `main.cpp:291` |
| `S` | snapshot, 1 byte: `0` = SVGA 800x600, `1` = the 5 MP mode | `hub.py:699`; `main.cpp:189-206`; `mcp_server.py:49-51` |
| `G` | photo preview: u32 offset + RGB565 (big-endian) of 200x150, 2000-byte pieces 12 ms apart | `hub.py:714-722`; `ui.h:383-393` |
| `V` | 2 bytes: brightness 10..100, French 0/1 | `hub.py:843-844`; `ui.h:218-223` |
| `X` | screenshot request | `hub.py:1086` |
| `U` | firmware piece: u32 offset, u32 total, bytes | `hub.py:1121-1125`; `main.cpp:258-282` |
| `W` | Wi-Fi provisioning, USB only | `main.cpp:298`; `firmware/src/link.h:136-161` |

### 0.3 Wake word, VAD and half duplex: all on the hub

- The board has **no VAD and no wake word**: it streams the microphone continuously (`main.cpp:74-95`); its only use of
  the level is the ring on its own screen.
- `Hub.listen_forever()` (`hub.py:892-996`) cuts utterances by loudness: a 20 ms chunk is voiced when its RMS is above
  `max(350, 3 x floor)` (`hub.py:946-948`); 5 voiced chunks (100 ms) start a recording with 20 chunks (400 ms) of
  pre-roll (`hub.py:894, 972-977`); a draft transcription starts after 0.2 s of quiet (`987-988`); 0.6 s of quiet or
  20 s of speech ends it (`989-992`). **These timers count chunks: they assume 20 ms frames.**
- The **wake word is a regular expression on the transcript** (`WAKE`, `hub.py:28`: an optional hey / ok / okay / salut
  / dis, then raoul / raul / rahul / raoule / raould / raoult). An utterance without it is dropped (`hub.py:1012-1014`)
  unless it comes within 8 s after an answer (`FOLLOW_UP`, `hub.py:32, 679, 991`). Under 0.5 s of audio is ignored
  (`hub.py:999`). Two claps make him wave (`hub.py:949-971`).
- **Half duplex**: the microphone is ignored while muted, while a permission is asked, while he talks, and until
  `mute_until` (0.35 s after an answer, 0.25 s after a chime) (`hub.py:941-945, 644-649, 675`).
- What is heard **with** the wake word is printed to the hub's journal as `heard -> <session>: <text>`
  (`hub.py:1026`).
- Speech to text (`Voice`, `hub.py:300-345`): Parakeet TDT 0.6B v3 through `onnx_asr` (about 2.7 GB, README 20), else
  faster-whisper `base` int8; a second hub borrows the first one's model through `POST /transcribe`. Speech: Piper
  `en_US-ryan-medium` and `fr_FR-upmc-medium` (speaker pierre), slowed by a pitch factor then resampled to 16 kHz
  (`hub.py:318-353`).

### 0.4 Button gestures (hub side)

`hub.py:862-933`, README 61-70: **hold 0.35 s** = talk without the wake word (audio from the press to the release);
1 press = stop talking; 2 = next session; 3 = mute / unmute; any press **during the photo countdown refuses the
photo**; while a permission is asked: 2 presses = yes, hold 1.2 s = no; while a choice is asked: 1 = next option,
2 = pick, hold = free spoken answer.

### 0.5 The photo flow

`Hub.see()` (`hub.py:683-729`): face `look` "Smile!" / "BOOT to refuse", the `count` tune (three beeps, about 1.1 s,
`sounds.py:33`), refused if the button was pressed meanwhile; then `S`, **waits up to 25 s** for `I`, checks the JPEG
signature, turns it by `RAOUL_ROTATE` (default **270**, the ESP32 camera's mounting, `hub.py:27, 705-709`), saves
`hub/shots/YYYYmmdd-HHMMSS.jpg` (`710-713`), sends the `G` preview, shows `photo` for 6 s. Consent beyond the
countdown exists only for PC sessions, through the Claude Code permission prompt with `approve.on`
(`hub.py:582-616`); the brain has `see` in its allowed tools (`brain.py:61`), so for the brain **the countdown and the
refusal press are the consent**.

### 0.6 The Wi-Fi link (what "reuse the handshake" would mean)

`wifilink.py`, `firmware/src/link.h`: the **board listens** on TCP 8766 (mDNS `raoul.local`), the **hub dials** it
(the address in `wifi.json`, then `raoul.local`; `wifilink.py:83-102`). Handshake: `RAOUL1` + 16-byte board nonce;
the hub answers its nonce + HMAC-SHA256(token, "hub" + nonces); the board answers HMAC(token, "board" + ...); then
AES-128-CTR per direction with key = HMAC(token, "h2b"/"b2h", nonces)[:16], counter from 0 (`wifilink.py:14-20,
72-80`; `link.h:98-120`). Fresh nonces stop replays across connections; **nothing authenticates a frame**
(README 45-46): a bit flipped in transit goes through undetected. Silence = a dead link: the hub gives up after about
6 s without bytes (`wifilink.py:36-47`).

### 0.7 What the ESP32 draws (the experience to reproduce)

`firmware/src/ui.h`: a 240x280 screen; the mascot at 150 px, 16 animations of 8 frames (`ui.h:51-52`); a table of 20
states with a colour and a ring style (`ui.h:56-67`): `sleep idle think type read search run web agents ask done oops
listen turn speak look wave party muted photo`; the ring shows the mic level (listen, turn), spins (think, look,
party), counts down (ask) or breathes with the voice (speak, done, wave) (`ui.h:415-433`); in `speak` the mouth frame
follows the level of the sound being played (`ui.h:400-406`); title (24 px, the state's colour), two body lines
(16 px), a grey top line (session or clock), a dots row of sessions; **cards** for home figures (`card_on`, `off`,
`temp`, `power`, `humidity`, `info`: an icon drawn from shapes, a big value, a label; `ui.h:146-207`, the brain's
`[card:ICON|VALUE|LABEL]` tag, `brain.py:30-34, 112-126`); a polaroid with the 200x150 photo and a caption
(`ui.h:278-295`); confetti on `done` and `party`; after 15 s without the hub, `sleep` "Zzz / waiting for the hub /
<address>" (`main.cpp:333-344`).

---

## 1. The app and what the user sees

### 1.1 What it is

A native `cp0_lvgl` app (proposed id `raoul`, title "Raoul") in the apps repository that makes a deck a **third Raoul
board**: its microphone, speaker, camera, screen and a talk key. It does no speech work. **On the wire it behaves like
the ESP32 firmware** (the same frames, section 2.3) inside a new connection that **the deck dials** and that is
authenticated and encrypted with integrity (section 2.7). The hub side is one new module and a third hub instance on
bee (section 2.8). Behind the protocol client sits an `Engine` interface (section 3.7) so a local engine can replace the
hub later.

### 1.2 The flow

| Step | What happens |
|---|---|
| **Start** | Tile "Raoul", fullscreen. Not paired: the Pair page. Paired: "Connecting to <hub>" on the sleeping face, then the hub's own faces |
| **Pair** (MVP) | on bee, `deckctl.py pair <name>` makes a pairing line (host, port, key pin, token; section 2.7). It reaches the deck as a file copied over ssh, or is **pasted** in the Pair page (the launcher clipboard can be filled over ssh: `cyberdeckzero-ctl clipboard set`, APP-CONTRACT section 14). The app tests it and says "Paired with bee" |
| **Ready** | the hub's idle face "Ready / say Raoul, or hold BOOT" (`hub.py:452`); the deck writes its own talk key in place of "BOOT" (a client-side word map, also for "BOOT to refuse" and the French texts of `hub.py:242-263`) |
| **Wake word** | "Raoul, quelle heure est-il ?": the deck sends the speech (section 3.2), the hub hears, face "Sent!" then `think`, the brain answers sentence by sentence (`brain.py:129-171`), the deck plays the `P` stream, face `speak` with subtitle pages timed to the voice (`hub.py:653-680`), the mouth follows the level; then "Your turn / just talk": 8 s to answer without the wake word |
| **Hold to talk** | hold the talk key (or press and hold the face): `B` down; after 0.35 s the face says "Listening / release to send"; release sends. Holding also cuts Raoul short (`hub.py:926-930`) |
| **Stop** | one tap of the talk key or of the face = the hub's single press: stop talking |
| **Mute** | a Mute key/button: the deck **stops capturing at once** (section 5). "Raoul, mute" or a triple press mutes on the hub side; the deck closes its microphone as soon as the `muted` face arrives and reopens it when it goes |
| **Session switch** | double press = the hub's next session; the dots row shows the sessions. On a deck hub instance only "home" exists unless Claude Code sessions are pointed at it (question Q4) |
| **"What do you see?"** | face `look` with the countdown: the deck opens the camera, shows a live preview and a **Refuse** control; Refuse (talk key, R, or the button) = a press during the countdown = the hub refuses. Otherwise, on `S`, one frame is taken and sent; the deck shows its own JPEG as the polaroid. With the setting "Ask every time" the deck shows Allow / Refuse and takes the picture only on Allow (the hub waits 25 s for `I`) |
| **Offline** | hub unreachable: `sleep` "Zzz / waiting for the hub / <host>" (as `main.cpp:333-344`), **microphone closed**, retries (section 2.6), a Retry button; Settings work offline |
| **Settings** | gear in the header (section 3.6) |
| **Leave** | Esc at the root quits (launcher rule); hidden by Super or the switcher: microphone, camera and link closed (section 3.8) |

### 1.3 The screen at each size (facts and a starting point for the canvas, **not decisions**)

The ESP32 layout is portrait 240x280 with the mascot at 150 px (54 % of the width), title, two body lines, top line,
dots. The layout and look are the owner's to approve on a canvas before any UI work (the VHS flow: canvas first). What
each size offers:

| Size | Where | Room | A starting point to draw |
|---|---|---|---|
| 320x170 | the launcher's compat window; the M5Stack 320x170 is not a target of `main` (small-screen fork notes) | a fullscreen app never gets it on today's boards | not supported (question Q14) |
| 480x320 | Pi 3A+ with the 3.5" SPI panel | header 40 px leaves 480x280 | landscape split: face about 200 px left, text column right |
| 320x480 | zero8 in PDA mode (`X-Portrait`) | the closest to the ESP32's 240x280 | the ESP32 stack, scaled |
| 640x480 | the deck (reference, 11.3 px/mm) | 640x440 under the header | stacked (face about 240-260 px) or split; both fit |
| 800x480 | Pi 3A+ 4.3" DSI, seveninch, RPI52 | 800x440 | split: face about 300 px, subtitles column |
| 720x720 | HackBerry (square class, VHS rule k = min(w,h)/720) | 720x680 | stacked, ESP32-like |
| 1280x720 / 1280x800 | harness size / FZ-M1 tablet | wide | split, face about 400 px |

The hub limits the text it sends (title 18, body 2 x 26, top 22 characters) whatever the size; a bigger screen shows
the same words bigger. Longer subtitles need a hub change (section 7, later items).

### 1.4 Keys and touch (proposal)

| Input | Meaning | Becomes |
|---|---|---|
| talk key held (Space proposed) / finger held on the face | hold to talk | `B` 1 ... `B` 0 |
| talk key tapped once / tap on the face | stop talking | one press |
| double tap | next session | two presses |
| R or the Refuse button during the countdown | refuse the photo | one press (+ no capture on the deck) |
| M or the Mute button | deck mute | local, nothing sent (section 3.2) |
| Esc | leave the app (launcher rule) | - |
| Volume keys | the launcher's (APP-CONTRACT section 14: an app must not act on them) | - |

---

## 2. The deck-to-hub protocol

### 2.1 Options

| | A. Reuse as is: deck listens on 8766, hub dials (`RAOUL1`) | **B. Deck dials a new hub endpoint: TLS + WebSocket, one message = one existing frame** | C. Deck dials raw TLS, same frames as a byte stream | D. Deck dials plain TCP, `RAOUL1` reversed + an AEAD per frame |
|---|---|---|---|---|
| Hub change | a deck config file and mDNS name in `wifilink.py` (it only knows ESP32 and Core2 names, `wifilink.py:10, 89`) | new `deckhub.py`, 2 lines in `Board._open`, service files | as B without the WebSocket layer | new module with its own crypto |
| bee's network | nothing (WSL dials out already) | **one inbound port to WSL** (owner, section 2.8) | same | same |
| Deck exposure | a **listening port** on a portable device, on every Wi-Fi it joins | none: client only | none | none |
| Finding the peer | the hub must find the deck (changing DHCP address; mDNS from WSL2 unproven) | the deck dials the address it was paired with | same | same |
| Integrity | **none** (as today) | TLS 1.3 AEAD on every record | same | own AEAD (ChaCha20-Poly1305 is in the hub's `cryptography`) |
| Deck code | AES-CTR + HMAC through libcrypto | **libcurl WebSocket, as Home Assistant 0.3.1 does on arm64 and amd64** (`apps/home-assistant/src/core/curl_api.hpp:4-10`), plus `CURLOPT_PINNEDPUBLICKEY` | libcurl connect-only + `curl_easy_send/recv` over TLS: not used in the repo yet (to verify) | vendored or dlopened crypto, own protocol |
| Test double | firmware-like stand-in (`test_wifi.py`) | a stdlib Python fake, as `apps/home-assistant/tests/fake_ha/fake_ha.py` (stdlib only, hand-written WebSocket) | stdlib Python fake | stdlib + `cryptography` |
| Token on the wire | never (HMAC proofs) | in the upgrade request, **only after the pinned TLS handshake** | in the first frame after TLS | never (proofs) |

**Recommendation: B.** It is the only option with integrity that uses no new crypto code on either side, it exposes
nothing on the deck, it works when the deck changes address or network, and both ends reuse code that already runs
here (libcurl WebSocket in Home Assistant; a stdlib WebSocket in `fake_ha.py`; Python `ssl` and `cryptography` in the
hub's venv, `wifilink.py:7`). Keeping the **frames unchanged inside** the WebSocket messages means the hub's `Board`
parser, faces, audio, photo and gesture code run unchanged for the deck. Its one cost is the inbound port on bee.

### 2.2 The endpoint

- `wss://<hub>:<port>/raoul/v1`; port proposal **8769** (8765 and 8767 are hub HTTP ports, 8766 the board link; 8768 for
  the third hub's own HTTP API). Check `ss -ltn` on bee first.
- Upgrade request headers: `Authorization: Bearer <token>`, `X-Raoul-Deck: <device name>`, `X-Raoul-Proto: 1`.
  Answers: `101`, `401` (unknown or forgotten token), `426` (protocol version), `429` (too many failures).
- After `101`: **binary** messages, each **exactly one frame** `A5 5A kind len payload`. WebSocket pings are answered
  but not needed: the hub's `?` every 5 s and the deck's frames carry liveness.

### 2.3 Messages

**Deck to hub**

| Kind | Payload | When | Notes |
|---|---|---|---|
| `H` | `raoul-deck 1 up=<s> app=<version> cam=<0\|1> in=<device> out=<device>` | after the upgrade, as answer to every `?`, and every 2 s while no audio flows (heartbeat) | ` up=` = seconds since the app started: a fresh start makes the hub resend `V` (`hub.py:194-202`). The hub reads nothing else today; the rest is for its log |
| `A` | 640 bytes, 20 ms, 16 kHz s16le mono | while the capture gate is open (section 3.2) | **must be 320 samples**: the hub's timers count chunks |
| `B` | `1` / `0` | talk key, face hold, Refuse | ordered with the `A` frames on the same connection |
| `I` | JPEG, under 4,000,000 bytes; **empty** = no camera, camera busy, or refused on the deck | answer to `S` | the hub then says "the camera returned no picture" (`hub.py:701-702`) |
| `X` | - | never | `/screen` on the deck hub times out (a test tool only) |

**Hub to deck**

| Kind | The deck does |
|---|---|
| `?` | answers `H` |
| `F` | parses the six fields (tolerates a cut UTF-8 tail and missing fields), shows the state, text, top line, countdown ring, dots; `card_*` states as cards (MVP: value and label as text, section 7); `look` starts the photo overlay; `muted` closes the microphone |
| `L` | shows the colour as the on-screen "LED" (the strip indicator and the ring follow it) |
| `P` | queues the PCM for playback (jitter buffer, section 3.2) |
| `Q` | drops all queued and buffered sound at once |
| `S` | takes one picture (section 3.3) unless refused locally; answers `I` |
| `G` | ignored: the deck shows its own JPEG (higher quality than the 200x150 RGB565 preview) |
| `V` | keeps the language for its own words; brightness is **ignored** (the launcher owns the backlight) |
| `X`, `K`, `W` | ignored |
| `U` | answers `H` `update refused` (the firmware's own answer to a refused update, `main.cpp:268`) |
| anything else | ignored (forward compatible) |

Later kinds that need a hub change (section 7): a list of choices for `ask`, the full sentence for long subtitles, a
mute state, a typed question, a reason byte with an empty `I`.

### 2.4 Audio format and budget

- **PCM, 16 kHz, signed 16-bit little-endian, mono, both ways** - the hub's own format end to end (STT input, Piper
  output resampled to 16 kHz, chimes in `sounds.py`). Up: 20 ms frames. Down: 64 ms pieces, at most 0.3 s ahead.
- Budget: 256 kbit/s payload each way while sound flows; with frame, WebSocket, TLS and TCP/IP headers at 50 messages
  per second about 0.3 Mbit/s up. The Pi Zero 2 W's 2.4 GHz Wi-Fi carries that with a large margin; with the capture
  gate (section 3.2) nothing flows in silence.
- **Opus is not worth it on the home network**: it would need a decoder and encoder on the hub (a hub change), an
  encoder on the deck (Cassette measured Opus at 7-10 % of a Zero 2 W core for mono speech; memory note), 20 ms of
  extra delay, and the STT would get decoded rather than original audio. Keep it as a later option for use over the
  Internet.

### 2.5 Image format

- Baseline JPEG, self-contained: an MJPEG frame of a UVC camera is used as it is when it carries its Huffman tables
  (the FineCam's do), else the standard tables are inserted (VHS has this: `apps/vhs/src/core/jpeg/dht.cpp`). A
  YUYV-only camera is encoded with TurboJPEG.
- `S 0`: the MJPEG mode nearest to **1 MP** (1280x720 or 1024x768), about 100-300 KB: the ESP32 sends 800x600, and a
  spoken description needs no more. `S 1`: the camera's largest mode (8 MP on the tablet's back camera), **capped under
  4,000,000 bytes** (the hub's frame limit, `hub.py:174`) by re-encoding when needed.
- Upright: the deck instance runs with `RAOUL_ROTATE=0` (section 2.8). At 1 MP over Wi-Fi the upload is well under a
  second.

### 2.6 Latency budget (estimates; P0 measures them)

| Step | ESP32 today | Deck, USB mic and speaker | Deck, Bluetooth headset |
|---|---|---|---|
| capture and framing | 20 ms | 20-40 ms (ALSA period) | plus the SCO link (not measured) |
| uplink | Wi-Fi | Wi-Fi + TLS (negligible) | same |
| end of speech | 0.6 s of quiet (hub) | same | same |
| speech to text | Parakeet on bee, draft started at 0.2 s of quiet | same | same |
| brain, first sentence | `claude -p`, sonnet, effort low (`brain.py:20, 75-82`); a web search adds seconds | same | same |
| speech synthesis | Piper per sentence on bee | same | same |
| playback | ESP32 ring + I2S DMA (6 x 320 samples = 120 ms, `main.cpp:141-142`) | jitter buffer about 120 ms + device buffer 40-60 ms | jitter buffer + A2DP (about 0.2 s from a USB mic to an A2DP speaker, Cassette B33) or call mode (about 0.25 s felt round trip on the Evolve 65, B33) |
| **added by the deck** | - | **about 0.15-0.3 s** | **about 0.3-0.5 s** |

The brain dominates; the deck's share is small. Press-to-face latency (talk key to "Listening") is the hub's 0.35 s
hold rule plus one round trip.

### 2.7 Reconnection and liveness

- The deck dials after start, after a failure (1, 2, 4, 8, 16, 30 s, then every 30 s, with jitter), at once when
  `status.state` says Wi-Fi came back, and on `show` after being hidden.
- Dead link: the deck drops it after 12 s with no frame from the hub (it sends `?` every 5 s); the hub drops it after
  8 s with nothing from the deck (heartbeats every 2 s keep a gated deck alive).
- **Newest wins**: a new authenticated connection for the same deck replaces the old one at once (the old link's
  `read()` raises; the firmware swaps in a freshly authenticated hub the same way, `link.h:163-179`). A second paired
  deck connecting takes Raoul over and the first one shows "Raoul moved to <name>" (question Q5).
- On reconnect the hub repaints at once (`hub.py:1041-1042` clears `last_face`), so the face is current within 0.5 s.
- While not connected the deck **captures nothing** and plays nothing.

### 2.8 Security

**Threat model.** The owner's home network, with guests possible on the same Wi-Fi; a portable deck that joins other
networks; bee reachable on the LAN. Assets: the microphone, the camera, the brain (it can act on Home Assistant), the
token.

**Pairing (MVP): a pairing line, no pairing window.**

1. On bee: `deckctl.py pair <name>` makes a 32-byte random token, stores **only its SHA-256** in `decks.json` (mode
   0600), and prints one line, format proposal:
   `raoul1 host=bee.local port=8769 pin=sha256//<base64 SPKI hash> token=<64 hex> name=<name>`.
2. The line reaches the deck by `scp` into `~/.config/raoul/hub.json` (the owner's usual way: the Core2's Wi-Fi setup
   also copies its pairing to bee, README 27) or by Paste in the Pair page.
3. The deck writes `~/.config/raoul/hub.json` atomically with mode **0600** (as VHS's `network-cameras.json`,
   `net/net_store.hpp:4-8`, and Home Assistant's `credentials.json`), and never logs it.

Why not a short code typed on the deck: without a PAKE, a man in the middle who sees one proof made from a 6-digit code
finds the code offline in about a second and completes the pairing himself during the window. The safe variants are a
long code (16 or more characters), a QR code read by the deck's camera, or a PAKE (CPace, SPAKE2): all later options
(question Q2). The VHS network camera's pairing sends its token in clear HTTP during a 60 s window opened by a button
(`apps/vhs/src/core/net/pairing.hpp:4-19`); that was accepted for a camera on the LAN; the brain and the microphone
deserve more.

**Every connection.** libcurl checks the hub's public key against the pin **during the TLS handshake**, before any
HTTP header leaves (per libcurl's documentation the pin is checked independently of `CURLOPT_SSL_VERIFYPEER`; the P0
spike confirms it). A wrong key: the connection is closed, **the token is never sent**, the deck shows "The hub's
identity changed: pair again". The hub compares the SHA-256 of the presented token with `decks.json` in constant time,
limits failures (one per second per address), logs the deck name and address only.

**Integrity: TLS 1.3 rather than an HMAC per frame.** Every TLS record is authenticated (AEAD): a changed, removed,
replayed or reordered byte ends the connection. Adding an HMAC per frame to the existing scheme would mean new crypto
code on both ends; TLS comes from OpenSSL on both (Python `ssl` on bee, libcurl's OpenSSL on the deck). The cost is
negligible at 0.3 Mbit/s even on the Pi Zero 2 W, whose cores have no AES instructions.

**The hub's key.** `deckhub.py` makes an EC key and a self-signed certificate on its first start with `cryptography`
(already in the venv), mode 0600. The pin is of the **public key**, so a renewed certificate with the same key keeps
the decks paired; a new key means pairing again.

**Revocation.** `deckctl.py forget <name>` removes the hash and closes that deck's live connection. The deck's Forget
deletes `hub.json`.

**The ESP32 link** keeps its missing integrity; it is outside this app. Closing it would mean AES-GCM or AES-CCM in the
firmware's mbedtls and the hub's `cryptography`: a Raoul project item.

### 2.9 The hub change (one module, two lines, two service files)

| Piece | What | Size |
|---|---|---|
| `hub/deckhub.py` (new) | TLS listener on `0.0.0.0:$RAOUL_DECK_PORT`; each connection authenticated on its own short-lived thread with timeouts (TLS 5 s, upgrade 5 s), so a stranger never stalls the hub (the firmware's `acceptTask` does the same, `link.h:64-122`); stdlib WebSocket server (the handshake and framing of `fake_ha.py`, same author, MIT); token check against `decks.json`; `DeckLink` with `read()` (returns the frames' bytes; raises after 8 s of nothing or when replaced), `write()` (one frame = one binary message), `close()`, `name`; newest wins; 4 MB message cap; `accept(timeout)` returns the next authenticated link or `None` | about 250-350 lines |
| `hub/hub.py` | `import deckhub` and, first in `Board._open()` (`hub.py:112-117`): `if os.environ.get("RAOUL_BOARD") == "deck": return deckhub.accept(2)` | 2 lines |
| `hub/deckctl.py` (new) | `pair <name>`, `forget <name>`, `list`; separate from `hubctl.py`, which posts to the fixed port 8765 (`hubctl.py:7-11`) | about 80 lines |
| `deploy/raoul3-hub.service`, `raoul3-brain.service` (new) | copies of the `raoul2-*` units with `RAOUL_BOARD=deck RAOUL_PORT=8768 RAOUL_DECK_PORT=8769 RAOUL_STT=http://127.0.0.1:8765 RAOUL_ROTATE=0 RAOUL_LINK=deck` (and `RAOUL_NOTES` as the others) | 2 files |
| `hub/hubctl.py` | `UNITS` (`hubctl.py:24`) gains `raoul3-hub raoul3-brain`, so **Raoul** / **Raoul off** start and stop it | 1 line |
| `hub/test_deck.py` (new) | `deckhub` against a stand-in deck (like `test_wifi.py`), and the real `Hub` with `test_logic.py`'s `FakeVoice` over a `DeckLink` | about 150 lines |

Nothing else in `hub.py` needs to change: with `RAOUL_BOARD=deck`, `CORE2` stays false, so the camera path is on; the
faces, audio, gestures and photo flow run as for the ESP32. Left as they are on purpose: the word "BOOT" (the deck
replaces it), `/screen` (no `X` answer), button approvals (PC sessions use the first hub), `RAOUL_MIRROR` (one URL,
`hub.py:526`; showing the PC sessions' activity on the deck is a later item).

Costs and prerequisites on bee:

- A third hub process (Piper voices loaded once more; STT **borrowed**, so Parakeet's 2.7 GB is not duplicated) and a
  third `claude -p` brain sharing `memory.md` and Home Assistant with the others (as `raoul2`). bee has 9 GB of RAM plus
  8 GB of swap.
- **An inbound port to WSL on bee.** bee is Ubuntu in WSL2; per the bee notes the SSH port reaches it through a Hyper-V
  firewall rule (the troubleshooting table of the owner's notes). Port 8769 needs the same kind of rule, set by the
  owner in an administrator PowerShell on bee. To verify before the hub work.
- `C:\CLAUDE\RAOUL` is **not under version control** and is being edited by another session: snapshot it (`git init`
  or a copy) before the hub change (question Q17).

### 2.10 Mocking the hub

- `apps/raoul/tests/mock_hub/mock_hub.py`: standard library only (as `fake_ha.py`): TLS with a certificate generated per
  run in a temporary folder by the `openssl` command (present in WSL; no key committed), the WebSocket upgrade with the
  token check, the frame codec, a line script of what to send (`face`, `led`, `say <seconds> <tone Hz>`, `stop`,
  `snap 0|1`, `ping`, `drop`, `silent 15`, `refuse-token`, `wrong-key`), and a record of what came back (counts, gaps,
  `B` order, `I` sizes) for the test to assert.
- The real hub without models: `test_deck.py` on the Raoul side runs `Hub(board, FakeVoice())` over `deckhub`; pointing
  the app's integration test at it proves the two sides agree (run by hand, it crosses two repositories).

---

## 3. App architecture

### 3.1 Layout (core LVGL-free, as VHS)

```
apps/raoul/
  app.json, build.sh, icon.png, README.md, docs/ (CHANGELOG, SETTINGS, USER-GUIDE, decisions)
  root/usr/share/APPLaunch/...   .desktop, binary, mascot-<size>.bin
  tools/make_mascot.py           (from Raoul's firmware/assets, section 3.5)
  src/main.cpp
  src/core/                      (no LVGL; every module unit-tested)
    proto/   frame (codec, resync, 4 MB cap), face (F parse, H build), words (BOOT -> talk key)
    link/    curl_ws (dlopen libcurl, Home Assistant's pattern), hub_link (thread, pin, token, backoff,
             heartbeat), pairing (hub.json 0600, the pairing line)
    engine/  engine.hpp, hub_engine (frames <-> events), fake_engine (demo and scenes)
    audio/   copied: alsa/ (alsa_api, card, open_policy, audio_capture), pulse/ (pulse_api, bt_input,
             bt_output, pulse_probe, pulse_stream), playback/ (sink, pulse_sink);
             own: resample, framer (20 ms), gate (speech gate + echo gate), jitter, devices (chooser model)
    camera/  copied: camera discovery, v4l2_api, identity; own: snap (one-shot); jpeg/ (turbojpeg, dht)
    launcher/ copied: launcher_link, launcher_facts
    app/     controller (state machine, gating rules, key map), settings
  src/ui/    face view (mascot, ring, mouth), subtitles, card view, photo overlay, header indicator,
             pages: main, settings, pair, choosers
  tests/     unit suites, scenes/, mock_hub/, BOARD-TESTS.md
```

Copies follow VHS's rule (a header line "Copied from ... ; changes marked"). **No FFmpeg**: VHS's `AudioPlayer`
maps FFmpeg (+22 MB, `apps/vhs/src/core/play/audio_player.hpp:22-26`); only the FFmpeg-free capture and sink layers are
taken.

### 3.2 Audio engine

**Devices.** The input chooser model is VHS's Sound input (`apps/vhs/src/core/audio/sound_input.hpp:4-14, 82-99`):
Automatic (the camera's microphone found by USB ancestry, `mic_match.hpp:4-10`, else the first capture card), each ALSA
card by its descriptor `name|by-id|vid:pid` (never its index), each Bluetooth headset `bt:<MAC>`, No microphone. The
output chooser: Default output, each card, each Bluetooth output (`play/pulse/bt_output.hpp`).

**ALSA or the sound server.** ALSA `hw:` first, the server's `default` device when the card is busy
(`audio/alsa/open_policy.hpp:7-12`); a Bluetooth device and a server sink through libpulse (PipeWire or PulseAudio),
on the exact node with `DONT_MOVE`, never "default" (`bt_capture.hpp:4-10`, `pulse_sink.hpp:9-24`; APP-CONTRACT
section 5b, the paragraph after the `bt_audio_dev` rules). The Lite boards (deck, zero8, Pi 3A+) have no sound server
and seveninch is ALSA only (Cassette notes; VHS BOARD-TESTS board table): ALSA there.

**Rates.** Ask for 16000 when the device offers it (the Jabra Evolve 65 offers only 16 kHz; the FineCam's microphone is
16 kHz stereo; Bluetooth mSBC is 16 kHz), else 48000 and decimate by 3 in the app (a low-pass FIR of about 48-64 taps
before keeping one sample in three); a 44.1 kHz-only card opened as `plughw:` at 48000 (ALSA converts), then the same.
Stereo: the mean of both channels. Output: 16 kHz mono given to the server, or to `plughw:` at 16000, which resample;
mono duplicated for a stereo-only device (the Player's rule, `play/playback/sink.hpp`).

**Framing and gain.** Exactly 320 samples per `A` frame. The hub's gate opens above RMS `max(350, 3 x floor)` with the
floor capped at 2000 (`hub.py:948, 974`): about -39 dBFS at the quietest, tuned on the ESP32's microphone. Microphones
differ a lot: the Cassette work measured a cheap USB headset's noise floor at -45 dBFS on the HackBerry but -17 dBFS on
the deck (the board's USB power), and the Jabra Evolve 65 at -80 dBFS on the deck (Cassette notes, 2026-11-09). A noisy
microphone keeps the hub recording, a quiet one never opens its gate. Hence a **Mic level** setting (software gain,
Cassette's SOFT gain idea) with a meter that marks the hub's threshold, and P0a measures the floor of the microphones
actually used; the card's own controls are left as found (Cassette D18 as revised).

**Capture gate (wake-word mode).** The deck sends only what may be speech: an energy gate **looser than the hub's**
(open on RMS above twice its own running floor and above 250 for 60 ms), 500 ms of pre-roll, closed after 1.0 s below,
and at least 700 ms of tail so the hub sees its 0.6 s end (`hub.py:989`). While closed: `H` heartbeats only. The gate
never decides what the user meant: the hub still applies its own gate and the wake word. Claps pass (they are loud).

**Echo gate.** The hub's half duplex is timed for the ESP32 (its stream runs to length + 0.25 s, then 0.35 s of
`mute_until`, `hub.py:625, 675`). The deck's own output latency (jitter buffer, device buffer, A2DP) is not in that
timing, so the end of an answer could leak into the follow-up window, where no wake word is needed. **The deck drops
microphone frames itself while its output is audible and for 300 ms after the heard position reaches the end** (the
sink's delay, as Vinyl's clock reads it). Chimes come as `P` too and are covered.

**Barge-in.** By key only: holding the talk key stops Raoul (`hub.py:926-930`). Voice barge-in needs echo cancellation
on the deck (speexdsp or WebRTC AEC) **and** a hub change (the hub ignores the microphone while talking): later. A USB
speakerphone with its own echo cancellation would make it practical.

**Hold to talk.** In "Hold to talk only" mode nothing leaves until the key is held; capture stays open and frames are
**discarded on the deck**, so the first syllable is not lost to the device's open time (a headset switching from music
to call mode needs about 0.65 s, Cassette notes). `B 1` goes before the first frame, `B 0` after 200 ms of tail.

**Playback.** A jitter buffer that starts at about 120 ms (the hub sends at most 0.3 s ahead; Wi-Fi jitters), filled
with silence on an underrun, emptied at once on `Q` (and the sink's `drop()`). The level of the played samples (0..7
per 20 ms, the firmware's `loudness()`, `main.cpp:66-72`) drives the mouth.

**Volume.** The hub's "louder / quieter" scale the PCM up to 1.0 only (`hub.py:621, 815-834`): the real loudness is
the system volume. The launcher's volume keys work in the app (APP-CONTRACT section 14); an in-app stepper would use
`volume set` where `board.state` `requests` lists `volume`, as Vinyl and VHS do (`launcher_link.hpp:10-17`).

### 3.3 Camera path

Discovery by capability (VHS `camera/camera.hpp:7-12`: a V4L2 capture node with streaming, MJPG or YUYV, the
`/dev/v4l/by-id` links first, the Pi's codec and ISP nodes never). **One shot, no streaming**: open, pick the mode
(section 2.5), `REQBUFS` 3 buffers, `STREAMON`, drop frames until the exposure settles (the ESP32 drops 12,
`main.cpp:194-201`; VHS has its own settle and autofocus waits, `capture.hpp`), keep one, `STREAMOFF`, close. The
optional live preview during the countdown decodes at 1/4 scale with TurboJPEG (the VHS spike measured 0.3-0.6 of a
core for a live view on the Zero 2 W: acceptable for a few seconds). Busy (`EBUSY`, VHS holding the camera in the
background): empty `I` and the notice "Camera in use by another app". No camera: empty `I`, and Settings says so.

### 3.4 Bluetooth headsets (facts from the Cassette work and APP-CONTRACT 5b/5c)

| Fact | Consequence |
|---|---|
| A headset's microphone exists only in the call profile (HFP/HSP): mono, 16 kHz mSBC or 8 kHz CVSD; A2DP is playback only (stereo 44.1/48 kHz) | Raoul speaks at 16 kHz mono anyway: a headset used as microphone **and** speaker loses nothing in call mode. Keep it in call mode for the whole session; no switch per utterance |
| Switching music to call takes about 0.65 s, back about 1.9 s (HackBerry, PipeWire) | never switch on the talk key |
| One A2DP device at a time on some boards | a speaker plus a headset may refuse |
| A Bluetooth source can deliver digital silence, or be moved by the server, with no error | open the exact node (`bluez_input.<MAC>...`), `DONT_MOVE`, check the running stream's source (`bt_input.hpp:11-21`) |
| No sound server = no Bluetooth audio (`board.state` `bt_audio=none`) | say "Bluetooth audio is not set up on this board"; deck, zero8, Pi 3A+ and seveninch today |
| A headset microphone kept open in wake-word mode holds the SCO link | headset battery; "Hold to talk only" is kinder to it |

### 3.5 The face

| Option | For | Against |
|---|---|---|
| **a. Pre-rendered frames from Raoul's own generator** at a few sizes | identical to the ESP32 Raoul; `make_mascot.py` draws at 600 px and shrinks to `OUT` (`firmware/assets/make_mascot.py:14-16`), so any size is one parameter; cheap to draw; the speak frames are mouth widths 0..7 (`make_mascot.py:4-5`) | package grows a few MB (the 150 px set is 2.0 MB RLE); one animation decoded at a time (8 frames of 320 px in ARGB8888 = 3.3 MB) |
| b. Drawn live with LVGL (arcs, ellipses) | any size, tiny package | about 300 lines of PIL drawing (`critter.py`) to redo in C++ and match by eye: a different-looking Raoul is likely |
| c. One image plus LVGL transforms | cheapest | eyes and mouth do not animate by scaling |

**Recommendation: a**, RLE as `mascot.bin`, a set per size class, the ring as an LVGL arc, the cards' icons redrawn
with LVGL shapes as `ui.h:171-207` does.

**Provenance and licence.** `firmware/assets/critter.py` is Plant-a-seed's T-Display mascot generator: its header and
body match `C:\CLAUDE\dongle\firmware-tdisplay\assets\make_mascot.py` (compared). Plant-a-seed is OSRdesign's, licensed
**MIT with the Commons Clause** (`dongle/README.md:301-308`, `dongle/LICENSE` "License: MIT / Licensor: OSRdesign").
Raoul's own animations (speak, listen, look, wave, the headphones) are in `make_mascot.py` in the Raoul folder, which has
no licence file. The apps repository publishes apps as MIT (`apps/vhs/app.json` `"license": "MIT"`). The author can
license the art for this app as MIT; otherwise the app's `copyright` file must carry the Commons Clause for the assets.
Question Q7.

### 3.6 Settings (rows proposed; the page design is the canvas's)

Hub (status "Connected to bee" or the reason; Pair / Paste a pairing line; Forget) - Listening (Wake word "Raoul" /
Hold to talk only) - Talk key - Microphone (chooser) - Mic level (stepper and meter) - Speaker (chooser) - Volume
(system) - Camera (chooser, None) - Photos (Countdown and refuse / Ask every time / Camera off) - About and privacy
(what is sent, where it is kept). Every row tagged with the toolkit's row affordance (chevron, grey info, action dot).
The Pair page has one text field (the launcher's on-screen keyboard only when no keyboard is connected), Paste, Test.

### 3.7 The engine seam

The controller and the UI see only this interface; the hub is one implementation, a scripted fake (scenes, demo)
another, a local engine a third.

```cpp
// Called on the engine's thread; the controller posts to the LVGL thread (lv_async_call).
struct EngineEvents {
    virtual void on_link(LinkState s, const std::string &why) = 0;   // connecting, ready, offline, refused, wrong_key
    virtual void on_face(const Face &f) = 0;          // state, title, body, top, countdown_s, dots (+ card fields)
    virtual void on_led(uint8_t r, uint8_t g, uint8_t b) = 0;
    virtual void on_say(const int16_t *pcm, size_t n) = 0;   // 16 kHz mono, any piece size
    virtual void on_say_stop() = 0;
    virtual void on_photo_request(bool full) = 0;     // answer with Engine::photo()
    virtual void on_settings(bool french) = 0;
    virtual ~EngineEvents() = default;
};

class Engine {
public:
    virtual bool start(EngineEvents &ev) = 0;
    virtual void stop() = 0;
    virtual void push_audio(const int16_t *pcm, size_t n) = 0;  // exactly 320 samples (20 ms)
    virtual void button(bool down) = 0;                         // the raw talk key
    virtual void photo(std::vector<uint8_t> jpeg) = 0;          // empty = none or refused
    virtual void heartbeat(const DeckStatus &s) = 0;            // devices, camera present
    virtual ~Engine() = default;
};
```

Event-level names (`on_face`, `on_say`, `on_photo_request`) keep a local engine free of the frame format; `HubEngine`
is the only class that knows frames. A later `on_text(transcript)` or `on_choices(options)` is added when an engine can
produce them.

### 3.8 Threads and lifecycle

LVGL thread (UI only) - link thread (libcurl WebSocket, reconnects) - capture thread (read, resample, gate, frame) -
playback thread (jitter buffer, sink) - a camera worker (one shot) - a launcher worker (`launcher.sock`, never on the
LVGL thread, APP-CONTRACT section 14 "Degrade rules"). Proposal: **no `X-Background`** in the MVP (or `freeze`): on
`hide` the microphone, camera and link are closed (a frozen app's link would be dropped by the hub after 8 s anyway;
APP-CONTRACT section 13, "Frozen means stopped"); on `show` it reconnects. Listening in the background needs a visible
indicator the launcher draws (section 5) and is a later item.

---

## 4. Resources and platforms

### 4.1 The thin client (estimates to measure in P0)

- Memory: LVGL app base plus libcurl and OpenSSL mapped (a few MB), one face animation (1.5-3.3 MB), audio rings
  (under 1 MB), camera buffers during a shot only: **about 15-25 MB VmRSS**, inside the guidelines' 25 MB
  (`docs/APP-GUIDELINES.md:597`).
- CPU on a Zero 2 W core: capture and gate a few percent (Cassette's capture measured 0.1-0.4 %), TLS under 1 %, the
  face animation (a 240-320 px region every 90-300 ms plus the ring) the largest part: **about 3-10 % in all**.
- Network: about 0.3 Mbit/s each way while sound flows, nothing in silence.

### 4.2 Per deck

| Board | Screen | Sound | Bluetooth audio | Thin client | Notes |
|---|---|---|---|---|---|
| deck (Pi Zero 2 W, 414 MB usable) | 640x480 | ALSA, no server | no | yes | one USB port: a hub for mic, camera and keyboard; 2.4 GHz only |
| zero8 (Pi Zero 2 W) | 320x480 PDA | ALSA | no | yes | touch controller sometimes dead after a reboot (power-cycle) |
| palmpi (Pi 3A+, 512 MB) | 800x480 | ALSA | no | yes | under-voltage with a camera on a weak supply (VHS notes) |
| seveninch (Pi 4B) | 800x480 | ALSA only | no | yes | |
| RPI52 (Pi 5, 4 GB) | 800x480 DSI | PipeWire | yes | yes | the Bluetooth test board with the HackBerry |
| HackBerry (CM5, 4 GB) | 720x720 | PipeWire | yes | yes | square class |
| FZ-M1 tablet (amd64, 3.8 GB) | 1280x800 | PulseAudio | yes | yes | needs the amd64 package; built-in cameras have no microphone, "HDA Intel PCH" capture |

**What breaks on the small boards:** Bluetooth audio (no sound server); USB ports and supply when a camera, a USB
microphone and a keyboard share one Zero port; memory if VHS also runs hidden with its camera open (the launcher closes
frozen apps under 64 MB available, APP-CONTRACT section 13).

**Offline (bee unreachable):** the sleeping face with the hub's address, microphone closed, retries, Settings usable.
No answers at all in the MVP (the clock, "repeat that" and the rest are the hub's local commands, `hub.py:776-811`).

### 4.3 A local engine later (feasibility only, nothing built; figures are rough, from general knowledge)

| Board | Speech to text | Speech | Brain (`claude` CLI) | Verdict |
|---|---|---|---|---|
| Zero 2 W, Pi 3A+ (512 MB) | Whisper tiny at best, slow | Piper low voices, slow | does not fit beside the launcher | thin client only |
| Pi 4B (2-8 GB variants: check the board) | whisper.cpp base (about 0.4 GB in its own table) | Piper medium | fits from 4 GB | possible, answers in seconds |
| Pi 5 4 GB (RPI52), HackBerry CM5 4 GB | whisper.cpp base or small (small about 0.9 GB); Parakeet's 2.7 GB is too much beside the rest | Piper medium, fast | fits | the target the owner named |
| FZ-M1 (Core m5, 3.8 GB, amd64) | base or small | Piper | fits | as Pi 5 |

whisper.cpp model files: tiny 75 MB, base 142 MB, small 466 MB (quantised ones are smaller); Piper voices are tens of MB
each (the two bee uses are "medium"). The `claude` CLI needs the user's login: a browser step on another device, or a
long-lived token from `claude setup-token`, stored like the hub token (0600) - to check against the CLI of that time.

**The cheapest local engine is the hub itself**: `hub.py` and `brain.py` already run on Linux (they do on bee). Run them
as a user service on the Pi 5 or the tablet with `RAOUL_BOARD=deck`, pair the app with `127.0.0.1`: **no app change**
(the engine is still `HubEngine`). A native in-process engine (whisper.cpp, Piper's C++ API) is needed only if the
Python stack is too heavy for the board. The apps guidelines rule out Python for the long-running parts of an app
(`APP-GUIDELINES.md:597`); a separate optional service is a different thing (question Q15).

---

## 5. Privacy and safety

| Topic | ESP32 Raoul today | Deck: recommendation |
|---|---|---|
| Microphone | streams everything all the time while the hub runs; the hub drops what lacks the wake word without saving it (README 77-80) | **Wake-word mode sends only what the speech gate passes** (speech and loud sounds, with pre-roll and tail); "Hold to talk only" sends nothing until the key is held. A true "nothing leaves before 'Raoul'" needs a wake-word model on the deck (later, section 7). Nothing is captured while not connected, muted (deck or hub), hidden, or while the deck's own voice plays |
| Indicator | red LED while recorded or photographed (README 79) | **an indicator in the app's header beside the status strip** while frames leave (and a different look while the microphone is open but nothing is sent), plus the face's red listen ring. The toolkit's `StatusStrip` has no slot for an app glyph (`cp0_ui_widgets.hpp`, class `StatusStrip`): a strip glyph, and a launcher-wide one for background listening, are launcher items (section 7); its public methods are `add`, `refresh`, `canvas`, `active_area` |
| Camera | countdown and a refusal press; standby between photos (README 103) | the same, plus an "Ask every time" setting; the camera is opened only for a photo (and its countdown preview), never streamed otherwise |
| Logs on the deck | - | `[raoul]` lines: link state, devices, errors. **Never** the token, the pairing line, the face texts (they are Raoul's answers), audio or photos (APP-GUIDELINES 600) |
| Pairing secrets | token in `wifi.json` on the hub, on the board in flash | deck: `~/.config/raoul/hub.json`, 0600, atomic, never logged, deleted by Forget; hub: `decks.json` with token **hashes** only, 0600; the hub's TLS key 0600 |
| What the hub keeps | `shots/` photos with no expiry (`hub.py:710-713`); the journal's `heard -> ...` lines with the transcript (`hub.py:1026`), button presses, permission decisions; `memory.md` facts (the brain refuses passwords and anything from the web, `brain.py:36-41, 96-109`) | the same for the deck, with the deck's name in the log. Suggested to the Raoul project: an expiry for `shots/` (for example 30 days) and a sentence in the README that heard requests are in the journal. The brain's `claude -p` sessions may also be kept by Claude Code under `~/.claude/projects/` on bee (to verify) |
| Who can talk to the brain | anyone in earshot of the ESP32 (`brain.py:1-5`: no shell, no file tools) | the same, from wherever the deck is: the deck is portable, so the Mute key and "Hold to talk only" matter more. The brain can act on Home Assistant (`brain.py:62-68`) |
| Foreign networks | - | the deck never listens; it dials only the paired address and checks the pin, so elsewhere it reaches nothing and sends nothing |

---

## 6. Test plan

**Unit (core, no LVGL, plain and sanitizers).** Frame codec (frames split and merged across reads, garbage before
`A5 5A`, the 4 MB cap, a cut UTF-8 tail in `F`, missing fields); face parser and the BOOT word map; key mapper (hold,
tap, double tap to `B` sequences with the hub's 0.35 s and 0.4 s timings); the **gating rules** as a table (connected,
deck mute, hub `muted` face, mode, key held, own voice playing plus 300 ms, hidden); speech gate (pre-roll 500 ms,
tail at least 700 ms, frames of exactly 320 samples); resampler (a 1 kHz tone passes, 10 kHz is attenuated by 40 dB or
more after 48 to 16 kHz); jitter buffer (start threshold, underrun, `Q`); backoff schedule; pairing line parser and the
0600 file; photo pipeline (Huffman tables inserted, size cap re-encode, empty `I` cases); settings store.

**Integration with the mock hub.** Connect and authenticate; bad token (refused state, no retry storm); **wrong key: no
token sent** (the mock records no upgrade request); `?` answered with ` up=`; a face script; `say 3 s` reaches the fake
sink as 3 s at 16 kHz within a tolerance; `Q` empties it; `snap 0` answered by a JPEG from VHS's fake camera; refusal
gives an empty `I`; drop during a `say` and reconnect within the backoff; a silent hub dropped after 12 s; replacement
by a newer connection.

**Audio loopback (board, `raoul --audio-test`, Controller-run).** Plays a tone train on the chosen output, captures it,
prints the round-trip latency and levels, and proves the echo gate: no `A` frame while the deck's own sound is audible.
Run once per output kind (USB speaker, HDMI, Bluetooth on a PipeWire board).

**Headless scenes** (`apps/_common/headless`, its default sizes 640x480, 800x480, 720x720, 1280x720, 1024x600, 480x320,
plus 320x480 and 480x800 with `X-Portrait`), driven by `FakeEngine` through `env RAOUL_DEMO <script>`: every mood (idle,
listen, think, speak with subtitles, ask, muted, sleep/offline, look with countdown and Refuse, photo, card fallback),
Settings and every chooser, the Pair page with the on-screen keyboard (`keyboards 0`, `1`, `osk force`), the error lines
(no microphone, camera busy, hub unreachable, pairing refused, wrong key), `lifecycle` (hide closes the microphone),
`nocontract`, Esc.

**Sanitizer groups.** ASan + UBSan over the core, link and audio suites; TSan over the engine with the link, capture
and playback threads (the hand-over to the LVGL thread, `Q` racing a write, a reconnect during a photo).

**Raoul side (when the hub work happens).** `test_deck.py`: `deckhub` against a stand-in deck (auth, wrong token, newest
wins, liveness, 4 MB cap) and the real `Hub` with `FakeVoice` over a `DeckLink` (a spoken "Raoul, ..." reaches the
brain's inbox; a photo request round-trips).

**deck-verifier** (UI work, owner rule): the changed screens only, on the deck (640x480) and one PipeWire board: pair
from a file, connected face, hold to talk, an answer with subtitles, the photo overlay with Refuse, the offline face,
Settings and the choosers; screenshots.

**Board checks (short, as the quality bar asks; O = owner, C = Controller)**

| # | Check | Who | Board |
|---|---|---|---|
| B1 | Installs, tile, fullscreen; with the hub off the sleeping face and the hub's address; Esc leaves | C | deck |
| B2 | Pairing line copied, "Connected", idle face | C | deck |
| B3 | "Raoul, quelle heure est-il ?" with a USB microphone and speaker: spoken answer, subtitles, mouth moves | O | deck |
| B4 | Hold the talk key, ask without "Raoul", release: answer | O | deck |
| B5 | After an answer, 10 s of silence: Raoul does not answer himself (echo gate) | O | deck |
| B6 | "Raoul, prends une photo": countdown, preview, polaroid; a new file in `shots/` on bee | O + C | deck |
| B7 | The same, Refuse during the countdown: refused, no new file | O + C | deck |
| B8 | Mute: indicator off, nothing in the hub's journal while speaking; unmute works | O + C | deck |
| B9 | Wi-Fi off and on, then the hub restarted: back within 30 s each time | C | deck |
| B10 | A Bluetooth headset as microphone and speaker: B3 and B4 | O | RPI52 or HackBerry |
| B11 | VmRSS and CPU idle and while talking | C | deck |
| B12 | The amd64 package: B2-B4 by touch and keys | O | FZ-M1 |

---

## 7. Tasks, order and the point where the hub work happens

Tiers are savvy's: light (mechanical), medium (standard feature), careful (delicate, many edge cases), heavy (messy or
non-obvious). Sizes in worker-days, estimates.

| ID | Task | Tier | Size | Depends on | Owner needed |
|---|---|---|---|---|---|
| D0 | Answers to the open questions (section 8) | - | - | - | **yes** |
| P0a | Audio probe on deck, seveninch, RPI52: devices, 16 kHz offers, microphone noise floor, output latency by loopback (VHS/Cassette `--list` and probes) | light | 0.5 | - | places mic and speaker |
| P0b | Spike: libcurl WebSocket + `CURLOPT_PINNEDPUBLICKEY` against a stdlib TLS WebSocket server, on the deck; round-trip time, CPU, wrong-pin behaviour (no header sent) | medium | 1 | - | no |
| D1 | Canvas: main face page at the sizes of 1.3, photo overlay, offline face, Settings, Pair page, icon | (Controller design) | 1-2 | D0 | **approves** |
| A1 | Mascot export: `make_mascot.py` with size sets and the RLE layout; licence note in `copyright` | light | 0.5 | Q7 | licence word |
| R1 | Core protocol: frame codec, face parser, word map, `H` builder; unit tests | medium | 1 | - | no |
| R2 | Link: libcurl dlopen WebSocket client (Home Assistant's pattern), pin, token, backoff, heartbeat, newest-wins handling; pairing file; **mock hub** and integration tests | careful | 3 | R1, P0b | no |
| R3 | Audio: copied ALSA/Pulse layers, device choosers, resampler, 20 ms framer, mic gain, speech gate, echo gate, hold-to-talk path, jitter buffer and sink; fake-ALSA tests; `--audio-test` | careful | 4-5 | P0a | no |
| R4 | Camera one-shot: discovery, mode pick, settle, Huffman tables, size cap, busy and absent; fake-camera tests | medium | 2 | - | no |
| R5a | Face page: mascot loader, ring, mouth, subtitles, card fallback, header indicator, all sizes, scenes | careful | 3-4 | D1, A1, R1 | no |
| R5b | Settings, choosers, Pair page, scenes | medium | 2-3 | D1, R3, R4 | no |
| R5c | Photo overlay: countdown, preview, Refuse / Allow, polaroid | medium | 1.5 | D1, R4 | no |
| R6 | Controller and binding: gating rules, key map, lifecycle, `launcher.sock` volume, `FakeEngine` demo, `main.cpp` | careful | 2-3 | R1-R5 | no |
| R7 | Packaging: `app.json` (camera, microphone, network permissions), `.desktop`, README, `copyright`, BOARD-TESTS B1-B12, arm64 and amd64 | light | 1 | R6 | no |
| Q1 | app-design-qa on the scenes; deck-verifier on the deck | (agents) | 1 | R7 | no |
| **H1** | **Raoul: `deckhub.py`, `deckctl.py`, `test_deck.py`** | careful | 2 | R2 (same protocol), **the other session done**, Q17 | no |
| **H2** | **Raoul: the 2 lines in `hub.py`, `hubctl.py` UNITS, `raoul3-*` services, README section; deploy to bee** | light | 0.5 | H1 | deploy word |
| H3 | bee: the inbound rule for port 8769; `deckctl.py pair deck` | - | - | H2 | **yes (admin on bee)** |
| I1 | Integration on the deck against the real hub; B1-B12 | (Controller + owner) | 1 | R7, H3 | **physical tests** |
| PUB | Publish (sources, packages, registry) | light | 0.5 | I1 | **merge word** |

**Order.** D0 and the probes (P0a, P0b) first; R1 and R4 can start at once; R2 after P0b; R3 after P0a; D1 approved
before any R5 work; R5 and R6 after their dependencies; R7, then QA. **Everything up to Q1 runs against the mock hub and
needs no change on bee.** **The hub work (H1, H2) is the only part that touches `C:\CLAUDE\RAOUL`; it starts when the
other session has finished with `hub.py` and the folder is snapshotted (Q17)**, then H3 and I1. H1 can also be written
earlier in a scratch copy and applied at that point, since it is a new file plus two lines.

**MVP cut (one release):** pairing by line; wake word and hold to talk; answers spoken with the face, moods, subtitles
and mouth; Stop, Mute; the photo with countdown, Refuse and the optional Ask every time; cards shown as text; microphone,
speaker and camera choosers including Bluetooth where a sound server exists; the offline face. About 25-30 worker-days
with QA and board time, plus the owner's design and test time.

**Later (each its own step):**

| Item | Needs |
|---|---|
| Cards drawn with icons (on/off, temp, power, humidity, info) | app only |
| `ask` with all choices on screen (tap to pick) | hub: a frame with the option list |
| Session switch to the PC's Claude Code sessions | hub: the deck hub shares or mirrors the first hub's sessions (`RAOUL_MIRROR` takes one URL today) |
| Longer subtitles on large screens | hub: the whole sentence in a frame |
| Background listening with a launcher-drawn microphone glyph | launcher: a strip glyph and a request verb; app: `X-Background=run` |
| On-device wake word ("Raoul" model, e.g. openWakeWord trained for the name) so nothing leaves before it | app + a model; measure on the Zero 2 W |
| Voice barge-in | echo cancellation on the deck + hub change |
| Pairing by QR (the deck's camera) or a PAKE code | app + `deckctl` |
| Local engine (the hub as a local service, or native) | per board probe (section 4.3) |
| Opus for use over the Internet | hub and app |
| Several decks at once | one hub instance per deck, generated service files |

---

## 8. Open questions for the owner (recommendation first)

| # | Question | Recommendation | Alternatives |
|---|---|---|---|
| Q1 | How does the deck reach the hub? | **The deck dials a new endpoint on bee: TLS + WebSocket, the existing frames inside, a per-deck token, the hub's key pinned** (2.1 B) | reuse `RAOUL1` with bee dialling the deck (no bee change, but no integrity, a listening port on the deck, finding the deck's address) |
| Q2 | Pairing in the first version | **A pairing line from `deckctl.py pair`, copied over ssh or pasted** | a long code typed on the deck; a QR code read by the deck's camera (later); a short code (unsafe without a PAKE) |
| Q3 | Default listening mode | **Wake word, with the deck's speech gate and the header indicator**, "Hold to talk only" in Settings | hold to talk by default; stream everything like the ESP32 |
| Q4 | Is the deck its own Raoul (third hub instance, own "home" brain, shared memory and Home Assistant), as the Core2 is? | **Yes** | one Raoul with several boards (a hub refactor: `Board` holds one link) |
| Q5 | Several paired decks | **One active at a time, the newest connection takes over** | one hub instance per deck |
| Q6 | Listening while the app is hidden | **No: microphone, camera and link closed when hidden** | keep listening (needs a launcher microphone glyph first) |
| Q7 | The mascot's licence in an MIT app | **License the critter art (Plant-a-seed) and Raoul's animations as MIT for this app** | keep MIT + Commons Clause for the assets in `copyright`; draw a new face |
| Q8 | Face rendering | **Frames pre-rendered by Raoul's generator, a few sizes** | drawn live with LVGL |
| Q9 | Photo consent default | **Countdown + Refuse, as the ESP32 Raoul**, "Ask every time" as a setting | Ask every time by default |
| Q10 | Name, id and Store category | **"Raoul", id `raoul`**, category Tools | Home or Productivity |
| Q11 | Talk key | **Space held**, plus press-and-hold on the face | another key |
| Q12 | Photos kept on bee with no expiry (`shots/`) | **Add an expiry in the Raoul project (e.g. 30 days)** | keep as is |
| Q13 | The hub's `/screen` for the deck | **Not supported** | the deck answers a 240x280 picture of its screen |
| Q14 | 320x170 | **Not supported** (no fullscreen board has it on `main`) | a face-only layout |
| Q15 | Local engine path | **The same hub as an optional local service on a Pi 5 or the tablet** (no app change) | a native engine in the app |
| Q16 | The inbound port on bee (Windows side, administrator) | **You add the rule when H2 is ready**; I give the exact command after checking how 2222 is set up | - |
| Q17 | `C:\CLAUDE\RAOUL` has no version control and two sessions edit it | **`git init` (or a dated copy) before the hub change**, done by the session that owns Raoul | none |

---

## Appendix A. Sources checked

| File | Lines used |
|---|---|
| `C:\CLAUDE\RAOUL\README.md` | 5-28, 41-46, 48-75, 77-82, 85, 93-103 |
| `RAOUL\hub\hub.py` (snapshot 2026-12-19) | 22-32, 54-63, 66-88, 91-216, 300-353, 356-452, 488-521, 524-538, 582-616, 619-680, 683-729, 732-773, 776-844, 862-1036, 1038-1047, 1050-1138, 1145-1175 |
| `RAOUL\hub\wifilink.py` | 1-102 (all) |
| `RAOUL\hub\mcp_server.py` | 32-61, 70-81, 84-106 |
| `RAOUL\hub\brain.py` | 1-82, 96-126, 129-171 |
| `RAOUL\hub\hubctl.py` | 1-120 (all) |
| `RAOUL\hub\sounds.py` | 1-42 |
| `RAOUL\hub\test_logic.py`, `test_wifi.py` | 1-40, 1-12 |
| `RAOUL\deploy\raoul-hub.service`, `raoul-brain.service`, `raoul2-hub.service`, `raoul2-brain.service` | all |
| `RAOUL\firmware\src\main.cpp`, `link.h`, `ui.h` | all |
| `RAOUL\firmware_core2\src\main.cpp` | the mic and button lines (also 320-sample frames) |
| `RAOUL\firmware\assets\make_mascot.py`, `critter.py`, `platformio.ini` | headers |
| `C:\CLAUDE\dongle\README.md`, `LICENSE`, `firmware-tdisplay\assets\make_mascot.py` | 301-308; licence header; compared with `critter.py` |
| launcher `docs/APP-CONTRACT.md` at `github/main` 013c56fe | sections 5b, 5c, 6, 13, 14 |
| launcher `docs/dev/reports/README.md` at `github/main` | "Adding a report" |
| apps `docs/APP-GUIDELINES.md` | 16-41, 584-643 |
| apps `apps/_common/headless/README.md` | sizes and scene commands |
| apps `apps/vhs/app.json`; `src/core/audio/sound_input.{hpp,cpp}`, `bt_capture.hpp`, `alsa/open_policy.hpp`, `alsa/audio_capture.hpp`, `mic_match.hpp`; `play/pulse/bt_input.hpp`, `bt_output.hpp`; `play/playback/sink.hpp`, `pulse_sink.hpp`; `play/audio_player.hpp`; `camera/camera.{hpp,cpp}`, `capture.hpp`; `launcher/launcher_link.hpp`, `launcher_facts.hpp`; `net/pairing.{hpp,cpp}`, `net_store.hpp`; `tests/BOARD-TESTS.md` | header comments and the lines cited |
| apps `apps/home-assistant/app.json`, `src/core/curl_api.hpp`, `src/core/store.hpp`, `tests/fake_ha/fake_ha.py` | headers |
| launcher `ext_components/cp0_lvgl/include/cp0_ui_widgets.hpp` at `github/main` | class `StatusStrip` |
| memory: `project_launcher_app_sdk.md`, `project_sound_recorder_cassette.md`, `project_vhs_camera_app.md`, `project_vhs_netcam.md`, `project_launcher_release_0101.md`, `project_small_screen_fork.md`, `project_pi5b_board.md` | board and Bluetooth facts |

## Appendix B. Not read, on purpose

`hub\token`, `hub\wifi.json`, `hub\wifi-core2.json`, `hub\ha.json`, `memory.md`, `hub\shots`, `hub\voices`, the logs
(`hub.log`, `voices.log`, `stall.log`, `wifi_setup.log`) and `remote.txt`. Nothing was written in `C:\CLAUDE\RAOUL`.

---

## Addendum (2026-12-19). Decided: pairing by ssh push

**Owner decision, 2026-12-19** (relayed by the Controller; recorded in the app's `docs/decisions.md`). It refines
section 2.8 step 2 and question Q2: the pairing line made on the hub stays, but the main way to bring it to the deck is
now a **hub-side command that writes the deck's pairing file over ssh**:

- `deckctl pair <name> --ssh <user>@<deck>`: makes the token and the line as `deckctl.py pair <name>` does, then writes
  them into the deck's `~/.config/raoul/hub.json` over ssh, the line on ssh's standard input (never on a command line),
  into a 0600 temporary file in the same folder renamed over `hub.json`.
- Variant: the script sets the deck's launcher clipboard with `cyberdeckzero-ctl clipboard set -` over ssh (the line on
  stdin), and the user taps Paste, then Pair on the Pair page.
- The long pairing line stays supported: pasted or typed on the Pair page.

**The deck side is done** (app `apps/raoul`, unpublished draft): while it runs, also hidden, the app checks `hub.json`
once a second (a `stat()`), waits until a change has held for 0.5 s (a writer in pieces), and parses it with the pairing
line's parser. A new valid file dials at once ("Paired from the hub"); a different hub or token closes the current link
(1000) and switches, also out of "taken over" (4001) and "forgotten" (4002); the same content does nothing; a file still
invalid after 3 s gives an "Invalid pairing file" notice and is left as it is; a file deleted from outside leaves the
session's pairing in place; a file readable by others is accepted and tightened to 0600. The Pair page says "Waiting for
the hub" with a one-line hint for the ssh command above the paste / type field. The board test is the app's B13, with
`tests/tools/push_pairing.py` as a test stand-in for the hub's command (not the hub tooling).

**Tasks.** **H1 gains `deckctl pair <name> --ssh <user>@<deck>`** (the file push above, and the clipboard variant as
an option), next to `pair`, `forget` and `list`; its `test_deck.py` should cover the push against a stand-in deck
folder. B2 can then pair with that command instead of copying the line by hand.

## Addendum (2026-12-20). Decided: the ssh route is the Pair page's main UI

**Owner ruling, 2026-12-20** (relayed by the Controller; recorded in the app's `docs/decisions.md`). The owner did not
see how to paste a line printed on another computer into the deck's field; the practical way is the key exchange over
ssh from the hub computer. So the deck's **Pair page is the ssh route**, the pairing line its fallback:

- The page says "Waiting for the hub", then "On the hub computer, run:" and **one command with this deck's real
  values**: `deckctl.py pair <hostname> --ssh <user>@<address>` (the hostname when it is a valid deck name, else the
  address stands in for it; the account the app runs as; the IPv4 on the default route's interface), then "It sends
  the pairing over ssh, no typing here." No address: "Connect this deck to a network first" instead of the command.
  Nothing listening on TCP port 22: an amber "ssh is not running on this deck". The values are read when the page opens
  and every 3 s; the command holds no token or secret.
- The paste / type field moves behind a row, "Enter a pairing line instead", which opens the line's page unchanged.
- Board-test fixes in the same pass: the line's page is fully reachable by keys (field, Paste, Pair), Ctrl+V sets the
  "Line pasted (N characters)" label, and a pushed pairing says "Paired from the hub: <host>:<port> as <deck>." also
  once connected (it said "Paired with <host>.").

**For H1:** the command the deck shows is exactly `deckctl.py pair <name> --ssh <user>@<address>`; `<name>` is 1 to 32
of `[A-Za-z0-9._-]` (the pairing line's `name=` rule), `<user>` may come single-quoted (`'john doe'@10.0.0.5`) and may
be absent (`--ssh 10.0.0.5`: ssh then uses the hub's login name). The deck side and its tests: app `apps/raoul`,
`src/core/app/ssh_pair.*`, scenes `qa-pair-ssh*`, board steps B1 and B13.

## Addendum (2026-12-21). Direction: a bundled hub for standalone mode (stage 2, not started)

**Owner idea, 2026-12-21:** the hub could live inside the app. **Orchestrator recommendation, accepted by the owner**
("do as your recommendations so that the other sessions are not impacted"): do **not** port the hub to C++; bundle the
**same Python hub** as a companion package and let the app talk to it on `127.0.0.1`.

**Why not a C++ port.** The hub has three layers with different costs: logic (wake rules, hold-to-talk, face states,
photo flow, memory; `hub.py` is about 97 KB and another session changes it often, so a port would drift), speech
(STT and Piper TTS; 140 to 470 MB of models, fits only the Pi 5, HackBerry and FZ-M1 class, section 4.3) and the brain
(Claude, tools, Home Assistant, weather: needs network and credentials anyway). The ESP32 devices keep using the
bee hub, so a port would mean two hubs to keep in step.

**The plan (stage 2).**
- A new package `raoul-hub` (arm64, amd64) built from the hub folder **as it is**, with its Python dependencies pinned
  and its models downloaded on first use, not bundled in the deb. Depends on the app, not the other way round.
- The app gets a Hub mode: "Standalone (this deck)" or "Another computer (pairing)". Standalone starts or finds the
  local hub service and dials `127.0.0.1`; no pairing, no token exchange, no ssh, no firewall port 8769, no bee.
  The engine seam (section 3.7) is unchanged: only the address and the pairing step differ.
- Capable boards only (table in section 4.2/4.3); the Zero 2 W and Pi 3A+ stay thin clients.
- The deck's microphone and speaker engine (R3) is the same in both modes.

**Constraints on the hub's own session (so nothing there is disturbed).** The hub keeps working as it does today. For
packaging it needs, over time and without hurry: relative paths and a data-dir setting (no `C:\CLAUDE\RAOUL` or bee
paths in code), a requirements list with versions, secrets (`token`, `ha.json`, `wifi*.json`) read from the data dir
only, never from the package, and the deck module `deckhub.py` as planned (H1). Nothing is asked of that session now.

**Open for the owner:** which boards must run standalone (Pi 5 and FZ-M1 are the cheap case; a Pi 4 needs a measured
lighter speech option); where the models live; whether the brain stays on the home network or runs against an API.
First step when started: a measurement of whisper/Piper on seveninch (Pi 4B) and on a Pi 5, no code.

**Measured 2026-12-21 (seveninch, the 1 GB Pi 4B; `pkg-out-raoul/stage2-probe/results.md`).** 905 MB RAM, about 680 to
736 MB free beside the launcher; no pip, uv or venv. Native whisper.cpp tiny (97 MB, 1.6 to 2.1 s per request with
the "Raoul" prompt and `-ac 768`) and base (154 MB, 3.2 to 4.3 s, under 1 % word errors) and Piper medium (175 MB,
first sentence 0.5 to 1.3 s) fit; from the end of a 6 s request to the first spoken audio is 3.3 s (tiny) to 5.3 s
(base) without the brain; 1 to 2 threads are too slow; the `.en` models loop with the short window; 64 C peak, no
throttling. The Python hub (faster-whisper, Python Piper, about 400 to 550 MB estimated) does not fit 1 GB and cannot be
installed there. Without the prompt no model wrote "Raoul" (Roll, Role, Rail); with it base got it 12 to 17 times in 20
on Piper's English reading, weak evidence. Only English was measured; the hub's default is French.

**Decision (owner, 2026-12-21, "continue per your plan"):** 1 GB boards (seveninch, Zero 2 W, Pi 3A+) stay **thin
clients**. The bundled hub targets the **Pi 5, HackBerry CM5 and FZ-M1** (a Pi 5 is estimated 2.5 to 4 times faster
than the Pi 4B, so `small` becomes possible there). A native standalone engine (whisper.cpp + Piper in or beside the
app) is not planned; it is reconsidered only if the owner wants 1 GB boards standalone. Open: French models and a French
check, whether the hub should also accept Roll / Role / Rail (the hub session's call), the owner's real "Raoul".
