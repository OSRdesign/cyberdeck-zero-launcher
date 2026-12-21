# 065: VHS Edit and Merge (D34, D35): investigation and technical plan

Date 2026-12-13. A read-only investigation: no repo file was changed, nothing was built and no board was touched.
Subject: `apps/vhs` in `C:\CLAUDE\zero7\apps-vhs-mode` (0.7.0~draft.1, on top of the published 0.6.0).

**Owner rulings in force** (report 062 section 17.1; `apps/vhs/docs/decisions.md`, "Cassette features carried over"):
- **D34 Edit:** trim and split, several split points, no dragging, "save as new files" by default, "replace original"
  asks twice; for MJPEG in MKV the cuts need no re-encoding. The owner placed it as "its own release after P3".
- **D35 Merge:** "together with Edit". Scenes are picked in order, only the same codec, size and rate join, and the
  originals are kept or deleted.

**Tags:** [F] read in the code or the docs (the file is named); [I] inference; [U] unknown, needs a test or a board.
**"Rec (mine)"** marks my recommendation. None of these recommendations is an owner ruling.

**Read for this report:** report 062 (3.3, 17, 17.1); VHS `docs/{DEVELOPMENT,USER-GUIDE,CHANGELOG,decisions}.md`;
VHS source `record/{mkv_writer,recorder,journal,fmp4_repair,disk_guard,av_libs}.*`, `scenes/{index,naming,thumbs,worker,
fileops}.*`, `timelapse/series.cpp`, `convert/{service,libav_engine,verify}.cpp`, `movie/{movie,video_decoder}.hpp`,
`ui/{playback_page,scenes_page,scene_sheet}.hpp`, `layout/playback_layout.hpp`, `app/{controller,copy_flow}.hpp`,
`tests/BOARD-TESTS.md`; Cassette, which already has Edit and Merge and is where D34 and D35 come from:
`docs/{BEHAVIOUR,KEYS,FORMATS}.md`, `src/core/edit/trim_split.hpp`.

---

## 0. In short

- **No muxer of our own.** VHS writes only through libavformat (`MkvMuxer`: matroska, fragmented MP4). A cut or a join
  is a packet copy into a new file; FFmpeg's trailer writes fresh cues, duration and MP4 index. Every call needed is
  already in the `AvLibs` table [F], so the ABI test does not change.
- **MJPEG MKV:** every frame is a key frame, so cuts are frame-exact with no re-encoding. AAC packets keep their
  timestamps (sync kept); a cut's sound edges move by under one AAC frame (64 ms at the camera mic's 16 kHz).
- **H.264 MP4:** a key frame a second, no B-frames [F]. Rec (mine): allow Edit with marks moved to key frames, said on
  the page; exact cuts would need re-encoding, too slow on a Zero 2 W.
- **Safety:** Cassette's model plus a commit file: dot-temporaries, synced and read back; the source unchanged; a
  commit record; renames; only then an original goes. A kill before the commit leaves the original; after it, the next
  start finishes the job.
- **Speed:** an MJPEG edit copies the kept bytes, so the SD card sets the pace (about 4-7 min for a 4 GiB part [I]).
  Rec (mine): a modal progress dialog with Cancel, like Copy to a USB drive, going on while VHS is hidden.
- **Edit page:** the windowed player with marks: frame and second steps, a tap on the bar, Play/Pause; **Start**,
  **Split** (**Remove** on a mark), **End**, **Save**; Cassette's keys; a pieces list or sheet.
- **Merge:** Cassette's merge mode on the Scenes list (numbered badges, dimmed rows with the reason, a strip with
  Cancel / Merge, then Keep originals or Delete originals, which asks again).
- **Effort:** about 5-7 worker-days [I] in 11 tasks (section 6); 12 screens need mockups, 16 owner decisions (section 7).

---

## 1. What VHS writes today

### 1.1 The media files

