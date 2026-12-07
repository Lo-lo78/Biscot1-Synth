# 0.99.10 TEST31.44.1 — Square slice automation

- Square holds the Start value for the entire half-open slice. The End target is reached only at normalized time 1, never at the midpoint. This also applies to fixed-Square discrete parameters (Mute, Solo, routing, etc.).
- At the boundary the next slice takes precedence, or the global mix is restored; End does not persist beyond its own slice. A loop restarts from Start. Other curve shapes and the existing shared lane curve remain unchanged.
- Removed midpoint audio block splitting; retained normal slice boundary splitting and the 32-frame control update cap. The same evaluator is shared by real-time playback, scrub and offline export.
- Updated regression tests and both guides. No playlist format or sound engine changes.
