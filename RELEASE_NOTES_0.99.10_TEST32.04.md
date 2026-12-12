# Biscot1 Synth 0.99.10 TEST32.04 — CI version guard fix

- Fix the stale TEST32.02 assertion in verify_dual_pan_controls.py, which stopped the TEST32.03 Windows workflow before compilation. Derive the development ID from the portable entry point and check the exact VST3 About label. All existing pan assertions remain intact.
- No functional C++ changes: only the two development build labels advance. The TEST32.03 playlist recovery, Undo and DSP remain unchanged.
- Windows compilation and the reported playlist recovery still require verification.
