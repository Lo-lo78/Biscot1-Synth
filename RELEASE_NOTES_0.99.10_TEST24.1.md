# Biscot1 Synth 0.99.10 TEST24.1

Based on TEST24. No changes to plugin source, DSP, playlist behavior, or default keyboard assignments.

- Update the shortcut editor group count from 54 to 56 for the SID player, reflecting the new Compare and Infinite commands.
- Verify F9 is assigned to Original/Compare and rejected as a conflicting page shortcut in the default configuration.
- Use free F10 for the page remapping persistence test, checking both player scopes and the restored F9/Ctrl+M bindings. This remapping is only in the test.

Local validation: reproduced all four original failures using a minimal JUCE compatibility shim and libxml2 XML serialization; corrected shortcut test returns zero failures with and without native SID support. Native SID player grid and shortcut accessibility static checks pass. Full JUCE Windows workflow not rerun locally.
