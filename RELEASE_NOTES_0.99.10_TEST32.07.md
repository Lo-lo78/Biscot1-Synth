# TEST32.07 — Sound Tracker performance mode

Select Tracker as the final MIDI Mode in Single or Dual SID. Select a Pattern slot (0–999), root note, transpose, retrigger, loop, speed, tempo sync, free BPM, OP target and sustain pedal. Play a MIDI note to trigger the pattern; the last held note determines its chromatic transposition. Retrigger Off keeps the running pattern during legato; portamento can smooth the transposition. Note Off releases the phrase when no keys remain. In Dual mode use SID 1's MIDI channel.

The existing Pattern format contains one generic note/operator lane and filter/LFO controls; all three/six oscillators participate in the performance. OP Target maps the generic operator parameter events to OP1, OP2, OP3 or All. Independent Song lanes are not imported. Explicit pattern automation takes precedence; other synth settings remain available. Patterns are stored in the existing tracker bank within the plug-in state. The original Song Editor and native player remain independent; hardware SID compilation is not part of this test.

Legacy MIDI Mode host parameter IDs/ranges remain unchanged; two appended mode flags implement the fourth UI choice. Switching off Tracker restores normal synth routing. No change to the original oscillator render body. This development build requires Windows compilation and audio/accessibility verification.
