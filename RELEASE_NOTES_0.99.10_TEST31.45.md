# Biscot1 Synth 0.99.10 TEST31.45

- Explicit slice navigation uses the selected index independently of transport and loop state. Global/end-boundary navigation and pending capture retain their existing behavior.
- Navigation pins Slice Start in the grid; a positioned stop with loop disabled retains explicit editing context.
- Ctrl+C prioritizes the selected synthetic slice from List and Grid; Global copies the song. List paste dispatches by clipboard type. FX and native text clipboard behavior is unchanged.
- Added regression checks for stopped/loop-off navigation, silent edges and contextual copying.
