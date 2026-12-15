# TEST32.37 — Independent C64 Pattern banks

- In C64 Dual SID, F1 Pattern and F2 Song now select the same chip using Alt+H. Each SID has an independent Pattern bank; the current Pattern number is retained across chip changes. Existing TEST32.36 shared banks are copied to both chips on first load, preserving prior Song references. New presets store both banks.
- In F1, Ctrl+Shift+C copies the complete Pattern, Ctrl+Shift+V replaces the destination Pattern contents (undoable), including steps, modulation cells, length, repeats, speeds and transpositions. The destination MIDI key assignment is preserved. The clipboard is independent of normal cell and step copy and cannot transfer between Synth and Commodore 64 modes. Legacy full-Pattern copy shortcuts remain.
- The C64 compiler and preview resolve Pattern references against the respective chip bank.
- Windows and NVDA validation remain required.
