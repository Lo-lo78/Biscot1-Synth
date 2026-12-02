# TEST23.1 — SID Transport without the player panel

- Separate the player panel's visibility from the loaded SID's audio transport. DAW Play/Pause/Off, mix automation and navigation no longer require Alt+P to be open.
- Escape stops manual playback and keeps the SID loaded; a new automation edge or a new host playback pass can start it again. A held Play while the host is already running does not immediately undo Escape.
- The closed panel stays closed across automatic song selection and project restoration. With transport Off and no pending seek/advance, ordinary synth/Digi/fragment playback remains available.
- Keep normalized host values 0=Off, 0.5=Pause, 1=Play, all existing parameter IDs, fragment and playlist storage and sound DSP unchanged.
- Transport is block-based; playlist navigation/advancement still uses the message thread and is not guaranteed in offline rendering. Windows VST3 and REAPER host tests required.
