# 0.99.10 TEST32.06 — Concise slice speech and adjacent slice merge

- Ctrl+Alt+Left/Right: slice number in List, Start context and current parameter/value in Grid.
- Alt+Q/W: Start/End context with current parameter/value in Grid; Ctrl+Alt+I: full slice number, count, boundaries, loop and content mode.
- Ctrl+Alt+Shift+Left/Right: extend or contract contiguous slice selection (silent at gaps); Ctrl+H: merge into leftmost slice, retaining its automation lanes, curve domains and fades. No source audio is removed by the merge; no later lanes are retained. The loop retains its current state.
- Locked or Original items cannot be merged. Merging across distinct Mix trace source boundaries or between different content modes is rejected to preserve capture and ripple semantics. Selection is transient and not saved.
- Shared player implementation; no synth or tracker DSP, playlist schema or portable history changes.
