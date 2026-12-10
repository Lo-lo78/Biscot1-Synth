# 0.99.10 TEST31.62 — Experimental native SID transport index

- Reusable C64 seek snapshots, including CPU microstate, CIA, VIC, RAM, scheduler events and native SID state. No raw object or pointer serialization.
- One progressive scan in the existing worker; unchanged 4 KiB pages shared; independent random-access restoration. Adaptive spacing and a limit of 1536 anchors.
- Prioritize uncached distant seek destinations outside the session mutex. Retain the previous checkpoint mechanism as a fallback. Reuse earlier anchors for native slice-loop preparation.
- Reuse the base automation parameter snapshot instead of reading all parameters for every automation sub-block.
- Existing shortcut, export and playlist formats unchanged. TEST31.61 time-entry changes retained. Captured clips and Mix transport unchanged.
- Engine validation: 301 anchors for 60 s of the TestTone fixture in about 0.62 s; eight independent reference comparisons matched exactly, with eight restores plus 256 audio frames each taking about 2.8 ms total. Not an end-to-end Windows UI latency measurement.
- RAM-only index, invalidated on relevant machine configuration changes. Cold seeks, DSP warm-up, loop preparation and external FX can still incur latency. Full Windows VST3 and standalone compilation and practical testing remain necessary.
