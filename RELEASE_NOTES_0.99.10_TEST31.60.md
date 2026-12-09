# 0.99.10 TEST31.60

- Fix stale GitHub Actions source assertions for the shared export-mode mapping and slice-fade render arguments. Update shortcut regression counts.
- Shift+A splits an explicitly selected completed slice at the manual scrub/playback cursor in both players. Select the right part, preserve cropped automation and fade domains, retain source content and invalidate transient traces. Reject short or invalid splits and unfinished captures without changing the markers.
- Keep inherited fade offsets when confirming unchanged local fade fields.
- Add executable regression checks for all seven curve shapes, discrete lanes, overlapping fades, repeated splits, boundary protection and ripple duration.
