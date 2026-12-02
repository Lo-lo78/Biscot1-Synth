# Native SID TEST23.2

- Exclusive Song Tracker and SID Player transport ownership during Play and Pause; Stop/Off releases ownership. Idle simultaneous requests favour Song.
- Audio-block arbitration is independent of editor visibility; reject the other transport and reset the conflicting host parameter on the message thread.
- SID grid and slider restored to Off/Pause/Play, retaining normalized host values 0/.5/1 and parameter IDs.
- No changes to the synthesis, Digi sampler, or SID fragment capture algorithms.
