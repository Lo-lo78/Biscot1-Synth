# Biscot1 Synth 0.99.10 TEST31.34

- F9 now explicitly resets the hosted VST3 DSP at both audition transitions, under the rack lock on the editor/message thread. Reset effectiveness depends on the hosted plugin implementation.
- Clear the built-in SID delay and the rack dry, Delta, send and content histories at the audition boundary. Retain the current rack latency, saved parameters, slot topology, bypass and Delta flags. Lookahead refills with the new audition's source; a short latency-length silence is possible.
- Original continues to clock each effect with independent zero input, discarding all wet output. Compare resumes the configured rack without intentionally retaining previous tails.
- Normal transport Stop/Pause/seek and offline rendering are unchanged. No filter or pan changes.
- Extend the existing shared-controls regression and numeric dry-history tests.
