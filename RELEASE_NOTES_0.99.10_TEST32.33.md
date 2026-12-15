# TEST32.33 – SID Fragment subdivision and arrangement

Alt+S, Global F1: Subslice Division (Manual, 2–32 even parts). Each division keeps its immutable arrangement and local automation while the project remains open; only the active arrangement is serialized. Alt+G recalls the selected subslice. Ctrl+C copies the current subslice. Ctrl+X offers Leave silence or Join edges. Ctrl+V offers Insert or Overwrite, at the selected Start (Alt+Q) or End (Alt+W). Ctrl+Shift+Left/Right moves the selected subslice before/after its neighbour. Ctrl+Alt+Backspace removes it with the same silence/join choice. The original whole-fragment clipboard remains separate.

Arrangement operates on all chips together, with autonomous SID register snapshots at joins and no stored PCM. Cross-fragment paste requires matching SID clock and chip count. Loops and local automation follow the copied interval. A new division is based on the currently active trace; previously used divisions recall their own trace and markers. Saved presets store the active division only; transient inactive branches remain in memory until the project is reloaded. All/Edit consolidation and individual operator arrangement are not part of this test.

The TEST32.32 host-tempo continuity fix is retained. The complete Windows VST3 and portable player build, NVDA interaction and listening tests are still required.
