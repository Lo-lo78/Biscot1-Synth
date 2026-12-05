"""Check editor/peer boundaries, modal cancellation and FX large-step wiring."""
from pathlib import Path
root=Path(__file__).resolve().parents[1]
read=lambda name:(root/'Source'/name).read_text(encoding='utf-8')
editor=read('PluginEditor.cpp'); header=read('EditorKeyboardBoundary.h'); panel=read('SidPlayerPanel.h'); fx=read('SidPlayerFxPanel.h')
assert 'return finishEditorKey(*this,key,dispatchEditorKey(key));' in editor
assert 'if(handled)return true;' in header and 'if(isPlainEscape(key))return false;' in header
assert 'handleUnhandledTab(boundary,key);\n return true;' in header
assert 'boundary.isParentOf(focused)' in header and 'moveKeyboardFocusToSibling(!modifiers.isShiftDown())' in header
assert 'BiscotEditor::keyStateChanged(bool){return hasKeyboardFocus(true);}' in editor
for name in ('Pause after song','Start and End','Save Playlist As','Delete slice','Audio Export'):
    assert f'new KeyboardAlertWindow("{name}"' in panel
assert 'new KeyboardAlertWindow(end?"Slice End":"Slice Start"' in panel
assert 'new juce::AlertWindow' not in panel
assert 'public KeyboardAlertWindow' in panel and 'public KeyboardAlertWindow' in editor
assert 'field->setEscapeAndReturnKeysConsumed(true);' in header
assert 'field->onEscapeKey=[safe]{if(safe&&safe->isCurrentlyModal())safe->exitModalState(0);};' in header
assert 'field->onReturnKey=[safe]{if(safe&&safe->isCurrentlyModal())safe->exitModalState(1);};' in header
assert 'if(isPlainEscape(key)){exitModalState(0);return true;}' in header
assert 'if(juce::AlertWindow::keyPressed(key))return true;' in header
assert 'if(source==&edit)return false;' in fx
assert 'if(m==alt&&(k==K::pageUpKey||k==K::pageDownKey)){adjust(k==K::pageUpKey?1:-1,40);return true;}' in fx
assert 'if(m==0&&code==K::returnKey){beginDurationEdit(&playlist);return true;}' in panel
assert 'matches("sidCtlPauseRow")&&!param)beginPauseEdit' in panel
print('OK: editor fallback, Escape, Tab, modal edit cancellation and Alt+Page FX adjustments')
