VOCAL COMP 1.1.1  |  MIXCRAFT 9 RECORDING STUDIO  |  WINDOWS x64
================================================================

INSTALL OR UPDATE

1. Save your song. Close Mixcraft and other hosts using Vocal Comp.
2. Run Vocal-Comp-1.1.1-Windows-x64.msi. The installer needs administrator
   access. This build is unsigned.
3. Open 64-bit Mixcraft. Rescan effects if needed. Select Vocal Comp.
   The standard effect works on its own without Link or ARA.

The MSI installs the effect and guide at
  C:\Program Files\Common Files\VST3\Vocal Comp.vst3
  C:\Program Files\BenjaAudio\Vocal Comp\README.txt

Alternatively, extract the ZIP and copy the complete Vocal Comp.vst3 folder
into C:\Program Files\Common Files\VST3\. Keep Contents inside it. Use one
installation method. For MSI removal, close your host and uninstall Vocal
Comp VST3 in Windows Settings > Apps. Export your comp first if needed.

MAKE YOUR FIRST COMP

1. Keep music on one track. Record vocal takes in lanes on a second audio
   track. Save the .mx9 project.
2. Insert Vocal Comp first on the vocal track. Click Open MX9, open your
   saved song, pick the vocal and backing tracks and click Load lanes.
   Each occupied lane becomes one row. No sends or highlights are needed.
3. Stop Mixcraft. Click solo on a take, click a waveform and press Space
   to audition it with the music. Turn solo off to hear the comp.
4. Drag across a take to choose a phrase. Drag on another take to replace
   part of it. The comp row shows the result. Before your first swipe,
   Mixcraft plays the original input and preview plays the backing unless
   you solo a take. Once you start comping, gaps play silence.
5. Drag on the ruler to loop a phrase. Press Space and try swiping
   different takes while it repeats. Clear Loop removes the range.
6. Click Save to DAW, then save in Mixcraft with Ctrl+S. The VST plays
   the comp on the vocal track. Bypass it to compare with the originals.
   For a separate vocal WAV, use the disk icon. Place the export at
   song time zero. The music stays out of the vocal WAV.

CONTROLS

Click ruler, comp, backing or take   Set cue or seek during preview
Space or Play                       Start preview or stop at the cue
Drag ruler either way               Select a section and enable looping
L or loop icon                      Toggle range or loop song if none set
Esc                                 Clear the loop and exit solo
Right-click a comp block            Switch take, loop region or delete
Drag a comp edge                    Adjust a join
1-9                                 Change take in the current block
Up / Down                           Move the last swiped or clicked part to another take
Left / Right                        Jump to the previous or next boundary
Home / End                          Go to start or end
Transport double arrows             Skip five seconds
F or Fit                            Show the whole song
Wheel / Shift + wheel               Zoom at the pointer / pan in time
S / Alt while dragging              Toggle beat snap / temporarily bypass
Delete / Backspace                  Remove block at cursor
Ctrl+Z / Ctrl+Y                     Undo / redo a comp edit
F1 / Guide                          Open lessons / walk through controls

Use lane controls to mute, solo, shift, reset, recolour or remove a take.
Hold Shift for 1 ms nudges. Removing a take clears the undo history.
Crossfade adjusts joins. The backing is locked to MX9 timing. Its slider
and mute affect preview only. Click the tempo display for grid settings.

TROUBLESHOOTING

* If Space controls Mixcraft, stop it and click inside the editor timeline
  to focus it. The on-screen Play button also controls preview.
* If preview stalls, choose Preview through Windows default audio in the
  bottom bar. Check your default device and listening level first. This
  output may differ from Mixcraft's. Mixcraft playback takes priority.
* Open MX9 reads the saved project. Reloading replaces the current edit.
  Keep the original audio files available for recall. Import targets
  ordinary constant-tempo audio clips. It does not reproduce host effects,
  envelopes, stretching, source loops or tempo changes.
* If an update reports files in use, cancel it, save and close the host,
  then retry.

https://github.com/dripstaltd/VocalCompTool/releases/latest
