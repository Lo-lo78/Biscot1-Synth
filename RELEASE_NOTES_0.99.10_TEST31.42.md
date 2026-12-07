# Biscot1 Synth 0.99.10 TEST31.42

Based on TEST31.41.1. Player operator gain reaches 400% on every chip; initial gain remains 100%. Direct navigation between the three operator pages preserves the selected parameter (including its curve row in slice editing). The player F7 FX grid uses five logical columns, Delay plus four hosted slots; standard keyboard and mouse use the same boundaries.

Player Digi Volume with either Biscot engine is calibrated by a factor of 20: 100 now equals the former 2000, for live playback, prepared slice loops and playlist WAV export. reSIDfp and the DG Tune sampler/capture remain unchanged. Raw parameter IDs and values are unchanged; previously compensated player Digi values may need to be divided by 20. The expanded operator gain range changes normalized host automation scaling. Excess gain can clip.

6581 Dirtier uses a darker cutoff table measured against the bundled reSIDfp Dark curve (PAL clock, 96 kHz, one routed voice, maximum resonance); no replacement of the Biscot signal path, resonance, saturation or filter topology. Reference BP centres around 222, 824, 5881, 12908 and 16775 Hz at registers 0, 512, 1024, 1536 and 2047. This is a darker reference, not a physical R4 measurement. 8580 and reSIDfp engines are unchanged.

Added standalone regression for operator range/focus, five-column navigation in global and slice mode, Digi calibration, and updated the 6581 numeric regression. Windows/NVDA and listening checks remain necessary.
