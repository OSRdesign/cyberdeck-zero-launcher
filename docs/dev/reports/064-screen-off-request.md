# 064: Screen off for the app in front (L2), and VHS "screen off during a time-lapse"

Date: 2026-12-13. Status: design report, read-only investigation; nothing built. Number: 063 is taken (Deck Atlas T114
study on a remote branch), so this is 064.

Marks: **[F]** read in the source or docs of launcher `github/main` 9f25fcd4 (or the apps repo `main` b02b270), or
measured on a board in an earlier session; **[I]** inferred, not checked; **[U]** unknown.

Sources: reports 059 (L2, 6.3/6.5), 062 (9.2 L2, D25, 14.1), 035 (launcher.sock, board.state), 026 (multitasking);
launcher `app_media.cpp/.hpp`, `screen_gate.hpp/.cpp`, `app_request.cpp`, `app_requests.cpp`, `native_screensaver.cpp`,
`ui_screensaver.cpp`, `launcher_media_controls.cpp`, `cp0_backlight_profile.h`, `cp0_display.h`,
`cp0_external_app_runner.cpp`, `supervisor*.cpp`, `docs/APP-CONTRACT.md` sections 13 and 14, release notes 0.10.4;
apps `vinyl/src/core/screen/knock.*`, `crash_guard.*`, `vhs/src/ui/vhs_app_timelapse.cpp`, `vhs/src/core/timelapse/*`.

---

## 0. Headline

