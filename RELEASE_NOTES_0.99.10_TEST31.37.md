# Biscot1 Synth 0.99.10 TEST31.37

- Delete in Player FX removes the current slot, with playlist deletion blocked at both dispatch layers. Migrate the previous default.
- Recall the active slice, edit context and loop independently for each song; Global remains unchanged. Recall seeks to slice Start without starting stopped transport.
- Use denser 50 ms trace checkpoints and reuse the base mix in the existing seek worker.
- Add recall and FX shortcut regression tests; update both guides.
