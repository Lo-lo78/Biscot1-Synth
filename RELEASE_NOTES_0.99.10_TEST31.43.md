# Biscot1 Synth 0.99.10 TEST31.43

Experimental autonomous synthetic slices, based on TEST31.42. Reuses Alt+S SID state/register capture for one, two or three chips. A standalone playlist row embeds the trace group, mix and slice automation without a C64 executable, PCM or external SID dependency. Alt+F VST3 slots and delay history are excluded. Ctrl+C captures in the grid, Ctrl+V appends to the active list, Ctrl+X safely removes a prepared original marker. Native prepared slices retain a bounded RAM cache; captured rows use trace seeking/checkpoints and support Alt+S recapture and existing per-row audio export. Explicit saves embed clips; no autosave.

Limitations: 32 MiB trace group, 64 MiB playlist/set file. Existing row transport, not a new sample-accurate gapless engine or an in-row montage editor. Analog history is approximate as in Alt+S. Windows/JUCE compilation, NVDA, actual playlist persistence and end-to-end rendering in REAPER need validation.

Validation: 94 Python source checks and six independent C++ tests (trace, fragment, slice automation, offline render, playlist export and multi-SID digi). New tests exercise deterministic restart, seeking, recapture and real 1/2/3-SID source traces.