| Kind | Container and writer [F] | Video [F] | Sound [F] | Size [F plan 062 3.4] | Name [F naming.hpp] |
|---|---|---|---|---|---|
| **MJPEG copy recording** | MKV from FFmpeg's matroska muxer through `MkvMuxer` (`record/mkv_writer.*`). `cluster_time_limit` is 1000 ms. The trailer writes the cues and the duration. | V_MJPEG: the camera's JPEG copied as it is, every frame a key frame. Timestamps are in ms (time base 1/1000) on the sound-mapped clock, so the frame rate is variable and a dropped frame leaves a gap (`recorder.cpp` `emit_video`). | AAC-LC from FFmpeg's native `aac` at the card's own rate: the camera microphone at 16 kHz mono and 64 kbit/s (a frame of 1024 samples = 64 ms); USB cards up to 48 kHz stereo at 128 kbit/s (21.3 ms); a Bluetooth headset at 16 or 8 kHz mono (64 / 128 ms). Or no sound (No sound chosen, or the microphone busy). The first packet has a negative pts (the encoder's priming). Overruns are recorded as silence, so the sound has no holes. | 720p: 4-13 GB an hour. 1080p: 14-25 GB. Parts at 4 GiB. | `scene_NNN_<when>[_pN].mkv`. Part 2 starts its timestamps near 0 (`part_offset_ms_`). |
| **H.264 recording** (0.2.0) | Fragmented MP4 through `MkvMuxer`: `+frag_keyframe+empty_moov+default_base_moof+delay_moov`, fragments of at least 2 s. | `h264_v4l2m2m` or libx264. GOP of 1 s (`g` = fps), **no B-frames**, the avcC taken from the encoder or from its first key frame. | The same AAC. | Hardware 4 / 8 Mbit/s: 1.8 / 3.6 GB an hour. | `.mp4`. The repair trims the file to its last complete fragment. |
| **Converted copy** (0.5.0) | Fragmented MP4 (`MuxExtra` mp4, `audio_copy`). | H.264 (x264 or hardware), H.265 (x265), AV1 (SVT-AV1), a key frame every second. Whether the x265 and SVT-AV1 results reorder frames is [U]. | The source's AAC packets, copied. | About a tenth of MJPEG. | `<source>-h264.mp4` (`-h265`, `-av1`, `-h264-2` when taken). The row says "Converted". |
| **Time-lapse movie** (0.6.0) | MKV through `MkvMuxer`, written as `.<stem>.build.mkv`. Its packets are counted again, then it is renamed (`series.cpp tl_finish`). | The pictures' JPEG copied at a constant 30 fps (pts = i x 1000 / 30). | None. | 80-160 KB a frame. | `scene_NNN_<when>.mkv`, parts at 4 GiB. |
| Foreign movies | Any `.mkv`, `.mp4` or `.mov` in the folder. | Anything. | Anything. | | Listed, never renamed. |
| Photos | Out of scope. | | | | |

### 1.2 How VHS tracks them [F]

- **No scene database.** `list_scenes` reads the folder and skips dot files (`.x.part.mp4`, `.x.build.mkv`,
  `.x.repair.mkv`); `MetaCache` (`~/.cache/vhs/index.json`) keeps duration, codec and WxH keyed by name, size and mtime.
- **Thumbnails** (`~/.cache/vhs/thumbs/<name>-<size>-<mtime>.raw`): MJPEG the first packet's JPEG, others the first
  picture from FFmpeg, so a trimmed file gets its new first frame by itself; `thumb_remove` deletes a name's thumbnails.
- **Journals** (`.journal/<stem>.json`): a recording's `open` / `closed` / `damaged`, `repaired`, `parts[]`
  (`repair_open_journals` remuxes an MKV or trims an fMP4 at start); a time-lapse's `kind: "timelapse"`, `frames`,
  `series` (leftovers finished from the pictures). `journal_marks` gives each row by part name "repaired", "damaged" or
  "TIME-LAPSE - N frames"; `delete_scene` and `rename_scene` keep `parts` up to date.
- **Locks and numbers:** `.locked`; `.counter` (`next_scene_number` = max(counter, names, journals) + 1, written before
  the number is handed out, so numbers never repeat).

### 1.3 What a cut and a join must handle, per kind

| Kind | Cut | Join | Notes |
|---|---|---|---|
| MJPEG MKV with AAC | Frame-exact. AAC copied to the packet. | With the same codec, WxH, nominal fps and AAC parameters (rate, channels: the AudioSpecificConfig bytes). | Variable frame rate with gaps is fine: timestamps are copied, never made up. |
| MJPEG MKV without sound | Frame-exact. | Only with others without sound (Rec (mine), decision O5). | |
| Auto-split part (`_p2`) | Like a whole scene: each part is its own file and row. | p1 + p2 join back in order. The result follows the split rule (section 2.5). | Part 2's timestamps already start at 0. |
| Time-lapse MKV | Frame-exact; one frame is 33 ms. | With other 30 fps scenes without sound of the same size. | Results keep the TIME-LAPSE mark through a closed `timelapse` journal with their own frame count. |
| H.264 fMP4 (recorded or converted) | Start and splits on key frames (about 1 s); the end can be any frame (no B-frames) but is snapped too, for one simple rule. | Also needs identical avcC (SPS and PPS) bytes. | x264 and the hardware encoder make different avcC, so a converted copy and a recording do not join [I]. |
| H.265 / AV1 conversions | As H.264, but only if they have no reordered frames [U]; else refused. | As H.264 (identical extradata). | Rec (mine): allowed after a unit test on real x265 and SVT-AV1 outputs. |
| Repaired scene | Allowed (the repaired file is a normal one). | Allowed. | A repair-trimmed fMP4 has no `mfra`, so seeking is slower [I]. |
| Damaged scene, journal `open` | Refused. | Refused. | |
| Foreign file | Decision O9. Rec (mine): allowed when the probe finds one of the kinds above. | The same. | The results are VHS names, so they become renamable. |

---

## 2. Technical approach

### 2.1 No new muxer, no new FFmpeg symbol

- **The calls are all there [F]:** `open_input`, `find_stream_info`, `read_frame`, `seek_frame`, the packet fields
  (`pts`, `dts`, `duration`, `flags`, `stream_index`), `alloc_output_context2`, `parameters_copy`, `write_header`,
  `interleaved_write_frame`, `write_trailer`, and the `AacEncoder` for silent frames. `remux_mkv` (the repair) is
  already a packet copy loop keeping the input time bases, and is the model.
- **Change E2:** `MkvMuxer` gains a copy mode, `MuxExtra::video_copy` (the input stream's codec parameters, with their
  extradata). It is needed because:
  - today the MP4 path takes its avcC only from an encoder context;
  - the parameters-only branch writes no extradata, which would give an unplayable MP4 [F `mkv_writer.cpp` 211-232];
  - `MkvMuxer::write` sets dts = pts, so copied packets need their own dts (harmless for MJPEG and H.264 without
    B-frames, wrong for reordered streams);
  - the copy path should keep the input time bases (as `remux_mkv` does) rather than milliseconds, to avoid rounding
    the 21.33 ms AAC frames.
- **Output:** MP4 results keep the recording's movflags, so they stay crash-safe and play like recordings. MKV results
  keep `cluster_time_limit` 1000. The trailer writes new Cues, Duration and SeekHead; nothing is rewritten in place.
- **Not recommended:** an in-place tail trim (truncate an MKV at a cluster and rewrite its cues with our own EBML
  writer). It saves the copy only for a tail trim with Replace, at the cost of a new writer and a new failure mode.

### 2.2 The cut: a stream copy, frame-exact for MJPEG

A request is the source, `in` and `out` (out exclusive) and the splits, strictly inside (in, out), all as video
timestamps read from the file. The pieces are [in, s1), [s1, s2) ... [sN, out), Cassette's shape [F `trim_split.hpp`].

1. **Probe:**
   - the streams, codec ids, WxH, extradata, and the audio codec, rate and channels;
   - the nominal fps: the median packet interval of the first 2 s, rounded to 15, 24, 25, 30, 50 or 60;
   - the source's size and mtime.
2. **Seek to each piece:** `seek_frame(video, a - 1, backward)` lands on the cluster (MKV) or the key frame (MP4) at or
   before `a`. Packets are then read forward with no decoding.
3. **Video:** packets with `a <= pts < b` are written with `pts - a` and the same duration and key flag.
4. **Sound:** AAC packets that overlap [a, b), that is `pts + dur > a` and `pts < b`, are written with `pts - a`
   (section 2.3).
5. **Close and check:**
   - close the piece (the trailer), `fdatasync`;
   - read it back: video packet count, first and last pts as planned, first and last frame decode (MJPEG: the SOF is
     parsed; others: decoded as in `verify.cpp`), and a seek to the middle works.
6. **Commit** (section 2.6).

- **One reader for all pieces:** for a split, the reader goes on from piece k to piece k + 1 without seeking (each
  packet is read once).
- **Memory:** one packet at a time (an MJPEG frame is under 1 MB). `max_interleave_delta` stays at 1 s.

### 2.3 Sound at a cut

- **The overlap rule.** The first copied AAC packet may begin up to one frame before the video, so its rebased pts is
  negative. Recordings already start that way (the priming), so the muxer treats a cut as it treats a recording:
  FFmpeg's `avoid_negative_ts` shifts both streams alike and sync is kept [I; the unit test checks it]. The head may
  carry up to one AAC frame from before `in`, the tail ends within one frame after `out`: up to 64 ms at the camera
  microphone's 16 kHz, 21 ms at 48 kHz, 128 ms on an 8 kHz headset.
- **A cut in the middle of the sound:** the decoder has no history for the first copied frame, so the first 20-60 ms
  may fade in [I]; the fixture's tone burst measures it, as Cassette measured its Opus seams.
- **Not recommended:** re-encoding each piece's sound for sample-exact edges. It is cheap in CPU (a decoder and
  `AacEncoder` exist) but a second lossy generation and more code, and D34's "no re-encoding" reads as both streams.

