# Biscot1 Synth 0.99.10 TEST31.40

- Preserve an unfinished slice Start during same-song slice navigation, boundary jumps and scrub.
- Pin the destination Start while a capture is pending so Ctrl+W closes the new slice at the exact shared boundary even while the audition loop advances.
- Keep existing slice automation unchanged and reject real overlaps without losing the pending Start.
- Add native regression cases for the navigation/capture sequence, including legacy sub-millisecond markers.
- Update both guides.
