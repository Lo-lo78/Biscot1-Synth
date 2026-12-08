# TEST31.49
- Physically remove Mix slices for Delete Slice and Ripple Delete, compact trace and automation timelines, reclaim removed data, remove the row when the last slice is deleted. Legacy ripple-only Mix regions are compacted during deletion. Silence remains non-destructive. Partial physical fragments are recaptured before changing the playlist. The cursor moves to the join or final remaining slice; edits reload the Mix.
- Monitoring metronome volume 0–1000%, default 100%; coherent 64-bit settings snapshot expanded to ten volume bits. High gain may clip. Export and host tempo tracking unchanged.
- Regression checks for physical deletion and metronome gain.
