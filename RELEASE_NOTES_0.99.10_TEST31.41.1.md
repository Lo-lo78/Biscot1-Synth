# Biscot1 Synth 0.99.10 TEST31.41.1

CI-only correction: update the static live Compare regression to verify the two-bank checkpoint cache introduced in TEST31.41. The old assertion required a global checkpoint generation increment, which intentionally no longer occurs on F9. Keep checks for the live no-seek branch, position-preserving seek fallback, cache key isolation, and FX audition boundaries. No changes to the plugin C++ code, DSP, shortcuts or saved formats.

All 93 Python commands listed in the Windows workflow passed locally on Linux. Full Windows compilation remains unverified.
