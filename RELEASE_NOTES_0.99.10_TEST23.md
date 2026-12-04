# 0.99.10 TEST23 — faster reverse seek

Based on TEST22. Standalone SID Player; no playlist MIDI or host timeline synchronization.

- Increase historical RAM anchors from 24 to 48, retaining the 48 local checkpoints. Prioritize a ladder of consecutive reverse destinations; accept usable earlier checkpoints while playing to reduce repeated builds.
- One extra asynchronous archive scan lane process-wide on systems with at least four logical CPUs. It is independent of the audio lock, duty-cycle limited, cancels obsolete generation/rate/tempo/pitch work and pauses during explicit seeks. Single-worker fallback. Explicit seek work uses a slightly longer processing slice.
- Event-driven silent hard-sync oscillator scan (including raw oscillator, noise, envelopes and simultaneous sync suppression); per-cycle fallback for short intervals or extreme increments. Correct silent Digi hold timeout over long intervals. Normal audio synthesis path unchanged.
- No disk cache, PCM prerender, additional parameters or changes to slice/playlist navigation.

Local verification: 20,000 randomized register intervals, 2,000 long hard-sync intervals, parallel lane completion/exclusion/cancellation, native C64 seek, continuous audio across fixed/irregular blocks on four supplied SID files at 44.1/48/96 kHz (14 outputs), and 82 static workflow scripts. Isolated hard-sync scan benchmark: 20 million cycles in ~5 ms versus ~276 ms in TEST22; this is not the full C64 speedup. A prepared native checkpoint still needs DSP warm-up. Complex cold seeks remain expensive. Additional RAM and background CPU required. Windows VST3 build and host/NVDA latency not verified.
