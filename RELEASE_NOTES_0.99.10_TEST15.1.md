# Biscot1 Synth 0.99.10 TEST15.1

Windows CI repair: the TEST14 Filter Engine parameter appended to the synth catalog (ID 295, default Biscot) brought the count to 294. Update both SidAhdsrHoldTest and SynthOutputRoutingTest to assert the current count, the appended ID and its unchanged default. All existing behavioral assertions remain active. No runtime source, DSP, metadata, or host parameter changes.
