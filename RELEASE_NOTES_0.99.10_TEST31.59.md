# Biscot1 0.99.10 TEST31.59

Shared SID Player code for the VST3 and portable standalone.

- First-level audio export menu: Stereo Mix (only stereo), Seven Stereo Outputs (only separate outputs), Stereo and Outputs (both). Folder layout, file naming, format and sample-rate submenus are unchanged from TEST31.58.
- Ctrl+I edits the currently selected completed slice's fade in/out instead of the global song fade. The dialog identifies the slice number and retains the four existing fade fields and keyboard traversal. In Global, the song fade dialog is unchanged.
- Slice fades default to zero duration and Linear, independently of Square parameter automation. Local and song fades multiply on the source clock, before the delay and hosted FX sends. Original playback bypasses them. Existing playlists without local fade data retain unity gain.
- Slice fades persist with playlist/workspace edits, export, settings clipboard and content clipboard. Structural Mix cropping retains the original fade domain. A newly confirmed fade is anchored to the current slice boundaries.

Verification: Linux C++ fade, slice content and playlist selection tests passed. A standalone native C64 build also passed the real SID offline fade/FX-tap parity checks at 44.1, 48 and 96 kHz, slice automation, trace/Mix and WAV/AIFF export regressions. Eight targeted source-level regression scripts passed. Windows VST3/standalone compilation and NVDA interaction remain to be verified.