### 2.4 MP4 (H.264): only on key frames

| Option | What it costs | Rec (mine) |
|---|---|---|
| **A. Snap to key frames** | Start, splits and end move to the key frame at or before the shown frame. The page shows the frame the cut will really have and a one-line note ("H.264 scenes are cut at key frames, about every second."). Stepping moves from key frame to key frame, which is cheap: one decode. | **Yes** |
| B. Refuse H.264 | Simplest, but VHS's own default format on every board (0.2.0) could not be edited at all. | No |
| C. Smart cut (re-encode the first GOP of each piece) | The encoder's SPS and PPS must match the copied rest, which is fragile with the hardware encoder. Slow on the Zero 2 W. Heavy work. | No |
| D. Exact end only (frame-exact `out`) | Possible because there are no B-frames, but it gives two rules on one page. | Later, if asked |

**[U] Does the hardware encoder keep `g`?** It is read from the P2a repair: "a cut loses up to about 5 s" with 2 s
fragments cut at key frames. Board test B126 counts the key frames of a board recording.

### 2.5 The join (Merge)

- **One writer, the sources in the chosen order, each read once.** Source k + 1 starts at `T` = the end of the output's
  video so far (last video pts plus its duration); its video and sound are rebased by `T - its first video pts`. Video
  timestamps rise strictly; a gap of a few ms is fine (variable frame rate).
- **Sound at a join:** packets of k + 1 that would start before the end of the sound already written (its priming, an
  overlap) are dropped; a gap over half an AAC frame is filled with silent frames from `AacEncoder` at the stream's
  rate and channels (the same AudioSpecificConfig; the unit test compares the bytes). The sync error per join is at
  most half a frame (32 ms at 16 kHz) and **does not add up**, since every source sits on its own video time; without
  the fill an MP4 player that plays sound packets back to back would drift at each join. The decoder runs on across
  the join with the earlier scene's state: a blip of about one AAC frame is expected [I], measured by a tone fixture.
