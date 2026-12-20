# Biscot1 Synth 0.99.10 — TEST32.76 — 21 December 2026

Shared source for VST3 and the portable Player.

## Tracker
- New C64 project: Game – Raster (fixed 1x) or Music – CIA (fixed 1–4x). Music 1x is CIA, not VBI. Engine Speed is chosen before writing frame cells and is read-only afterwards. Existing projects map 1x to Game and 2–4x to Music.
- Same musical BPM; local SID Table, Pattern and Song Speed stay independent. The musical standalone PRG blanks the screen and disables sprites/VIC interrupts, while the SID init leaves video registers alone.
- Fast export adds a candidate with independent per-operator streams, exact shared immutable blocks, orders and packet data, and an ordered filter/tail stream. An optional dense phase candidate shares identical register histories; Gate and TEST remain literal. Different operators/sections keep independent cursors and mutable counters. No audio approximation. Select only when it is smaller, fits the RAM/cycle budget and the emulator verifies the exact ordered SID writes. Keep the existing backend otherwise.
- New candidates prefer peak/mean budgets of 10%/5% (Game), 40%/25% (Music), relative to the engine tick. Game never adopts an operator-sharing candidate with a worse measured peak. These are selection preferences, not guaranteed maximum CPU for every possible arrangement or the Compact profile.
- Actual PAL music 2x reference: 12,006 bytes, mean 9.5114%, peak 20.4009%, 33,675 ordered writes verified. TEST32.75 reference: 11,992 bytes, peak 20.39%. The +14 bytes are the standalone video setup. The alternate candidate may not win on every song.

## Player and tracker UI
- Ctrl+Tab / Ctrl+Shift+Tab wrap and announce only the playlist number and name.
- Ctrl+Alt+L locks/unlocks. Ctrl+Alt+S saves the current Multi Playlist; Ctrl+Alt+Shift+S saves as a new set. Old default lock binding migrated without overriding existing custom assignments.
- Explorer SID tab remains a single temporary workspace; incoming files append and play immediately. Saving a single list exports a copy and does not turn the Explorer tab into a linked personal playlist. Closing Explorer discards it; session state is otherwise remembered.
- Menus: Alt+Shift+F opens File, Alt+Shift+M opens all menu headings (unless custom bindings already use these chords). Current configured shortcuts are shown in the menu labels. Player's normal Tab cycle is list / grid when open; explicit Value/Edit still works. Tracker retains its workspace controls. Edit, Save and Load Shortcuts available in menus.
- Portable tracker: Project > MIDI note input selects a device or Off. Positive Note On enters a note in the F1 Table; Step Recording advances normally. No device input is routed to the portable SID playback engine or to F2/F3. F2 MIDI trigger assignment is hidden in the portable build; VST3 behavior unchanged.

## Verification
Local Linux C++ with bundled libsidplayfp/reSIDfp: full CIA/VIC/6510 model boot of emitted PRG, PSID playback and exact seek checkpoints, PAL/NTSC 1–4x Music, Game Raster, dual SID 4x, independent exact streams and phase maps. See Docs/TEST32.76_NATIVE_VERIFICATION.txt. 107 static source guards and the playlist cyclic-order C++ test passed.
Windows VST3 and portable GUI builds, real MIDI hardware, Screen Reader/NVDA menu and focus operation require the GitHub Windows build and user validation. No binary is included.
