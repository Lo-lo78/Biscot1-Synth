"""Check editor/peer boundaries, modal cancellation and FX large-step wiring."""
from pathlib import Path
root=Path(__file__).resolve().parents[1]
read=lambda name:(root/'Source'/name).read_text(encoding='utf-8')
editor=read('PluginEditor.cpp'); header=read('EditorKeyboardBoundary.h'); panel=read('SidPlayerPanel.h'); fx=read('SidPlayerFxPanel.h')
assert 'return finishEditorKey(*this,key,dispatchEditorKey(key));' in editor
assert 'if(handled)return true;' in header and 'if(isPlainEscape(key))return false;' in header
assert 'handleUnhandledTab(boundary,key);\n return true;' in header
assert 'boundary.isParentOf(focused)' in header and 'moveKeyboardFocusToSibling(!modifiers.isShiftDown())' in header
assert 'if(shortcuts::isHostUndoKey(key)){' in editor and 'reaperUndoSubclass' in editor and 'forwardReaperUndoKey' in editor
assert editor.index('if(shortcuts::isHostUndoKey(key)){',editor.index('bool BiscotEditor::keyPressed(const juce::KeyPress& key){')) < editor.index('return finishEditorKey(*this,key,dispatchEditorKey(key));')
assert 'if(shortcuts::isHostUndoKey(key))return false;' in header
assert 'if(hostUndoDown||release)return false;' in editor
assert 'return hasKeyboardFocus(true);' in editor
assert 'if(shortcuts::isHostUndoKey(k))return false;' in panel
assert 'if(shortcuts::isHostUndoKey(key))return false;' in fx
assert 'if (isHostUndoChord(chord)) return false;' in read('ShortcutPreferences.h')
assert 'if(isHostUndoChord(chord))chord=disabledChord;' in read('ShortcutPreferences.h')
for name in ('TrackerPatternPanel.cpp','TrackerSongPanel.cpp','TrackerLibraryBrowser.cpp'):
    assert 'if(shortcuts::isHostUndoKey(k))return false;' in read(name)
assert "m.isCtrlDown() && m.isAltDown() && letter('z')" in read('TrackerPatternPanel.cpp')
assert "m.isCtrlDown()&&m.isAltDown()&&letter('z')" in read('TrackerSongPanel.cpp')
for name in ('Save Playlist As','Delete slice','Audio Export'):
    assert f'new KeyboardAlertWindow("{name}"' in panel
assert 'new KeyboardAlertWindow({}, {},' in panel
assert 'end?"Slice end":"Slice start"' in panel
assert 'field->setTitle(label)' in header
assert 'new juce::AlertWindow' not in panel
assert 'public KeyboardAlertWindow' in panel and 'public KeyboardAlertWindow' in editor
assert 'field->setEscapeAndReturnKeysConsumed(true);' in header
assert 'field->onEscapeKey=[safe]{if(safe&&safe->isCurrentlyModal())safe->exitModalState(0);};' in header
assert 'field->onReturnKey=[safe]{if(safe&&safe->isCurrentlyModal())safe->exitModalState(1);};' in header
assert 'if(isPlainEscape(key)){exitModalState(0);return true;}' in header
assert 'if(juce::AlertWindow::keyPressed(key))return true;' in header
assert 'if(source==&edit)return false;' in fx
assert 'if(matches("sidCtlFxLargeUp")||matches("sidCtlFxLargeDown"))' in fx
assert 'if(m==0&&code==K::returnKey){beginDurationEdit(&playlist);return true;}' in panel
assert 'matches("sidCtlPauseRow"))beginPauseEdit' in panel
print('OK: editor fallback, Escape, Tab, modal edit cancellation and Alt+Page FX adjustments')
