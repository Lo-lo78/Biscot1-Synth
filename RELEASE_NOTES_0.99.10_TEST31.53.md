# Biscot1 0.99.10 TEST31.53

- Shared player: separate single and multi playlist dialogs, new .biscot-sidmultiplaylist extension and SIDPlayer/MultiPlaylists folder; legacy .biscot-sidset accepted. Ctrl+Alt+O opens groups, Ctrl+Alt+Shift+S saves all lists.
- Shared player: playlist and information first in the tab order, followed by open/save/export controls and Database. Grid hidden at startup, Alt+L toggles it, Escape returns to the list. Alt+P returns to synth in the plugin. Rewind is Ctrl+Alt+Space.
- Portable only: workspace Undo/Redo on Ctrl+Z/Ctrl+Shift+Z, 24 snapshots in RAM; normal exit saves private Settings/LastSession.xml and startup restores the stopped workspace, including unsaved edits and per-song cursors. No named playlist is implicitly overwritten. VST3 host undo forwarding remains unchanged.
- Shortcut catalog and migration, C++ regression fixtures and workflow structural checks updated. No audio engine changes. Windows/JUCE compilation and NVDA runtime verification required.
