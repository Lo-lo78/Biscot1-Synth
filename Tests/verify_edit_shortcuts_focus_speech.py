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
# TEST32.28: two-control value editor, both exit keys commit, Tab is silent.
assert 'if(code==juce::KeyPress::escapeKey||code==juce::KeyPress::returnKey||code==juce::KeyPress::tabKey)' in s
assert 'if(!commitEdit(code!=juce::KeyPress::tabKey))return true;' in s
assert 'focus(code==juce::KeyPress::tabKey?Control::value:Control::grid,true);' in s
assert 'else enterEdit();' in s
assert 'else editShortcuts.grabKeyboardFocus();' in s
assert 'else{owner.focus(Control::grid);const auto hint=owner.shortcutSettings.hint("grid");' in s
assert 'grid.setDescription({});edit.setDescription({});' in s
assert 'owner.announce(*this,owner.labelFor(owner.selected))' in s
assert 'edit.setTabKeyUsedAsCharacter(false)' in s
assert 'hostClose.setWantsKeyboardFocus(false);hostClose.setAccessible(false);' in s
print('OK: bidirectional Value/Edit cycle, silent Tab commit, labelled choices, transient Grid shortcut and synth two-control Tab')
