# Biscot1 Synth 0.99.10 TEST11

- SID Player: 24 full C64 checkpoints, local half-second spacing, prioritized reverse/forward destination prefetch, faster worker duty cycle and reuse of partial prefetch on an urgent seek. No PCM caching or changes to the audible synthesis. Actual latency depends on preparation, CPU and tune; uncached jumps still require C64 execution. Higher background CPU and memory use is possible.
- Playlist: fixed Ctrl+A, Shift+Space, Shift+Up/Down, Ctrl+Delete and Delete keys in the SID list only. Independent transient row marks with Selected prefix; reversing Shift navigation contracts the current range. Explicit successful Save clears marks. Delete removes marked rows in one processor operation (otherwise current row), including locked tracks, without deleting managed SID files.
- Added standalone selection regression and expanded checkpoint tests. Windows build and NVDA behaviour require verification.
