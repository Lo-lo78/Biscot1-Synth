# Biscot1 Synth 0.99.10 TEST31.7

SID Player only (Alt+P): make the selected slice's automation discoverable in every audio page, independently of the global/local value mode. Previous builds only expanded the grid in Start/End mode. The normal grid remains unchanged when no slice is selected.

- F2–F8 include adjacent Automation Curve rows for every eligible parameter, including F5 Digi and F6 Filter on all SID chips. Curves announce Active/Not set and the slice number.
- Alt+Q and Alt+W still edit the selected slice's Start and End values. Alt+G selects global values without hiding the selected slice's curves. Curve edits in Global affect only the selected slice; Shift+Backspace on a curve removes that lane.
- No new shortcuts, change to Standard/Keyboard navigation, synth parameter IDs, DSP or playlist format.
- Standalone numerical tests exercise Digi and Filter lanes across all three chips; actual native SID render tests verify local gain changes and global restoration at 44.1, 48 and 96 kHz. Digi output has a natural DC-blocker tail; the test measures after that tail has decayed. Source-level UI checks do not substitute for Windows/NVDA runtime testing.
