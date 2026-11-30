# Settings > Apps: internals

Moved here from [Hosting your own apps](../HOSTING-APPS.md) on 2026-11-30.

## Checking for updates

**Checking for updates** (the check when the page opens). The lists come from the copy of each source's
`registry.json` the Store backend saved at its last download (`~/.cache/cardputerzero-appstore/registry-<hash>.json`,
its time in the `synced_at` field). Opening Settings > Apps shows that copy at once; then, in the background, the
launcher downloads again every enabled source whose copy is older than **10 minutes** (GitHub serves raw files cached
for 5 minutes, so a shorter time gains nothing), when the board has a network (a default route). The rows change where
they are (the highlight and the scroll stay; a newer version shows as the yellow `0.1.2>0.1.3` marker as usual) and
the status line under the title says what happened:

| Shown | Meaning |
| --- | --- |
| `Checking for updates...` | the download runs (installs and syncs wait for it; moving around the page works) |
| `Up to date (just now)` | the lists were downloaded now |
| `Updated just now (N failed)` | some sources were downloaded now, N of them failed (their saved lists stay; Sources shows them `failed` with the reason) |
| `Updated N min ago` | nothing was older than 10 minutes, or it was tried a moment ago: the lists are that old (the line follows the clock while the page stays open; ` (N failed)` is added while the failed sources of that check have not come back) |
| `Offline: showing the list from <age> ago` | no network, or every download failed: the saved lists stay (no error box) |

The line wraps when it is long; it keeps clear of the list's up arrow (beside it, or under it when it would need more
than three lines there, as on a 320 px wide screen).

It happens at most once per opening, never again within 10 minutes of the last try (a failed source is not retried at
every opening), never when the launcher starts and never on a timer. A source that is switched off is never
contacted. One download may take up to 20 seconds before it counts as failed. A source that failed shows `failed`
in Sources with its reason when highlighted, as after a sync. The Store backend has no conditional requests: a check
downloads each due `registry.json` again in full, and only the icons of new apps.

**The setting.** Sources ends with **Auto-check updates**, `On` (the default) or `Off`; Enter or a tap flips it, also
while a job runs. It is stored in `~/.config/cardputerzero/config.json` as `apps_auto_check` (`0` Off,
`1` On; absent means On, written only when changed) and applies from the next opening. Off: Settings > Apps never
downloads by itself and shows no such line, as in earlier versions; Sync my sources is then the only way to fetch.

**Sync my sources** (the row, key `S`, or a source's own Sync) is the **forced** refresh: it downloads every enabled
source at once, whatever its age, the setting or the last try, and shows each source's progress and errors (below).

**Versions and updates.** Installed shows each app's installed version and, when the sources offer a newer one
(compared the Debian way, as `dpkg --compare-versions` does, not as text), both, for example `0.1.2>0.1.3`, in
yellow; its actions then offer **Update**. When more than one app has an update, an **Update all (N)** row heads
Installed (key `U`); it updates the apps one after the other and asks for the sudo password once per app. An app
that is current shows only its version.

## Tile position

**Tile position.** An upgraded or reinstalled app keeps its place on the home grid. The launcher stores the tile
order as `app_order` (a list of keys made from the `.desktop` file names) in
`~/.config/cardputerzero/config.json`. An app that is new goes last. Once tiles were moved by hand (home grid move
mode, launcher 0.8.12 and later), that order is kept as `home_order` and wins; a new app still goes last.

## Why a source survives opening the Store

(On main the Store screen cannot be opened since v0.9.0; this matters on the `small-screen` branch, and main keeps
the mirror.) The Store keeps its own copy of the source list in the launcher's `config.json` (keys `appstore.registry.*`) and, every
time it starts, writes that copy over the backend's `registries.json`. A source that exists only in the backend file
would be wiped the next time the Store opens. So Settings > Apps mirrors the backend list into those keys, in the
Store's own format, after every add, remove, on / off and sync, once shortly after the launcher starts (local only: no
network, so a source `install.sh` seeded survives opening the Store first), and again when Settings > Apps opens (the backend
list always wins; an empty list is never written over a non-empty one). A source you add in Settings > Apps is
therefore still there after you open the Store.

**The default source.** The first time Settings > Apps opens, if you have no source of your own, it adds
`OSRdesign/cyberdeck-zero-apps` and syncs it (the footer shows `Adding ...`), then records the decision once as
`apps_default_source` in `config.json`. If you already have a source of your own, only the decision is recorded. A
source you remove later is not added back. Without network the add fails, the footer says why, and the next opening
tries again. `install.sh` still seeds the same source in the backend file (the two are idempotent by URL).

## Where things are in this repository

| Part | Files |
| --- | --- |
| Settings > Apps page | `projects/APPLaunch/main/ui/settings/settings_native_apps_page.{hpp,cpp}` (workers: `settings_apps_jobs.*`, rules: `settings_apps_model.*`) |
| Check for updates when the page opens (TTL, due sources, offline, the lines, the setting) | `settings_apps_autocheck.{hpp,cpp}` (pure), `settings_apps_jobs.cpp` (`task_auto_check`), test `tests/test_settings_apps_autocheck.cpp`, scenes `settings_native_apps_autocheck*` |
| Backend access (sources, catalogue, install flow) | `projects/APPLaunch/main/ui/settings/apps_backend.{hpp,cpp}` |
| Default source at install (the Store's `registries.json`, once per user) | `projects/APPLaunch/pizero2w/default-sources.sh`, run by `install.sh` |
| The Store's shared source list (mirror) and the default source | `settings_apps_registry_mirror.{hpp,cpp}` (pure), `settings_apps_jobs.cpp` (adapter), test `tests/test_settings_apps_registry_mirror.cpp` |
| Example app | `apps/cyberdeck-app-template/` in the apps repo (native); `apps/lanscan/` (320x170 compat) |
| Switch (off in the default profile, a build without `APPLAUNCH_HW=pizero2w`) | `APPLAUNCH_SETTINGS_APPS` in `settings_hw_profile.hpp` |
