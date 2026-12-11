# Biscot1 Synth 0.99.10 TEST31.91

## SID Player exact digital clock phase 4

Skip unused Hard Sync edge calculations for short non-sync intervals. Jump integral sample phases directly between frame boundaries when exact; preserve the original order of nonzero DAC additions and use the original loop for fractional phases. No digital clock is skipped. Synth and tracker unchanged.

Windows build and REAPER CPU measurements remain to be verified.
