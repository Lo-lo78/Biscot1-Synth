# Native SID TEST31 — Seven stereo pairs

- Append optional stereo bus 13/14; all existing output choices extend to the new destination without changing raw values or defaults.
- Exclusive SID routing: feed the delay from all dry logical buses (including disabled host outputs), return wet only to the assigned pair. Shared live/fragment/offline wet routing.
- Multitrack export still writes six source files, now with the isolated wet return on bus 13/14 and silent Main.
- Synth and Digi routing also support 13/14; legacy duplicated mode unchanged.
- Existing BST1 captures remain readable; BST2 adds output-stage state for 13/14.
- Existing normalized routing automation may need correction in the host (six to seven choices). No other parameter IDs or ranges changed.
