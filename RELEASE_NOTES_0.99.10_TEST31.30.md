# Biscot1 Synth 0.99.10 TEST31.30

- Preserve the captured editing position on single and numeric Slice Start/End confirmation, clamped to the new playable interval.
- Set local slice scrub to 200 ms without changing general transport or grid shortcuts.
- Reuse bounded RAM-only register-sequencer checkpoints for backwards and forwards slice seeks at normal playback speed; restore all SID chips and invalidate on mix, automation, source and tempo changes.
- Skip unnecessary multi-chip stem summing during silent seek renders.
- Keep the existing native seek fallback when a trace or nearby checkpoint is unavailable.
