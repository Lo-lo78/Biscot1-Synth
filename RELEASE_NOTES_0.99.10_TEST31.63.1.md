# 0.99.10 TEST31.63.1 — Windows SDK macro compatibility

- Fix MSVC C2513/C2059/C2143 in the SID seek worker: rename the local `near` variable to `warmupTargetFrame` to avoid the Windows SDK legacy `near` macro. No change to scheduling, snapshot indexes, audio processing or Remember Position.
- Windows VST3/standalone compilation and live latency still require verification.