1. **L2 already exists.** Launcher **v0.10.4** (PR #185, 2026-11-16) ships `launcher.sock` `screen off|on` [F], built
   for Vinyl's Knock-knock. Notes that say "VHS needs L2" (memory, VHS decisions.md "the launcher's L2 is not part")
   are stale. **VHS can switch the screen off with no launcher release.**
2. The shipped verb leaves **waking to the app**: the launcher does not filter or watch input for it. Touch and keys
   still reach the app; the app paints black, swallows the wake input and sends `screen on` [F contract 14].
3. The launcher always restores the light when the holder sends `on`, is hidden or replaced in front, exits, crashes
   or is killed (about 1 s), or when the launcher stops [F]. Three gaps remain (section 2.4): **no front-app check**,
   **an on/off backlight stays dark after a launcher crash**, **a hung app on a board without keys or G1** keeps the
   screen dark.
4. My recommendation: VHS uses the shipped verb with Vinyl's proven app-side pieces; the launcher gets two small
   hardening tasks (front check, crash marker). A launcher-side wake (grab input while off) is not needed now.
5. The local checkout `C:\CLAUDE\zero7\launcher` is on a stale `main` (#176); this report was written there as the
   brief asked. Move it to a worktree off `github/main` before a PR.

---

## 1. How blanking and brightness work today

### 1.1 Backlight kinds (`cp0_backlight_profile.h`) [F]

| Kind | How it is found | Writes | `board.state` `backlight=` |
|---|---|---|---|
| default (levels) | a device named `backlight` with levels (the deck's PWM) | `brightness` 0..max | `levels` |
| sysfs (levels) | `APPLAUNCH_BACKLIGHT=sysfs:<dir>`, or another device with levels (DSI `10-0045`, `intel_backlight`, Orange Pi `backlight_pwm`) | `<dir>/brightness` | `levels` |
| gpio (on/off) | `gpio:<dir>`, or `max_brightness` 1 (HyperPixel, `backlight_gpio`) | 0 or max | `onoff` |
| none | no device (HackBerry, an HDMI monitor) | every write fails | `none` |

The settings service (`BacklightRead/Max/Write`) and every client (Settings, keys, idle dim, lock, startup restore,
`screen`) go through the same profile and one operation mutex [F `launcher_media_controls.cpp`].

### 1.2 Who changes the backlight

| Path | When | What | Source |
|---|---|---|---|
| Startup restore | once per launcher start | saved level, or max when below half; **levels only**, on/off left alone | `main.cpp:43`, `launcher_media_controls.cpp:244` [F] |
| Clock screensaver (native shell, every board with the dpi-scaled display) | launcher in front, idle for *Dark time* (Never/10/30/60/300 s, default 30) | dims to the idle dim level (Settings > Screen > Idle dim level, else `APPLAUNCH_DIM_PERCENT`, else 10 %), black overlay with a clock; on/off backlights stay full; any touch or key wakes and **the wake touch and key are swallowed** (`cp0_display_set_touch_swallow(2)`, `s_wake_key`) | `native_screensaver.cpp:115-158,224-241` [F] |
| Legacy lock screen | only without the native display (the original Cardputer port) | black overlay plus `suspend_backlight()` to 0 | `ui_screensaver.cpp:471-519` [F]; not used on the owner's boards [I] |
| Brightness keys | launcher pages, and an app in front (raw readers) | one step, saved | `app_media.cpp:171-199` [F] |
| `brightness set` | a request | snapped to a step (never 0), saved | [F] |
| `dim allow` | an app in front, battery board with levels | idle dim after *Dark time*, any key or touch undims (touch only on the supervisor's path) | `app_media.cpp:201-224` [F] |
| `screen off` | any process of the user | raw 0, nothing saved | `screen_gate.*`, `app_media.cpp:103-151,387-412` [F] |

While an app is in front the clock screensaver is paused (`native_screensaver::set_enabled(false)` from
`ui_screensaver_set_foreground`) [F]. Nobody uses DPMS or `FBIOBLANK` (only the test shim `vfb` mentions it) [F].

### 1.3 The shipped `screen` verb in one paragraph [F]

`screen off` from pid X: any idle dim is undone first, then the raw level is read and the backlight written 0
(`suspend_backlight()`); the gate stores "off, owner X, raw R". `screen on` from X restores R. Another pid gets
`err busy`. `off` twice from X, or `on` with nothing off, is `ok`. Restores by itself on `set_app_front()` (either
way: hide, Alt+Tab, Super, G1/G2, exit, another app), on X gone (`kill(pid,0)` plus `/proc/<pid>/stat` not Z/X,
polled by the media worker at most every second), and in `app_media::stop()`. While off: brightness keys ignored,
`brightness set` = `err busy`, `brightness get` and `status.state` show the level that comes back, idle dim does
nothing; volume and media keys work. Listed in `hello` verbs and `board.state` `requests=` when the board has a
backlight (levels or on/off). Rate limit 10 per second. Client: `cp0_app_backlight(int on)` with a 1500 ms wait
(the FZ-M1's i915 panel holds a write of 0 for its T9 delay, about 200 ms; Vinyl 0.7.0 finding).

---

## 2. The protocol

### 2.1 Wire format (unchanged)

```
> screen off        < ok | err busy | err absent        (err unknown: launcher older than 0.10.4)
> screen on         < ok | err busy | err absent
```

Proposed addition (task T1): `screen off` from a process that is not in the front app's process group answers
`err denied` (the word is already reserved in section 14 for refused permissions). `screen on` from the holder is
always accepted. No new verb, no new argument.

### 2.2 Which client may call it

- **Today:** any process of the launcher's user (socket 0600, peer uid checked) [F]. The gate ties the state to the
  caller's pid, not to the app in front: a hidden `X-Background=run` app, a script over ssh or a daemon can switch the
  panel off while another app or the launcher home is in front. With the launcher in front nothing restores it until
  that pid sends `on` or dies (`set_app_front` is not called again) [F from the code paths; not tried].
- **Recommended (T1):** only a process whose process group is the front app's (`getpgid(peer.pid)` or field 5 of
  `/proc/<pid>/stat`, against the supervisor's front entry pgid, or the legacy runner's child pid, which is its own
  group: `cp0_external_app_runner.cpp:118,126` [F]). No app in front: `err denied`. Cost: `cyberdeckzero-ctl screen
  off` from ssh is refused (today it restores 1 s later anyway, contract 14).

### 2.3 Tied to the app in front: every way out [F unless marked]

| Event while off | Who restores | Delay |
|---|---|---|
| App sends `screen on` (its wake) | launcher gate | the request round trip (up to 1.5 s on i915) |
| Esc at the app's root (quits), lifecycle `close`, SIGTERM | gate: `set_app_front(false)` at the launcher's return; pid gone | at once / about 1 s |
| Esc held 3 s (launcher kills the group) | same | at once |
| Super, Alt+Tab, G1 three fingers, G2, switcher | gate: `set_app_front(false)` | at once |
| App crash (SIGSEGV...) | pid gone, polled | about 1 s; Vinyl's crash guard sends `on` from the signal handler at once |
| App SIGKILL / OOM kill | pid gone | about 1 s |
| App hung (alive, LVGL loop stuck) | nothing until Esc held, Super or G1 | user action; **no way out on a touch-only board without multitasking** (zero8, Orange Pi SPI) other than power |
| Launcher stops cleanly | `app_media::stop()` | at once |
| Launcher crashes | levels: startup restore after the systemd restart (`Restart=on-failure`); **on/off: stays dark**, `restore_startup_backlight` skips gpio (`launcher_media_controls.cpp:246`) | restart time / never |

### 2.4 Wake rules: where the wake lives

| | A. App wakes (shipped) | B. Launcher wakes |
|---|---|---|
| Who sees the wake input | the app (it gets every touch and key) | the launcher grabs touch and keyboards (`EVIOCGRAB`) while off, wakes on the first press, swallows it until release, ungrabs |
| Launcher work | none (plus T1/T2 hardening) | M-L: the legacy runner reads no touch today (`cp0_external_app_runner.cpp` reads keyboards only); a grab on the supervisor's passive fd; keyboard grabs that skip media devices; a way to tell the app it woke (`status.state` key) |
| Per-app wake policy | yes: Vinyl needs three taps (pocket safety), VHS one touch | one rule for all apps, or a mode argument |
| Panels that only dim at 0 (Pi 3A+ 4.3" DSI) | the app paints black anyway (Vinyl's cover) | the app must still paint black |
| Hung app | stays dark until a launcher gesture | wakes |
| Risks | each app must get it right (cover, swallow, worker thread) | grab side effects: the app's evdev state is stale after the ungrab, and the kernel drops repeated ABS values per device, so the app can see an old position on its next touch [I]; a Bluetooth keyboard that reconnects while off is not grabbed [I] |

**Recommendation (mine):** A. It is shipped, used by Vinyl on both Pi 5s, the Pi 4B, both Pi 3A+, zero8, the deck
and the FZ-M1 [F memory and 0.10.4 notes], and keeps each app's own wake rule. Add T2 (crash marker). T3 (a launcher-side emergency wake: a touch held 2 s, or any key held 2 s, restores the
light whatever the app does) only if the owner wants the hung-app case covered; it needs a touch reader on the legacy
path.

### 2.5 Swallowing the wake touch and key (app recipe)

1. While off, an **opaque black full-screen object on `lv_layer_top()`**, clickable, over everything (status strip
   included). It eats every press: nothing under it can click. It also hides the 4.3" DSI panel that only dims [F].
2. Wake on the **press**: send `screen on` on the worker; keep the cover until that finger's **release** (or every
   finger on a multi-touch panel), then hide it and repaint. The release lands on the cover, never on a button.
   Alternative inside the toolkit: `cp0_display_set_touch_swallow(1)` while off and `(2)` at the wake
   (`cp0_display.h:72-79`, used by the launcher's clock) [F API]; available to apps on the dpi-scaled display [I].
3. Keys while off: a fresh press of any key wakes and is swallowed with its repeats and release (the launcher's
   `s_wake_key` rule). Not wake keys: volume up/down, mute (the launcher's keys; the user hears the change) and media
   keys. Brightness up/down wake (the launcher ignores them while off; the user wants light).
4. Freeze drawing under the cover once the black frame is shown, thaw and repaint on wake (Vinyl's `BlankCover`, which
   already nests correctly with the lifecycle helper's own freeze while hidden) [F knock.hpp:175-196].
5. Requests on a worker thread with the 1500 ms timeout; a failed `off` (`err`, `-1`) removes the cover at once and
   says so once (Vinyl: "Screen off is not available.").
6. Crash guard: async-signal-safe `screen on` from SIGSEGV/SIGBUS/SIGFPE/SIGILL/SIGABRT handlers while armed
   (Vinyl `crash_guard.*`) [F].
7. On hide and on quit: remove the cover, `screen on` (the launcher restores anyway; this keeps the app's state right).

### 2.6 Safety summary

The screen never stays off when the app dies (about 1 s, at once with the crash guard), is hidden or quits [F]. It
can stay off: (a) after a launcher crash on an on/off backlight (T2 fixes); (b) with a hung app on a touch-only
board without multitasking (T3 would fix; accepted risk otherwise, hobby quality bar); (c) when a non-front process
switches it off (T1 fixes).

---

## 3. How an app declares the need, and the SDK and docs

- **No declaration**, no `app.json` capability, no `.desktop` key: the request is the declaration, as for `dim` and
  `volume`. The app reads `board.state` `requests=` (or `hello` verbs) and **hides its control when `screen` is
  absent** (HackBerry, an HDMI-only board, a launcher before 0.10.4). Vinyl does exactly that [F menu_model.hpp:74].
- **SDK:** nothing new is needed. `cp0_app_client.h` already has `cp0_app_backlight(int on)` [F]. VHS talks to the
  socket through its own copy of Vinyl's launcher link, so it needs no toolkit re-pin.
- **Docs to change:**
  - APP-CONTRACT 14 `screen` row: the recipe of 2.5 in five lines (cover, wake on press / hide on release, wake keys,
    worker plus 1500 ms, crash guard); with T1 the `err denied` word; with T2 the on/off crash case removed from
    "known limits".
  - Report 062 9.2 row L2: "shipped in 0.10.4 (#185)"; apps `vhs/docs/decisions.md` P3b line "the screen stays on
    (L2 is not part)" replaced by the VHS decision.
  - Optional: move Vinyl's generic pieces (`BacklightWorker`, `screen_call`, `BlankCover`, crash guard) to
    `apps/_common/screen/`. The repo's habit is copying with a marked origin (VHS's launcher link came from Vinyl
    that way); I recommend copying now and sharing later, so Vinyl is not touched in a VHS release.

---

## 4. Per board

| Board (owner's) | Panel | Kind | `screen off` result | Notes |
|---|---|---|---|---|
| deck, Zero 2 W | 2.8" DPI 640x480 | default levels (PWM) | fully dark [F 0.10.4 notes] | |
| zero8, Zero 2 W | 3.5" SPI ST7796S | gpio on/off | fully dark [F] | multitasking off: legacy runner; T2 matters (gpio) |
| Pi 3A+ (.170) | Waveshare 4.3" DSI, `10-0045` attiny | sysfs levels 0..255 | **only dims** [F memory 2026-11-16] | the app's black cover is required |
| palmpi, Pi 3A+ | 5" DSI | sysfs levels | fully dark [F] | |
| seveninch, Pi 4B | DSI panel (fixture `pi4b-dsi`, `10-0045`) | sysfs levels | fully dark [F] | the brief's "HDMI on Pi 4B": an HDMI monitor there would be `err absent` |
| RPI52 Pi 5 | 7" DSI | sysfs levels | fully dark [F] | |
| RPI53 Pi 5 | HyperPixel 4 | gpio on/off (max 1) | fully dark [F] | T2 matters |
| HackBerry CM5 | 720x720 | none | `err absent`, verb not listed [F] | control hidden |
| Orange Pi Zero 2W | 3.5" SPI on the header | sysfs levels, soft PWM (`pwm-gpio`, `backlight_pwm`) | dark expected [I], **untested** | duty 0 should also stop the soft-PWM timer [I] |
| FZ-M1 tablet | eDP, `intel_backlight` | sysfs levels | fully dark [F Vinyl 0.7.0] | i915 T9 delay: the 1500 ms wait |

**What cannot be done now:**
- **HDMI monitors** (no backlight device): nothing to switch. Possible later: `FBIOBLANK` (powerdown) on the fbdev,
  which DRM's fbdev emulation turns into DPMS off [I]; monitors take seconds to wake and may show "No signal" boxes
  [I]. `vcgencmd display_power` does not apply under full KMS [I]. Not recommended for this task.
- **True zero on the Waveshare 4.3" DSI**: the panel's controller keeps a floor; the cover hides the picture [F].
- **Power beyond the backlight**: DPI/DSI/SPI links and the panel controller keep running; the backlight is the big
  share [I]. An app saves more by stopping its own drawing (2.5 step 4) and, for VHS, its preview decode (7.3).

---

## 5. Interactions

| With | Behaviour [F unless marked] | Change needed |
|---|---|---|
| Idle dim (`dim allow`) | skipped while off; after `on` the idle time counts from the wake | none |
| Clock screensaver | paused while an app is in front; restarts its interval when the launcher takes the panel back, after the gate restored the light | none |
| Legacy lock screen | not on these boards [I]; never in front with an app | none |
| Volume and mute keys | launcher acts, app sees them, screen stays off | app: not wake keys |
| Brightness keys | ignored by the launcher while off | app: wake keys (my rec.) |
| Quick controls (0.10.11) | a launcher page: only with no app in front | none |
| Toasts from the app | wait for the launcher in front, as always | none |
| Multitasking: which app is in front | `set_app_front` on every hand change releases the gate; the front pgid is known to the supervisor and the legacy runner | T1 passes it to the gate |
| `X-Background=run` hidden app | can call `screen off` today (gap 2.2) | T1 |
| Lifecycle `hide`/`show` | the app's cover goes on hide; the app comes back lit (the launcher released) | app |
| G1 (three fingers 1 s) on a black screen | the launcher still sees it passively and hides the app: in VHS that **stops and saves the run** | accepted; say so in the user guide |

---

## 6. Tasks, sizes, tests, risks

Sizes in worker-days. Neither launcher task blocks VHS.

| # | Repo | Task | Size | Tests |
|---|---|---|---|---|
| T1 | launcher | Front check: the gate takes the front pgid from `set_app_front` (supervisor `AppFront` entry, legacy runner child pid); `screen off` from another group = `err denied`; contract row | 0.5 | `test_screen_gate.cpp` (denied, front change), `app_request` parse tests; headless only; board: one ssh line |
| T2 | launcher | Crash marker: `screen off` writes `$XDG_RUNTIME_DIR/applaunch/screen-off` (kind, raw); restore deletes it; at start a marker restores the light (gpio `set_on(1)`, levels the raw) and is deleted | 0.5 | unit test of the start decision with fixtures; board: `kill -9` of the launcher on zero8 while off |
| T3 | launcher | (optional) emergency wake: touch held 2 s or a key held 2 s restores the light; touch reader added to the legacy path | 1.5-2 | unit tests; board on zero8 and a multitasking board |
| T4 | launcher | Docs: contract 14 recipe, 062 L2 row, release notes | 0.25 | docs check |
| V1 | apps | `apps/vhs/src/core/screen/`: copies of Vinyl's `BacklightWorker`, `screen_call` (1500 ms), `BlankCover`, crash guard (marked "copied from Vinyl"); a VHS `ScreenOff` model, LVGL-free: states On / PendingOff / Off, inputs run start/end, setting, `requests` has `screen`, input, hide, quit, idle clock; outputs send off/on, cover, swallow | 0.5-0.75 | unit tests (`tests/test_screen_off.cpp`): idle timing, wake swallow, run end lights it, refused off, hide |
| V2 | apps | Wire it in `VhsApp`: cover on `lv_layer_top`, wake on press / hide on release, key filter (2.5), preview decode paused while off, the set-up row and its setting key, footer line | 1-1.5 | headless scenes with a fake launcher (`VHS_FAKE_SCREEN=ok|refused|none`): `timelapse-screen-off` (cover black after the delay, a tap on the Stop button only wakes, the run goes on), `-refused`, `-run-ends`, `-hide`, the HackBerry case (row absent); app-design-qa on the set-up page |
| V3 | apps | USER-GUIDE, SETTINGS, CHANGELOG, decisions, BOARD-TESTS rows | 0.25 | docs |

Total for VHS alone: about 2-2.5 worker-days. With T1, T2, T4: about 3.5. T3 adds 1.5-2.

### 6.1 Board test plan for deck-verifier (short, per the quality bar)

Boards: **seveninch** (Pi 4B, levels, the camera is there) for everything; **zero8** (gpio, multitasking off) for
B1, B2, B6 and T2; **Pi 3A+ 4.3"** for B1 by the owner's eye (cover black). Evidence: `/sys/class/backlight/*/
brightness`, the launcher journal (`[req] vhs: screen off`, `[SCREEN] client gone: backlight restored`), VHS's journal,
screenshots, injected touch (`mtplay`/uinput) and keys.

| # | Step | Pass |
|---|---|---|
| B1 | Setting On, interval 5 s, start a run, no input for 10 s | brightness 0, cover black, frames keep coming |
| B2 | Tap where Stop is | light back, run still going, nothing pressed |
| B3 | Space, then Esc while off | each only wakes; a second Esc after the wake asks "Stop the time-lapse and save it?" |
| B4 | Volume up while off | volume changes, screen stays off |
| B5 | Run ends by itself (100 frames at 1 s) while off | light back before "Time-lapse saved" |
| B6 | Super while off (zero8: Esc held 3 s) | light back at once, run saved |
| B7 | `kill -9` VHS while off | light back within about 1 s; Settings brightness unchanged |
| B8 | Setting Off | no screen off (regression) |
| T2 | (if built) `kill -9` the launcher while off, zero8 | light on after the service restarts |

### 6.2 Risks

- A black screen looks like a crash: the row's wording and the running note must say a touch wakes it (7.4).
- G1 on a black screen ends the run (section 5). Accepted, documented.
- Preview decode paused while off: the pictures' mailbox must keep flowing with no consumer of the decoded frames
  [I]; covered by a scene.
- The launcher answers `screen` slowly on a busy Zero 2 W: worker thread and 1500 ms already handle it [F].
- Orange Pi soft-PWM at 0 not tried [U]: one owner glance.
- Hung VHS with the screen off on zero8 with no keyboard: dark until power is cut (without T3).

---

## 7. The VHS side

### 7.1 When to switch off (my recommendation; owner rules in section 8)

- Only while a time-lapse **runs** in front, the setting is On and `requests` lists `screen`.
- After **10 s without input** from the run's start or from the last touch or key; again 10 s after each wake.
- Any interval (1 s to 30 min). A 1-2 s run with the setting On is the user's choice; the 10 s delay keeps it lit
  while they work with it. Alternatives: only from 5 s, or only when the camera sleeps (30 s and up).
- **No wake for the shots**: a shot needs the camera, not the panel (the camera's own 1.5 s early wake is unchanged).
- The light comes back at once when the run ends for any reason (Stop after reached, Stop and save, disk floor,
  camera lost, error), before the saved dialog or the notice, and on hide or quit.

### 7.2 Wake

One touch anywhere or one key (except volume, mute, media) wakes; that touch or key does nothing else (2.5). Then
the page shows as it was, the run continues, and the 10 s count starts again.

### 7.3 While off

Cover black, drawing frozen, preview decode stopped (the camera keeps streaming under 30 s intervals because the
schedule needs it; the shots copy JPEGs and never decode) [F timelapse.hpp:12-13, plan 14.1]. On a Zero-class board
this also saves the 0.3-0.6 core of the preview decode [F 062 spike numbers].

### 7.4 Wording on the set-up page (options; my recommendation marked)

The page has Interval, Stop after, Lock exposure and colour, Keep the single pictures. A fifth row, a **switch** like
the last two, listed only where `requests` has `screen`:

| Option | Row label | Note |
|---|---|---|
| a (owner's draft) | Screen off between shots | reads as if it lights up for each shot, which it does not |
| **b (my recommendation)** | **Screen off during the run** | plus one footer sentence while On: "The screen goes dark 10 s after the last touch. Touch it or press a key to see it." |
| c | Dark screen while running | shorter, less plain |

Default: **Off** (my recommendation, as Vinyl's Knock-knock: a black screen nobody chose looks like a fault);
alternative On (saves power by default, the point of the request). The running note could add "Screen off in 10 s"
at the start of a run: a UI choice for the owner. The value stays out of the Settings row "Time-lapse" ("Every 5 s").

---

## 8. Decisions for the owner

1. **VHS uses the shipped `screen off|on` (A, app wakes)**, no launcher-side wake for now? Rec: yes.
2. **T1 front check** (`err denied` for processes not in the front app) in the next launcher release? Rec: yes.
3. **T2 crash marker** for on/off backlights? Rec: yes. **T3 emergency wake** (touch or key held 2 s)? Rec: not now.
4. **Row label:** a "Screen off between shots", b "Screen off during the run" (rec), c "Dark screen while running".
5. **Default:** Off (rec) or On.
6. **Delay before off:** fixed 10 s (rec), or another value, or a choice on the row.
7. **Intervals:** any interval (rec), from 5 s, or from 30 s only.
8. **Wake keys:** any key but volume, mute and media; brightness keys wake (rec).
9. **Running note:** add "Screen off in 10 s" at the start of a run, or nothing (no rec: a UI call).
10. **Shared code:** copy Vinyl's screen pieces into VHS now, share in `apps/_common` later (rec), or share now.
