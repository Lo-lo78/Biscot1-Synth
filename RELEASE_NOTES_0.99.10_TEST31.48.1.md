# Biscot1 Synth 0.99.10 TEST31.48.1

CI-only correction: the Windows Release build of TEST31.48 succeeded, but `BiscotShortcutSettingsTest` failed at lines 96–97 because an older disjoint-scope conflict test still treated Ctrl+J as unassigned. Ctrl+J has been the precise-position command since TEST31.47.

The regression now verifies that Ctrl+J remains assigned to precise seeking and rejects conflicting changes, then uses the unassigned Ctrl+U chord to exercise legitimate sharing between player-area and grid scopes and rejection of a conflicting common command. No production source, shortcut defaults, workflow, DSP or metronome behavior changed.

