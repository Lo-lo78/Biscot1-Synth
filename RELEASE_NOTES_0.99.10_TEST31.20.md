# Biscot1 Synth 0.99.10 TEST31.20

- Restore Escape to close the synth editor; preserve nested dialog and SID player Escape behavior.
- Defer exact player focus restoration until the host window is active; retain FX slot/control, grid and player focus across editor recreation.
- Store trailing pause in signed 64-bit milliseconds, parse decimal seconds without the former two-second clamp, and retain the last effective routing throughout the export tail.
- Ctrl+P alias in the Player area when unassigned; existing Alt+P remains editable.
- Keep continuous live FX processing and explicit playlist saving. Windows REAPER/NVDA verification remains necessary.
