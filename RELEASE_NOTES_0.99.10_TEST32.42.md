# TEST32.42 — Native C64 Tracker continuation, timeline seek and SID Fragment voices

Cumulative update from TEST32.41. Alt+Q presents Continue project first when a project exists, followed by Synth and Commodore 64. Enter selects and Escape cancels. Tab does not escape the selector or native tracker panels. Continue restores the last tracker view and chip. Successful SID/PRG export remembers its folder in the project state.

Native seek follows actual compiled timeline positions. Forward seek reuses the active emulator; rewind can reuse up to three parked full sessions. Cold backward seek still requires emulation from the beginning. Moving among steps while transport is active seeks to their timeline position; stopped navigation retains micro-audition and sets the position for subsequent playback. No changes to exported timing for seeking.

Native Song step parameter SID Fragment selects a captured fragment, source SID and source operator, mapped to the current destination operator. It is an alternative to Pattern. Source register traces are reduced to target video-frame states and compiled as real SID register writes, not audio. Pattern scheduling, transpose, speed and repeat apply. Shared filter and volume follow the Song filter owner; sync and ring depend on actual target neighbors. Static compatible edits are supported; sub-frame events, digitized samples, exact original analog state, non-forward playback and all DSP/modulation edits are not reproduced. 

Validation: 102 Python checks passed during development. Native C++ tests passed for voice routing, other voice/SID preservation, filter ownership, gate, timeline coordinates, 6510/reSIDfp playback and seek continuity. Windows GUI, end-to-end imported fragments and real hardware remain to be tested.
