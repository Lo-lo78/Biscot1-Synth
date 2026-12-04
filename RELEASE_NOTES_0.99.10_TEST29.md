# Biscot1 Synth 0.99.10 TEST29

Based on TEST28.2, including both Windows workflow test fixes.

- SID Player (Alt+P), Grid F2/F3/F4: Auto Ping Pong Pan, Auto Pan Curve, Envelope Ping Pong Pan, Envelope Pan Curve immediately after Pan. Independent controls per operator; zero defaults. Existing host parameter indices retained.
- Every rising SID Gate toggles the shared parity across the three operators (even if an operator is muted or its pan depth is zero). Same operator repeated triggers alternate. Native register order resolves simultaneous writes. No trigger from pitch or waveform changes alone. Each physical SID chip has its own three-operator parity.
- Auto curve zero gives immediate alternating pan; nonzero follows a triangle from center while held; freezes on Gate release. Curve speed follows source SID time. Envelope modulation uses the actual SID ADSR. Both affect dry, filter input and delay sends.
- Per-song persistence, Original/Compare, stereo/multitrack export and fragments use the same controls. BST5 trace saves event age/sign; BST1–BST4 remain readable with reconstructed initial pan state.
- Regression checks for gate parity, held motion, release, send audio, snapshot and export equivalence. Windows VST3 and NVDA still require testing.
