"""Regression for the VST3 build failure C2065/C2039 in TEST32.76."""
from pathlib import Path
import re
root=Path(__file__).resolve().parents[1]
panel=(root/'Source/SidPlayerPanel.h').read_text(encoding='utf-8')
declarations=panel.split('public:\n std::function<void()> onClose,onHostClose,onOpenTracker;',1)[1].split('std::function<void(int)> onOpenSampler;',1)[0]
shared=declarations.split('#if defined(BISCOT_PORTABLE_PLAYER)',1)[0]
portable=declarations.split('#if defined(BISCOT_PORTABLE_PLAYER)',1)[1].split('#endif',1)[0]
for member in ('onShortcutEdit','onMenuAbout','onShortcutFile'):
    assert re.search(r'\b'+member+r'\b',shared), f'{member} is not available in VST3'
    assert not re.search(r'\b'+member+r'\b',portable)
    assert f'sidPanel->{member}=' in (root/'Source/PluginEditor.cpp').read_text(encoding='utf-8')
    assert f'panel.{member}=' in (root/'Source/PortablePlayerMain.cpp').read_text(encoding='utf-8')
for member in ('onAudioSettings','onHistoryCheckpoint','onHistoryUndo'):
    assert re.search(r'\b'+member+r'\b',portable) and not re.search(r'\b'+member+r'\b',shared)
print('Shared menu callbacks and portable-only hooks are separated correctly.')
