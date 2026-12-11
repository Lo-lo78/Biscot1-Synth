# 0.99.10 TEST31.98 — HVSC Windows linker fix

Fix the TEST31.97 Windows link failure: the CI vcpkg triplet now matches the existing static MSVC CRT (/MT), and all HVSC consumers explicitly inherit bcrypt linkage. An early archive build and smoke test runs before the full plugin build. The Windows build and live HVSC download still require verification. No player, DSP, database or playlist logic changes.
