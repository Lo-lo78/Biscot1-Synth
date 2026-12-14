from pathlib import Path
root = Path(__file__).resolve().parents[1]
s = (root / 'Source/PluginEditor.cpp').read_text(encoding='utf-8')
h = (root / 'Source/PluginEditor.h').read_text(encoding='utf-8')
assert 'void setValue(double, bool announceChange=true);' in h
assert 'bool commitEdit(bool announceChange=true);' in h
setter = s.split('void BiscotEditor::setValue(double x,bool announceChange){',1)[1].split('void BiscotEditor::adjustValue(',1)[0]
assert 'p->setValueNotifyingHost' in setter
assert 'refreshLabels(false);' in setter
assert 'if(announceChange)announce(grid,currentIndex()==275?proc.digiNoteLabel():formatValue(currentIndex()));' in setter
assert 'if(announceChange&&currentIndex()==soundTrackerPattern)announce(grid,soundTrackerPatternLabel());' in setter
commit = s.split('bool BiscotEditor::commitEdit(bool announceChange){',1)[1].split('void BiscotEditor::cancelEdit()',1)[0]
assert 'setValue(n,announceChange);return true;' in commit
assert "setValue(text.replaceCharacter(',','.').getDoubleValue(),announceChange);return true;" in commit
assert 'announce(edit,"Invalid numeric value");return false;' in commit
assert 'const bool goingToShortcuts=code==juce::KeyPress::tabKey && !m.isShiftDown()&&!samplerPage();' in s
assert 'if(!commitEdit(code!=juce::KeyPress::tabKey))return true;\n   if(goingToShortcuts)editShortcuts.grabKeyboardFocus();' in s
assert 'else focus(code==juce::KeyPress::tabKey && m.isShiftDown()?Control::value:Control::grid,true);' in s
print('OK: forward Tab commits both value types silently; validation and other announcements preserved')

# Value/Edit are reached explicitly; ordinary synth Tab skips both.
assert 'else if(m.isShiftDown())hostClose.grabKeyboardFocus();else editShortcuts.grabKeyboardFocus();' in s
assert 'else if(m.isShiftDown())focus(Control::grid);else enterEdit();' in s
assert 'edit.setTabKeyUsedAsCharacter(false)' in s
