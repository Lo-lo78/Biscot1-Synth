# 0.99.10 TEST31.63 — Fast Original/Compare and Remember Position

- Two reusable native C64 snapshot timelines, retained and prewarmed for different Original/Compare pitch, noise and tempo settings. Equal keys share a timeline. Existing live-mixer comparison and FX audition reset remain.
- A third bounded RAM bank retains one previously visited native SID configuration. Cross-generation reuse requires matching complete file bytes, subsong, sample rate and machine controls. No disk cache or playlist format change.
- Ctrl+Alt+P no longer serializes slice automation or flushes completed captures on the key press. It updates position metadata, leaving normal timer/save and recall behavior intact. The shortcut avoids an unnecessary synchronous grid refresh.
- Seek worker defers seek work while a new playlist row is installing its own mix.
- Native C++ tests: twelve alternations between distinct pitch/tempo configurations and a generation rebind matched independent reference audio. Existing random-access and digital equivalence checks passed.
- Full Windows VST3/standalone build, NVDA and actual end-to-end F9/recall latency still need verification. First-time indexing, changes of machine settings and VST FX latency/reset costs remain.
