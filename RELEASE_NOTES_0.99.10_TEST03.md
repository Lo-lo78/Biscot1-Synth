# 0.99.10 TEST03

- SID Player F6: Filter Input and Filter Output gains, -24 to +24 dB, neutral by default; existing routing ID unchanged. Appended host parameters preserve previous indices. Applies to native player, trace playback and offline renders.
- Successful capture opens the fragment list on the current newly captured item (or last new item).
- Empty fragment library does not open; empty Digi library offers direct import. Unmapped libraries hide Grid/Value/Edit until at least one valid mapping exists.
- Original, Low and High Key all accept played MIDI notes in Digi and Fragments.
- Tracker and existing DSP calibration unchanged at neutral gain.
- Native C++ tests and Python source checks; Windows VST3/NVDA still require host testing.
