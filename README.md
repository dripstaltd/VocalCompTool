# Vocal Comp — swipe-comping for Mixcraft (and other DAWs)

Logic-style take lanes and swipe-comping for Mixcraft 9 (and other DAWs that lack a fluid take-folder workflow).

## Mixcraft 9 Recording Studio

1. Save the project with the backing on its own audio track and the takes in lanes on a second track.
2. Insert **Vocal Comp** (regular VST3) as the first effect on the vocal track. Click **Open MX9** and select the saved project.
3. Check **Vocal takes** and **Backing (preview only)**, then click **Load lanes**. No sends or highlighting are needed. Every occupied lane on the chosen track becomes one row.
4. Swipe to choose phrases. With Mixcraft stopped, use the editor's Play button for a preview with the locked backing. When Mixcraft plays, its backing track provides the music.
5. Click **Save to DAW**, then save the project in Mixcraft with **Ctrl+S**. The VST plays the comp directly on the vocal track. Bypass it to hear the originals. Export WAV if you want a separate vocal file starting at song time zero.

Until the first swipe the track passes through unchanged. After that, gaps in the comp play silence. Clearing the whole comp restores the original input.

Open MX9 reads a snapshot of the saved song. It does not read a live highlight. Reloading replaces the current comp. Keep the source recordings available for project recall. This reader targets constant-tempo Mixcraft 9 projects with ordinary audio clips. Playback uses clip positions, trims and lengths. Host effects, envelopes, stretching, loops and tempo changes are outside the import.

## Builds

| Product | Format | Role |
|---|---|---|
| **Vocal Comp** | Standalone `.exe` (+ VST3) | The comping editor |
| **Vocal Comp Link** | VST3 | Lives in the DAW: picks takes, opens Vocal Comp, brings the comp back in sync |
| **Vocal Comp ARA** | VST3 (ARA 2) | Melodyne-style: comps the DAW's own clips in place, no exporting |

## Vocal Comp ARA — comp without exporting (recommended if your DAW supports ARA 2)

Like Melodyne, Vocal Comp ARA reads the audio straight from the DAW's clips, so there are no
files to export, no folders to pick and nothing to drag back.

1. Record each take on its **own track**, lined up in time.
2. Put **Vocal Comp ARA** as the **first effect** on **every** take track (as an ARA extension, the
   same way you would add Melodyne). Every track carrying it becomes a take lane.
3. Open any instance's window — they all show the same comp (see the table below).
4. Just play the song: each track plays only its chosen bits, with crossfades, so the comp is
   heard in place against the rest of the mix.
5. Save the DAW project — the comp is stored inside it. To make a single comp file, bounce or freeze
   the take tracks together.

New clips you record later are filled into any gaps automatically (top track first).
The view zooms to fit your takes when it opens.

The line at the top of the window is a live helper: point at anything and it says what a click will do;
after every change it briefly says (in yellow) what just happened. Guide and Learn work the same as in
the other plug-ins.

| Action | How |
|---|---|
| Use a take for one bit | Point at the take (a box previews the bit), then click |
| Use a take for any part | Drag across the take (`Alt` = no snapping) |
| Hear a bit | Double-click it (plays from 1 s before), or **Play** / `Space` |
| Try every take for one line | `L` (or **Loop**) loops the bit at the playhead; then `1`–`9` or `Up` / `Down`; `L` again stops |
| Use take N at the playhead | `1`–`9` (the key is shown on each take) |
| Next / previous take at the playhead | `Down` / `Up` (skips takes with no singing there) |
| Jump between joins | `Left` / `Right` |
| Move a join | Drag where two colours meet in **Your comp** (`Alt` = no snapping) |
| Change / silence / loop a bit | Right-click it in **Your comp** (`Delete` silences the bit at the playhead) |
| Solo a take | **S** on the take, or `Shift` + its number; `Esc` stops solo (or the loop) |
| Move the playhead | Click or drag the ruler, or click **Your comp** |
| Undo / redo | `Ctrl+Z` / `Ctrl+Y` — hover **Undo** to see what it will undo |
| Start over | **Start Again** (undoable) |
| Fit / zoom / scroll | **Fit** or `F`; `+` / `-` or `Ctrl` + wheel; `Shift` + wheel |

