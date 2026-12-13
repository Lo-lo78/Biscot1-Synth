# TEST32.08 — Direct Sound Tracker integration and CI correction

Remove the experimental OP Target, Tracker Retrigger and Tracker Sustain Pedal controls from the grid and host parameter list. IDs 3015, 3020, 3021 remain reserved. Apply compiled Pattern parameter IDs directly, as the existing Tracker preview does. Current generic OP events address Op1; the existing Pattern format still has one note/operator lane. All operators remain available for synthesis and unprogrammed parameters are independent. SID 1 Op1 Mode Trigger and Sustain Pedal control the shared phrase transport; the synth's individual portamento and envelope parameters are reused. The Song Editor and native player remain independent.

Fix the CI failure reported by verify_edit_shortcuts_focus_speech.py: retain the original value announcement branch and use a separate, equally guarded branch for the Pattern name. Forward Tab commits silently. Keep the legacy MIDI mode ranges and remaining parameter IDs unchanged.

Windows compilation, audio and NVDA validation remain necessary.
