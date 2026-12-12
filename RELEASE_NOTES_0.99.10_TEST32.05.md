# 0.99.10 TEST32.05 — Extended filter gains and read-only slice listening

- Filter Input and Filter Output: -36 to +36 dB throughout the synth (Single and Dual), tracker and SID player (all chip banks). Same IDs, increments, and 0 dB default. Updated both cached and reference DSP gain clamps. Absolute values in saved presets/playlist automation retain their meaning; check host-normalized envelopes after this range expansion.
- Alt+L opens/focuses the parameter grid without toggling back to the list. Ctrl+G returns to the list. Locked songs hide and disable the parameter grid and retain read-only FX protections.
- Alt+G toggles ordinary SID song Global/Slice contexts without opening the grid; speaks the current parameter/value when unlocked. Locked songs use context-only announcements. Mix has no global musical context.
- Ctrl+Alt+Left/Right navigates existing slices in locked and unlocked songs; preserves the current loop state. Ctrl+L controls loop independently. With loop Off, ordinary saved automation and fades still play. Global or whole-song scrub exits the slice loop. Marker data and editing restrictions are preserved.
- Shared player UI/processor changes apply to VST3 and portable. No changes to the SID source-recovery code or Undo engine.

Tests: extended SidSliceContentTest and read-only/portable structural regression tests. Windows build and NVDA behavior still need host verification.
