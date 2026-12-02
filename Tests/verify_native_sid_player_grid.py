"""Source-level UI wiring checks; not a runtime NVDA test."""
from pathlib import Path
r=Path(__file__).resolve().parents[1]
s=(r/'Source/SidPlayerPanel.h').read_text(encoding='utf-8')
e=(r/'Source/PluginEditor.cpp').read_text(encoding='utf-8')
for token in ['struct Grid final : juce::ComboBox','struct Value final : juce::Slider','struct Edit final : juce::TextEditor','rowsPerColumn=8','if(n==selected)return','if(n<1||n>8||n==page)return','code==K::tabKey&&ctrl&&!alt','code==\'O\'&&m==shortcuts::ctrl','code==\'G\'&&m==shortcuts::ctrl','code==K::spaceKey','shortcuts::ctrl|shortcuts::alt','shortcuts::ctrl|shortcuts::shift','proc.toggleReaperEnvelopeActive(p)','moveGrid(-1,0)','moveGrid(1,0)','moveGrid(0,-1)','moveGrid(0,1)','grid.setSelectedId(n+1,juce::dontSendNotification)','if(onClose)onClose()','proc.stopNativeSid()','proc.setNativeSidPlaying(false)','proc.setNativeSidPlaying(true)']:
    assert token in s, token
assert 'sidPanel->isAutomationShortcut=' in e
assert 'std::array<juce::TextButton,sidPlayerParameters.size()>' not in s
assert 'sidPanel->setVisible(false);showSynthWidgets(true)' in e
assert 'proc.leaveSidMode();sidPanel->setVisible(false)' in e
assert 'unloadButton' not in s
assert 'struct PlaylistList final : juce::ListBox' in s
assert 'canSelectMultipleItems' in s
assert 'returnFocus->grabKeyboardFocus()' in s
assert 'code==K::deleteKey' in s
print('OK: SID player grid controls, section boundaries, transport and automation wiring')

for token in ['lengthMode.addItem("Manual",2)', 'beginDurationEdit(&playlist)', 'beginDurationEdit(&songs)', 'finishDurationEdit(true)', 'finishDurationEdit(false)', 'durationReturn->grabKeyboardFocus()', 'proc.sidSubsongLength(i)', 'proc.setSidManualLength(ms)']:
    assert token in s, token
p=(r/'Source/PluginProcessor.cpp').read_text(encoding='utf-8')
for token in ['Songlengths_User.tsv', 'cacheSidEntryLengths', 'createMD5New(key)', 'entry.setProperty("startSong"', 'rec.manual=ms', 'effectiveSidLength(personalSidLengths', 'entry.setProperty("md5"']:
    assert token in p, token
print('OK: personal song lengths and manual edit routing')