Loop and Play use the DAW's transport through ARA. If the DAW doesn't let plug-ins control it,
the helper line says so — use the DAW's own transport instead.

## Getting help inside the plug-ins

Both Vocal Comp and Vocal Comp Link have two help buttons in the top-right corner:

- **Guide** starts a step-by-step tour. It dims the window, highlights one control at a time and explains it in plain words. Use **Next** / **Back** (or the arrow keys, Enter or Space) and **Esc** or **Skip tour** to stop. The tour starts by itself the first time each plug-in is opened.
- **Learn** (or **F1**) opens simple lessons, each with numbered steps and a tip. **Show me where** jumps into the tour at the control the lesson is about.

To see the automatic first-run tour again, delete the `help-*.seen` files in `%APPDATA%\BenjaAudio\Vocal Comp\`.

## Optional folder workflow with Vocal Comp Link

### One-time setup

1. Build (see below) — both VST3s are copied to `C:\Program Files\Common Files\VST3`.
2. Run `Vocal Comp.exe` once. It registers its location so Link can launch it
   (otherwise use **Locate Vocal Comp...** in Link).
3. Rescan plug-ins in Mixcraft.

### Each vocal part

1. **Export the backing**: in Mixcraft, mute the vocal tracks and mix down the song to WAV
   from the very start of the project. Save it into the takes folder (or anywhere).
2. Add an **empty audio track** and put **Vocal Comp Link** on it.
3. In Link:
   - **Choose Folder...** — the folder Mixcraft records your takes into. Files are listed newest first.
   - Click rows to tick the takes (filter by name if needed).
   - Click the mixdown row and **Set as Backing** (or **Choose...** for a file elsewhere).
   - **Takes start at** — the song time where the take files begin. Park Mixcraft's playhead
     at the start of the take clips and press **Use Playhead**, or type `1:23.500`, `83.5`, or `bar 17`.
     Tempo and time signature are read from Mixcraft automatically.
   - Name the session (e.g. `Lead Vocal`, `Harmony 1`) and press **Open in Vocal Comp**.
4. Comp in Vocal Comp (backing plays under the takes during preview), then press **Save to DAW**.
5. Back in Mixcraft, Link picks up the comp within a second:
   - **Play comp in sync** plays it on Link's track locked to the Mixcraft timeline, or
   - drag the comp from Link's drop zone onto a track **at 0:00** — the file is padded so
     its first sample is song start, so it lands in time.

Re-opening the same session from Link keeps your existing comp edit; takes you untick are removed.

Session files live in `<takes folder>\Vocal Comp\<name>.vcsession`, with the comp next to it as
`<name> - comp.wav`.

## Legacy Mixcraft external editor

Mixcraft may hand over only one file. For multi-lane comping use Open MX9 above. The following workflow depends on receiving every file.

1. In Mixcraft preferences, set the external editor to `Vocal Comp.exe`.
2. Put the backing (e.g. the song mix) on the **top lane** of the vocal track, above the takes.
3. **Save the Mixcraft project** — Vocal Comp reads clip positions and lanes from the saved `.mx9`.
4. Select the backing and all the takes, then right-click → **Edit in external editor** →
   **Edit A Copy Of The Sound** → **Edit**. The clip on the top lane becomes the backing (played
   under the takes, never comped); the rest are takes in Mixcraft's lane order, placed where
   their clips sit in the song. Without a saved project, the first file sent is the backing.
5. Comp, then **Save to DAW** — writes the comp over the copy of the **earliest take**, aligned to
   that clip's start. Close Vocal Comp so Mixcraft reloads the clip.

Each run of Vocal Comp starts a new comp, unless the first file sent belongs to the last one.
If no saved project is found next to the takes, they start at 0 and you can line them up by hand;
the backing lane's **Set...** and nudge buttons still work.

## Vocal Comp editor

| Action | How |
|---|---|
| Comp a phrase | Drag across a take lane |
| Switch the take under the playhead | `1`–`9`, or `Up` / `Down` |
| Delete the region under the playhead | `Delete` |
| Preview / stop | `Space` (or **Preview**) |
| Loop | `L` / **Loop**. The range comes from the last swipe, a clicked comp region, or a ruler drag |
| Audition one take raw | **S** on the lane |
| Move an edit point | Drag a boundary in the **Comp** lane |
| Change a region's take / delete | Right-click it in the **Comp** lane |
| Undo / redo | `Ctrl+Z` / `Ctrl+Y` |
| Snap to beats | **Snap** (needs a tempo; hold `Alt` to bypass) |
| Line up the backing | Backing lane `-10` / `+10` (Shift 1 ms, Ctrl 100 ms) or **Set...** |
| Zoom / pan | Mouse wheel / Shift + wheel |

The backing track is preview-only: it is never written into the comp, and when a host is playing
(VST3 mode) the host provides the backing instead.

If the take WAVs carry a BWF time reference, they are placed on the timeline automatically and the
song position is set from it.

**Export WAV** writes the comp padded to song start (identical to what **Save to DAW** sends to Link).

## How it compares

Comping features found in Logic (take folders), Pro Tools (playlists), Cubase (lanes),
Studio One (layers / take lanes) and Reaper (take lanes), and where Vocal Comp stands:

| Feature | Vocal Comp |
|---|---|
| Swipe comping on take lanes | ✓ |
| Comp heard against the rest of the song | ✓ backing lane (exported from the DAW) |
| Loop a phrase while choosing | ✓ |
| Audition a single take | ✓ |
| Keyboard take switching | ✓ |
| Drag comp edit points | ✓ comp lane |
| Bar / beat grid and snap | ✓ tempo read from the host |
| Undo / redo | ✓ |
| Comp returns to the timeline in place | ✓ via Link (song-aligned file) |
| Take alignment | ✓ cross-correlation auto-align + nudge |
| Multiple comp versions (A/B) | not yet |
| Take ratings / colour flags | colours only |
| Per-region gain and fade shapes | not yet (one global crossfade) |

## Build

```powershell
git clone https://github.com/dripstaltd/VocalCompTool.git
Set-Location VocalCompTool
cmake -B build -G "Visual Studio 16 2019" -A x64
cmake --build build --config Release
```

The ARA SDK 2.2.0 is downloaded automatically. Before shipping Vocal Comp ARA, replace the
placeholder `COMPANY_WEBSITE` in `CMakeLists.txt` (ARA hosts show it to users).

Unit tests:

```powershell
cmake --build build --config Release --target VocalCompTests
.\build\VocalCompTests_artefacts\Release\VocalCompTests.exe
```

## Project layout

```
VocalComp/
  Source/
    CompEngine.*              # takes, regions, backing, undo, render / export
    CompSession.h             # .vcsession hand-off shared with Link
    PluginProcessor.* / PluginEditor.*
    TakeLaneComponent.* / CompLaneComponent.* / BackingLaneComponent.*
    TimelineRuler.* / CompToolbar.* / GridPainter.h
    PluginEditorHelp.cpp      # tour steps + Learn lessons for the editor
    Help/                     # GuidedTour (spotlight walkthrough) + LearnPanel (lessons)
    MixcraftBridge.h          # parse launch command lines
    VocalCompStandalone.cpp   # single-instance external editor host
    Link/                     # Vocal Comp Link VST3 (LinkEditorHelp.cpp = its tour + lessons)
    ARA/                      # Vocal Comp ARA VST3: document controller, renderer, editor, CompRanges.h
  Tests/
    VocalCompTests.cpp
```
