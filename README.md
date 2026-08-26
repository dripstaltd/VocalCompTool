# Vocal Comp — VST3 / Mixcraft swipe-comping

Logic-style take lanes and swipe-comping for Mixcraft 9 (and other DAWs that lack a fluid take-folder workflow).

## Recommended Mixcraft workflow (Edit in external editor)

Dragging clips from the Mixcraft timeline into a plug-in does **not** import audio — Mixcraft only moves the clips. Use Mixcraft’s external editor instead:

### 1. Point Mixcraft at Vocal Comp

In Mixcraft preferences, set **External editor** (or “Edit in external editor” app) to:

```
C:\Users\Benja\projects\audio-plugins\VocalComp\build\VocalComp_artefacts\Release\Standalone\Vocal Comp.exe
```

(Or copy that `.exe` somewhere permanent and point at the copy.)

### 2. Send each take

1. Select a vocal take clip in Mixcraft
2. Right-click → **Edit in external editor**
3. In the **Edit File** dialog, choose **Edit A Copy Of The Sound** (keeps your original safe)
4. Click **Edit** — Vocal Comp opens and imports that WAV as a lane
5. Repeat for every take — they all land in the **same** Vocal Comp window

### 3. Comp and return

1. Drag across a lane to swipe-select the winning phrases
2. Click **Save to Mixcraft** — writes the assembled vocal over the **first** file Mixcraft sent
3. Close Vocal Comp so Mixcraft can reload that clip

Status shows `Mixcraft linked` when a return file is set.

Prefer **Edit A Copy** for every take. Avoid **Edit Actual Sound** unless you intend to permanently replace that file.

## VST3 in Mixcraft (optional)

You can still load the **Vocal Comp** VST3 on an audio track for playback-in-sync after importing via the **Import Takes** button (file picker). Timeline drag-and-drop is not supported by Mixcraft’s plug-in host.

VST3 install path (auto-copied on Release build):

```
C:\Program Files\Common Files\VST3\Vocal Comp.vst3
```

## Build

```powershell
cd C:\Users\Benja\projects\audio-plugins\VocalComp
cmake -B build -G "Visual Studio 16 2019" -A x64
cmake --build build --config Release
```

## Project layout

```
VocalComp/
  Source/
    CompEngine.*
    PluginProcessor.* / PluginEditor.*
    TakeLaneComponent.* / TimelineRuler.* / CompToolbar.*
    MixcraftBridge.h          # parse Mixcraft-launched file paths
    VocalCompStandalone.cpp   # single-instance external editor host
```
