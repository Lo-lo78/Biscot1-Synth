Biscot1 JSFX v2.38 is preserved unmodified as the user's audio-DSP reference.
LB-303's keyboard-accessibility, UI Automation, PresetManager and
PresetBrowser implementations were adapted into the VST3 editor; see LICENSE.md (AGPL-3.0-or-later). JUCE is a separate dependency
with its own license. No ReaPack index.xml or Git history is changed by this ZIP.

TEST14 additionally builds the bundled reSIDfp analog filter model and integrators from libsidplayfp 2.16.1, with integration changes for Biscot. Their original source copyright and GPL notices remain in ThirdParty/libsidplayfp. No full reSID synthesis engine is substituted for Biscot.

TEST15 integrates the SIDId V1.09 signature matcher and bundled configuration/information databases from Cadaver and contributors (Copyright (C) 2006-2026). The upstream source and full redistribution terms and disclaimer are retained in ThirdParty/SIDId/readme.txt and sidid.c. The binary package includes the SIDId license in its VST3 Resources directory. HVSC Songlengths and STIL are imported locally by the user, not bundled.