- **The split rule:** the recorder's `split_due` with Settings > Split long scenes, so a merge over 4 GiB is written in
  `_p2` parts (the merge box says so). A vfat folder with Split Off and over 4 GiB is refused, as Copy refuses; VHS does
  not read the folder's file system today (a small `statfs`).
- **Before the write:** the join rule (4.2) again from the files, not the cached facts; space = sum of sizes + 5 % +
  the floor. **After:** packet count = the sum, duration = the sum within a frame per join, first and last frames decode.

### 2.6 Replace original, Delete originals, crash safety

- **The order** (Cassette's `trim_split` rules, plus one commit file; Rec (mine)):
  1. Each result is written to `<folder>/.<result stem>.edit.<ext>` (merge: `.merge.`), synced and read back
     (sections 2.2 and 2.5).
  2. The source or sources must still have the size and mtime they had at the start; else "The scene changed while it
     was being saved." and nothing is kept.
  3. **Commit:** `<folder>/.edit-commit.json` is written atomically (temp, fsync, rename) with the temporaries, the
     final names, the mode (`new`, `replace`, `merge-keep`, `merge-delete`) and the originals.
  4. The temporaries are renamed to their final names and the folder is synced. For Replace with one piece, the
     rename is made **over the original's name** (atomic; no moment without a file).
  5. Bookkeeping:
     - a time-lapse result gets a closed `kind: "timelapse"` journal with its frame count;
     - Replace in place updates the existing journal's `frames`;
     - the replaced name's thumbnails and its MetaCache entry go.
  6. Replace with several pieces, or Delete originals: each original goes through `delete_scene` (it removes its
     journal part and lock entry and refuses a locked file), then `thumb_remove`. A locked or failing original stays;
     the done notice says so.
  7. `.edit-commit.json` is deleted and the folder is synced.
- **What a kill or a power cut leaves:**

| Kill or power cut during | On disk | At the next start (`startup_repair`, after the recordings' repair and the time-lapse leftovers) |
|---|---|---|
| Steps 1-2 (writing, checking) | The original untouched, plus dot temporaries | No commit file: every `.*.edit.*` / `.*.merge.*` is deleted (as convert's `.part.mp4`). |
| Step 3 (the commit's own write) | The old or the new commit file (atomic) | The same rule: none, roll back; a complete one, roll forward. |
| Steps 4-7 | Some results renamed, the original maybe still there | **Roll forward:** rename the temporaries still present, then do steps 5-7. The results were checked before the commit, so this is safe. A notice: "The last edit was finished." (proposed) |

- **Without the commit file (pure Cassette):** a kill in steps 4-7 leaves complete results next to the original, which
  is a duplicate but no loss. The commit file makes Replace all-or-nothing for about 150 lines and a fault sweep.
  Decision O14.
- **Tests:** Cassette's fault sweep is the model: a `FileOps` that fails each operation in turn with EIO, ENOSPC or a
  "kill" (stop there, then run the start-up recovery). Afterwards, the original is byte-identical, or every result is
  complete and the original is gone only when asked; never a half file under a final name, and no temporary left.

### 2.7 Space, progress, cancel, speed, threads

- **Space:** the bytes kept, estimated as size x (kept time / scene time) + 10 % (MJPEG bytes follow the content), plus
  the floor `min_free_mb` (500 MB) [F `disk_guard.hpp`]; Replace needs the same (the original goes last). A shortfall
  dims Save or Merge with "<free> free, <need> needed." (Convert's words [F]). During the write the free space is read
  every second; under the floor the job stops, its temporaries go, red toast "Disk almost full: nothing was saved."
  (proposed).
- **Progress:** bytes written of bytes planned, Copy's line [F `copy_flow.hpp`] "630 MB of 1.4 GB, about 40 s left";
  with several pieces the title "Saving 2 of 3" (proposed).
- **Cancel:** an atomic flag checked at every packet; the temporaries are deleted; not offered during steps 3-7
  (milliseconds). Keys as the Copy dialog [F]: Enter or Esc press Cancel (Cassette takes Enter only after a move; O7).
- **Thread:** its own, as `CopyJob`: not the scenes worker (it would hold photo saves, thumbnails and the time-lapse
  movie for minutes), not the convert worker; normal I/O class (the user waits; the convert worker's idle class yields
  [F `env.cpp`]).
- **Speed [I, measured in B131]:** a read and a write of the kept bytes on one card, about 10-20 MB/s on a Zero 2 W or
  Pi 3A+ card, more on a Pi 4B or Pi 5: 10 min of MJPEG 720p (0.7-2 GB) about 1-3 min; a 4 GiB part about 4-7 min;
  30 min of hardware H.264 (0.9 GB) about 1 min. CPU: next to nothing (no decoding but the checks).
- **Hide and close:** a hide goes on (as Copy; showing VHS again shows the dialog or the done toast); the launcher's
  close cancels and deletes the temporaries; a kill (the 3 s Esc hold) is cleaned up at the next start.

---

## 3. Picking the cut points without dragging

### 3.1 Options

| Option | Shape | For | Against |
|---|---|---|---|
| **A. Edit page = the player plus marks** (Cassette's Edit page with the picture in place of the waveform) | The windowed player's picture and seek bar. The bar shows the kept range in gold, the parts cut away dimmed and the splits as ticks. A transport of a frame back and forward, a second back and forward, and Play/Pause. Actions: Start, Split (Remove on a mark), End, Save. A readout `00:12.40`. | One page; what you see is the frame the cut keeps; Cassette's keys carry over. | Many controls on 480x320; it needs a pieces sheet there. |
| B. Marks list page | Marks as rows (time, kind) with steppers per row, plus a small preview. | Precise; easy by keys. | No continuous view; stepping a row's time blind is clumsy; more pages. |
| C. Wizard | 1 Set start, 2 Set end, 3 Splits, 4 Save, one decision per screen. | Fits the smallest screens. | Slow for one split; going back is awkward; unlike Cassette. |

**Rec (mine): A**, with the pieces as a list where there is room and a sheet where there is not.
- **Positioning:** a tap on the bar jumps; the existing drag-scrub stays but nothing needs it. The marks themselves are
  never dragged (D34).
- **Steps:** one frame (MJPEG) or one key frame (H.264); one second (H.264: the next key frame after one second);
  Play/Pause.
- **What a mark means:** **Start** keeps the shown frame as the first, **End** as the last; **Split** starts a new piece
  at the shown frame. On H.264 the picture first jumps to the key frame the mark will really use. On a mark, Split
  reads **Remove**; Tab moves to the next mark. Marks closer than one frame (H.264: one key frame) are refused (toast).
- **Precision:** a 1-hour scene on a 400 px bar is about 9 s a pixel, so a tap gets close, ±1 s gets near and a frame
  step gets exact. A ±10 s step comes from keys only (3.2).

### 3.2 Keys (Rec (mine): Cassette's Edit map [F `cassette/docs/KEYS.md`] where it fits)

| Key | Does |
|---|---|
| Left / Right | one frame back or forward (H.264: a key frame) |
| Shift + Left / Right | one second |
| Up / Down | ten seconds. This departs from playback, where Up / Down set the volume; `-` / `+` keep the volume. Decision O7. |
| Space | Play / Pause (playing from a mark plays the sound) |
| I / O | Start / End (Cassette's SET IN / SET OUT) |
| Enter | Split at the shown frame; Remove on a mark |
| Tab / Shift+Tab | the next / previous mark (the picture moves there) |
| P | the pieces sheet (480x320 only) |
| S | Save (the save box) |
| Esc | back to Scenes. With marks set it asks first: "Leave without saving? The marks are lost." (proposed; Cassette asks nothing; decision O8) |
| Scenes T / M | Edit / Merge from the list or the options sheet (Cassette's T and M; both free in Scenes [F `vhs_app.cpp`]; decision O7) |

### 3.3 Touch and the screen classes [I: geometry for the mockups to settle]

- **Every control** is a button at least TARGET high (the 7 mm rule). Nothing is hold-only or drag-only.
- **480x320** (the canvas class): picture and column as the windowed player, the column holding Play/Pause, the frame
  pair and the second pair; under the picture the bar (ROW-high touch box), the readout `00:12.40 / 03:20.00` and
  "3 pieces, 2:41 kept"; one row Start | Split | End | Save (about 110 px each); the pieces as a sheet (a chip or P).
- **320x480 portrait:** picture 320x180, the bar and times, a row of five (-1 s, -frame, Play, +frame, +1 s, 64 px
  each), Start | Split | End, Save full width, then the pieces list (about 3 rows; it scrolls).
- **720x720 Square** (k = side / 720): the picture across, the bar, one 120 px row (steps and Play), the action row,
  then the pieces list.
- **640x480 and 800x480:** the landscape column, with the pieces list in it under the transport at 800x480.
- **Pieces list rows:** "1  00:00.00 - 00:12.40  12.4 s". A tap jumps to the piece's start.

---

## 4. Merge in Scenes

### 4.1 Flow (Rec (mine): Cassette's merge mode [F `cassette/docs/BEHAVIOUR.md`, `KEYS.md`])

1. **Enter merge mode:** the options sheet's **Merge** (or M) on a movie; that scene is number 1. The filter is fixed
   on Movies; the chips and the pinned "Convert queue" row are hidden; the header says "Merge" (proposed).
2. **Rows:** a chosen row shows its badge (1, 2, 3 ...); a row that cannot join is dimmed with "Not available:
   <reason>" in place of its meta line. A tap or Enter on an available row adds the next number, on a chosen row
   removes it (the later ones renumber); a tap on a dimmed row repeats its reason as a toast. This departs from the
   Scenes tap rule (tap selects, tap again opens), as Cassette does in merge mode (O10).
3. **The strip** at the bottom: "3 scenes - 12:40 - 1.6 GB", **Cancel** (Esc) and **Merge** (M; dimmed under two,
   "Merging needs two scenes.").
4. **The merge box:** the new name ("scene_022"), length and size, "Written in 2 parts of 4 GiB." when the split rule
   applies; **Keep originals** (default and focus) / **Delete originals** / **Cancel**. Delete originals asks once more:
   "Delete the 3 original scenes? They are deleted only after the new scene is written and checked." with Cancel
   focused (Convert's "Delete the original scene?" pattern [F]). A locked original is never deleted; the done toast
   says "1 locked scene stays." (proposed).
5. **Progress** as for Edit. Then the toast "Merged 3 scenes into scene_022." (proposed); merge mode ends with the new
   row selected.

### 4.2 The join rule and its messages

One pure function, `join_reason(first, candidate)`, used by the list (from the cached facts) and by the engine (from the
files), as Cassette's `merge_join_reason`. The reasons, checked in this order (all wording proposed):

| Check | Reason shown |
|---|---|
| The journal says damaged, or the probe failed | Damaged scene |
| The scene is a job in the convert queue | In the convert queue |
| Codec or container differs | Different format: H.264 720p (the other scene's own format chip) |
| WxH differs | Different size: 1920x1080 |
| The nominal fps differs | Different frame rate: 15 fps |
| Sound on one side only, or the AAC rate or channels differ | No sound / Has sound / Different sound: 48 kHz stereo |
| H.264, H.265 or AV1 extradata bytes differ | Recorded with other settings |
| (on Merge) space | <free> free, <need> needed. |

- **New cached facts:** the list needs the sound's codec, rate and channels, the nominal fps and a hash of the video
  extradata. `SceneMeta` and `MetaCache` gain these fields.
  - They are probed lazily on the scenes worker when merge mode opens.
  - `probe_movie` runs `find_stream_info` only for files without a duration today, so the fps comes from a 2 s packet
    scan.
- **Locked scenes** can be merged; Delete originals keeps them.

---

## 5. Interactions and names

- **The convert queue:** Edit and Merge refuse a scene that is a job (waiting, running, failed) with the existing toast
  "That scene is in the convert queue." [F decisions.md P3a]; results can be converted afterwards. Rec (mine): the
  queue keeps running during an edit, no new hold (its idle I/O class yields; the modal dialog keeps the user off REC).
- **Recording:** impossible meanwhile: Scenes is dimmed while recording [F], and the Capture page cannot be reached
  under the modal dialog.
- **Time-lapse:** Scenes is dimmed during a run [F]; a movie being made at a run's end is not listed until its rename
  [F `tl_finish`]. Results keep "TIME-LAPSE - N frames" (2.6 step 5); two joined time-lapses give one with the sum.
- **The journal repair:** start-up order: the recordings' repair, the time-lapse leftovers, the edit roll-forward or
  rollback (new), the convert `.part` cleanup. The commit file is `<folder>/.edit-commit.json`, outside `.journal/`, so
  `repair_open_journals` and `journal_marks` never read it.
- **The disk guard:** the same floor; Save and Merge are checked at the press, the write every second (2.7).
- **Locks:** Edit with Save as new files works on a locked scene (the original is untouched). Replace original is
  dimmed on a locked scene, as Convert's Replace is [F].
- **Thumbnails and MetaCache:** the results are listed, probed and thumbnailed by the normal scan; Replace drops the
  old name's entries (2.6).
- **Copy to a USB drive:** modal too, so the two cannot overlap.

### 5.1 Naming of new files

| Option | Trim / split | Merge | For / against |
|---|---|---|---|
| **N1** Rec (mine) | The source's stem + `-cut<N>`, N the next free number for that stem (Cassette's "source plus next free number" with a word, so the grammar stays unambiguous). | A new number, the first scene's prefix, the merge's time: `scene_022_20261213-153000.mkv` (Cassette's merge rule [F]). | **For:** the row says where it came from ("scene_014 cut1"); like Convert's tags. **Against:** a grammar change in `naming.cpp` (`valid_scene_tag` takes `cut<N>`, alone or after a codec tag). |
| N2 | A new number for every result. | The same. | **For:** no grammar change. **Against:** loses the link to the source; the source's date leaves the name. |
| N3 | A new number with the source's `when` (its recording time). | The first scene's `when`. | **For:** keeps the date. **Against:** `when` no longer means "made at". |

Examples under N1:
- A trim or split gives `scene_014_20261114-185200-cut1.mkv`, `-cut2`, ...
- A cut of a part drops `_pN` and the numbers continue: `scene_014_..._p2.mkv` becomes `scene_014_...-cut3.mkv`.
- A cut of a converted copy keeps the codec tag: `scene_007_...-h264-cut1.mp4`.
- Trim with Replace original keeps the original's name.
- Split with Replace gives `-cut1..N`, and the original goes (Cassette).
- Under every option the row's meta may add " - Edited" or " - Merged", as " - Converted" (design decision).
- A failed or cancelled merge has used a number: `next_scene_number` writes the counter first [F]. Numbers still
  never repeat.

---

## 6. Tasks, tests, risks

### 6.1 Tasks

| # | Task | Tier | Size [I] | After |
|---|---|---|---|---|
| E1 | `core/edit/plan.*` (pure): `SourceFacts`, `EditModel` (marks, snapping, pieces, refusals, the readout and texts), `join_reason`, the space need, the `-cutN` and merge names (`naming.cpp` grammar), the new `SceneMeta` fields | Medium | ~550 lines + ~450 test | none |
| E2 | `MkvMuxer` copy mode (`MuxExtra::video_copy`, the input time bases, its own dts) | Light | ~60 | none |
| E3 | Cut engine (`core/edit/cut.*`): seek, packet copy, the overlap rule, progress, cancel, read-back check, source-changed check | Careful | ~450 | E1, E2 |
| E4 | Join engine (`core/edit/join.*`): rebasing, silent AAC fill, the split rule, the extradata check | Careful | ~400 | E3 |
| E5 | Commit and recovery: temporaries, `.edit-commit.json`, renames, Replace / Delete originals, journals (time-lapse frames), locks, thumbnails, cache; start-up roll-forward or rollback; the fault sweep | Careful | ~300 + sweep | E3 |
| E6 | `VideoDecoder` / `Movie`: an exact step (next frame; frame at or before), a key-frame step, the shown frame's pts reported to the Controller | Careful | ~200 | none |
| E7 | `EditFlow` / `MergeFlow` in the Controller (the `CopyFlow` pattern): the thread, the views, hide and close, the refusals, toasts, the rescan with the result selected | Medium | ~450 | E3-E6 |
| E8 | Edit page: layout per class (pure, unit-tested), the page, keys, the pieces sheet and list | Heavy (UI breadth over 6 sizes) | ~900 + scenes | mockups, E7 |
| E9 | Save box, Replace confirm, progress dialog, leave question (from `BehindDialog` / the copy dialog) | Medium | ~300 | mockups |
| E10 | Scenes merge mode: badges, dimmed reasons, strip, merge box; the sheet's Edit and Merge rows; T and M | Medium | ~500 | mockups, E4, E7 |
| E11 | Docs (USER-GUIDE, DEVELOPMENT, decisions, CHANGELOG, SETTINGS untouched), BOARD-TESTS B122-B131, screenshots | Light | | all |

- **Total:** about 4,500 lines with tests, 5-7 worker-days [I].
- **Before the mockups:** E1-E6 (the engine and the decoder) can be built and tested.

### 6.2 Test plan

**Unit tests** (groups `edit` and `merge`; build box FFmpeg, fake camera, no board):
- **Fixtures:** a generator writes MJPEG MKV through `MkvMuxer` (tiny JPEGs carrying their frame number, a "clap": a
  white frame and a tone burst at one instant) with AAC at 16 kHz mono, 48 kHz stereo or none; one file with gaps
  (dropped frames); a 30 fps time-lapse; H.264 fMP4 from the build box's x264 (as `test_h264.cpp`), GOP 1 s; x265 and
  SVT-AV1 outputs where present (the reorder check).
- **Cuts:** exact video packet counts and first and last pts per piece; `probe_movie`'s duration; a seek to the middle;
  sound head and tail within one AAC frame; the clap in sync within one AAC frame; H.264 marks on key frames.
- **Joins:** strictly rising timestamps, durations that add up, the silent fill's AudioSpecificConfig equal to the
  source's, the clap in sync in the last source, the split rule at a small `split_bytes`, every `join_reason`.
- **Safety:** the fault sweep of 2.6 over about 8 saves (new files, Replace with one and several pieces, merge keeping
  and deleting, with and without sound); the source changed in the middle; the floor reached in the middle; Cancel at
  every stage.
- **Pure parts:** `EditModel` (marks, snapping, Remove, minimum distance, texts), naming (round trips, `-cutN` next
  free), the space need, the layouts at 480x320, 320x480, 640x480, 800x480, 480x480 and 720x720.
- **Controller** on the demo scenes (`VHS_DEMO_SCENES`, `h264`): open, mark, save, Replace, Cancel, hide during a save;
  the refusals (in the queue, locked, damaged). A new hook `VHS_FAKE_EDIT_KBPS` slows the copy (as `VHS_FAKE_COPY_KBPS`)
  so the scenes can see the progress.

**Headless scenes** (each also `-small` 480x320, `-narrow` 320x480, and Square):
- **Edit:** `edit-page`, `edit-keys` (a walk by keys alone), `edit-h264` (the key-frame note), `edit-pieces`,
  `edit-save`, `edit-replace` (both asks), `edit-progress`, `edit-cancel`, `edit-disk`, `edit-leave`, `edit-hide`
  (lifecycle).
- **Merge:** `merge-mode`, `merge-refused` (one dimmed row per reason), `merge-box`, `merge-delete`, `merge-done`.
- **Sheet and names:** `sheet-edit-merge` (the sheet with eight rows), `edit-cjk` (CJK names).

**Board tests for the deck-verifier.** About 25 minutes on seveninch (Pi 4B, 800x480, FineCam), with the touch steps
also on one small screen (zero8 at 320x480, or a 480x320 board):

| # | Step | Expect |
|---|---|---|
| B122 | MJPEG scene with sound and a clap near 0:05. Edit; frame steps to the clap; Start; End 10 s later; Save as new files. | A `-cut1` row of about 10 s plays; the clap is in sync; the original is unchanged. |
| B123 | The same scene: two Splits, Save. | Three rows; the lengths add up; each plays. |
| B124 | A trim with Replace original. | Two asks; the name stays; the thumbnail is the new first frame. On a locked scene Replace is dimmed. |
| B125 | `pkill -9 vhs` during the progress, then start VHS. | The original is intact; `ls -a ~/VHS` shows no `.edit.` file; no new row. |
| B126 | An H.264 scene: Start at an odd time. | The picture jumps to a key frame with the note; the result plays. The key frames of the board's recording are about 1 s apart (log or ffprobe). |
| B127 | Merge two 720p MJPEG scenes, Keep originals. | Length = the sum; playback runs across the join with no freeze and the sound goes on. |
| B128 | Merge mode: an H.264 scene after an MJPEG one; a 1080p after a 720p. | Dimmed with "Different format: ..." / "Different size: ..."; a tap gives the toast. |
| B129 | Merge with Delete originals, one original locked. | It asks again; the originals go except the locked one; the toast says so. |
| B130 | `min_free_mb` raised in `settings.json` so that space is short. | Save and Merge are dimmed with "<free> free, <need> needed." |
| B131 | A 10-minute 1080p piece: note the time; Super during the progress; show again. | It goes on while hidden; the done toast; the time recorded for the docs. Touch walk of the Edit page on both screens. |

### 6.3 Risks

- **SD time and space.**
  - A large MJPEG edit takes minutes and needs the kept bytes free again; Replace needs it too.
  - On a nearly full card a large trim is refused. That is honest, but users may expect a trim to free space at once.
- **AAC edges and joins.** ±1 frame at the edges (up to 128 ms on an 8 kHz headset) and a blip at a join are [I]; the
  fixtures measure them.
  - The negative first audio pts relies on FFmpeg's `avoid_negative_ts` acting as it does for recordings, in the 60,
    61 and 62 sets [I].
- **H.264:**
  - Key-frame snapping may surprise; the note and the jump of the picture are the mitigation.
  - The hardware encoder's real GOP is [U] (B126).
  - avcC equality may refuse merges that look identical (a hardware encoder's level following the bit rate [U]).
- **H.265 / AV1 conversions with reordered frames** [U]: refused until the test shows them safe.
- **The sheet grows to eight rows** (Edit, Merge) at 480x320 and in the Square class: the mockups must place them.
- **The Edit page at 480x320** holds nine controls; the pieces need a sheet there.
- **Recovery code paths** run only after a kill; they rely on the fault sweep, not on board tests.
- **Foreign files** with odd streams (several video streams, subtitles, rotation metadata): Rec (mine) refuses
  anything with more than one video or one audio stream.

---

## 7. For the owner

### 7.1 Screens that need mockups (the owner designs them)

1. **Edit page, MJPEG.** At 480x320 (the canvas class), 320x480, 640x480 / 800x480 and 720x720: the picture, the bar
   with the kept range, splits and the selected mark, the readout and pieces count, the transport (frame, second,
   Play) and Start / Split-Remove / End / Save.
2. **Edit page, H.264 variant.** Key-frame steps and the note "H.264 scenes are cut at key frames, about every second."
3. **Pieces sheet** (480x320) and the **inline pieces list** (portrait, Square, 800x480).
4. **Save box.** Save as new files (default) / Replace original, with the summary ("3 new scenes, 2:41, about
   820 MB"). States: space short (dimmed, "<free> free, <need> needed."), locked (Replace dimmed).
5. **Replace original confirm** (the second ask).
6. **Progress dialog** for Edit and Merge: "Saving 2 of 3", bar, "630 MB of 1.4 GB, about 40 s left", Cancel.
7. **Leave question** on Esc with marks set (if O8 is yes).
8. **Options sheet with Edit and Merge** (eight rows for a movie) at 480x320, 320x480 and Square.
9. **Scenes in merge mode:** badges, dimmed rows with "Not available: ...", the strip with Cancel / Merge, at every
   class.
10. **Merge box** (name, length, size, the parts note; Keep / Delete / Cancel) and **the Delete originals confirm**.
11. **Notices:** done, failed, cancelled, disk, "The last edit was finished.", the locked-kept line.
12. **Scenes rows of results:** "scene_014 cut1", and " - Edited" / " - Merged" in the meta (if wanted).

### 7.2 Decisions for the owner (each with my recommendation; none is decided)

| # | Question | Rec (mine) |
|---|---|---|
| O1 | H.264 / MP4 cuts | Allow, snapped to key frames (about 1 s), with a note (2.4 A) |
| O2 | Names of the results | N1: `<source>-cutN`; Merge: a new number, the first scene's prefix, the time of the merge (5.1) |
| O3 | How the save runs | A modal progress dialog like Copy, going on while hidden (not a convert-queue job) |
| O4 | "Replace original asks twice" | The save box's choice plus one confirmation (Cassette); or two confirmations after the choice |
| O5 | Sound differences in Merge | Refuse (no sound with sound, different rates or channels); no silent fill for a silent scene |
| O6 | Dropping a middle piece in Edit | Not in this release; split twice and delete the piece afterwards |
| O7 | Keys | T Edit, M Merge in Scenes; on the Edit page Cassette's map (I, O, Enter, Tab, Space, S), Up / Down = ±10 s, `-` / `+` the volume; the progress dialog's Cancel on Enter or Esc as Copy |
| O8 | Esc on the Edit page with marks set | Ask "Leave without saving?" (Cassette does not ask) |
| O9 | Foreign files | Allowed when the probe finds a supported kind (1.3); refused otherwise |
| O10 | Tap rule in merge mode | One tap picks or drops (Cassette), unlike the Scenes list's two-tap rule |
| O11 | Merge result over the split size | Written in `_pN` parts by Split long scenes, said in the merge box |
| O12 | Edits of a time-lapse | Results keep the TIME-LAPSE mark with their own frame count |
| O13 | Shortest piece | One frame (H.264: one key-frame interval); no larger minimum |
| O14 | Crash safety | Cassette's model plus the commit file (roll forward after the commit) |
| O15 | Entry points | The options sheet and T / M in Scenes; T on the Playback page opens Edit at the current position (a key only, no new button) |
| O16 | Release | Edit and Merge as 0.8.0 after 0.7.0 is published (the plan's "0.4.0" number is taken) |
