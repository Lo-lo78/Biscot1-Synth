"""Check editor/peer boundaries, modal cancellation and FX large-step wiring."""
from pathlib import Path
import re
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
assert 'if((hostUndoDown||release)&&!ownsTrackerUndo())return false;' in editor
assert 'if(ownsTrackerUndo()){dispatchEditorKey(key);return true;}' in editor
assert '!editor->ownsTrackerUndo()&&editor->forwardHostUndo(&key)' in editor
assert 'return hasKeyboardFocus(true);' in editor
assert 'if(shortcuts::isHostUndoKey(k))return false;' in panel
assert 'if(shortcuts::isHostUndoKey(key))return false;' in fx
assert 'if (isHostUndoChord(chord)) return scope==patternScope||scope==songScope;' in read('ShortcutPreferences.h')
assert 'if(isHostUndoChord(chord)&&scope!=patternScope&&scope!=songScope)chord=disabledChord;' in read('ShortcutPreferences.h')
for name in ('TrackerPatternPanel.cpp','TrackerSongPanel.cpp'):
    source=read(name)
    assert 'if(editing&&shortcuts::isHostUndoKey(inputKey))return false;' in source
    assert 'if(!editing&&shortcuts::isHostUndoKey(k))' in source
    assert 'trackerHistoryEpoch.load()' in source
assert 'if(shortcuts::isHostUndoKey(k))return false;' in read('TrackerLibraryBrowser.cpp')
for name in ('Save Playlist As','Delete slice','Audio Export'):
    assert f'new PlaylistCloseAlert("{name}"' in panel
assert 'new PlaylistCloseAlert({}, {},' in panel
assert 'sliceStartGridParameter' in panel and 'sliceEndGridParameter' in panel and 'sliceBoundaryDialog' not in panel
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

# TEST31.77: an empty recall must never modify the playlist, and the host
# forwarding path must cancel the close dialog before generic modal handling.
proc=read('PluginProcessor.cpp')
cue=proc.split('juce::String BiscotProcessor::sidCueMarker(int number,bool replace)',1)[1].split('juce::String BiscotProcessor::sidNumberedInfo',1)[0]
assert 'if(replace){if(sidEntryLocked())' in cue
assert 'if(replace||' not in cue
assert cue.index('entry.setProperty(key,') < cue.index('if(!sidCuePositionValid(value))return') < cue.index('jumpNativeSid(value)')
close=panel.split('void requestClosePlaylist(){',1)[1].split('void savePlaylistNow()',1)[0]
assert 'playlistCloseDialog=dialog;' in close and 'safe->playlistCloseDialog=nullptr;' in close
assert 'if(result==0){safe->restoreFocus();return;}' in close
key=panel.split('bool handleKey(const juce::KeyPress& k,juce::Component* source,bool fromFx=false){',1)[1]
assert key.index('playlistCloseDialog->exitModalState(0)') < key.index('if(durationDialog)return false;')
assert 'gridOpen&&!proc.sidEntryLocked()&&availableChips()>1?' in panel
assert 'selectPage(directPage,!adjacent)' in panel
assert 'chipSpeechPrefix()+labelFor(selected)' in panel
print('OK TEST31.77: recall-only digits, forwarded Escape, conditional chip announcements')

# TEST31.79: Escape at the actual modal peer/child; Windows fallback is
# scoped to a fresh physical press in the focused topmost playlist dialog.
assert 'new PlaylistCloseAlert("Save playlist?"' in close
assert 'KeyboardAlertWindow::enterModalState(takeFocus,callback,deleteWhenDismissed);armEscape();' in panel
alert=panel.split('class PlaylistCloseAlert',1)[1].split('juce::Component::SafePointer<KeyboardAlertWindow> playlistCloseDialog;',1)[0]
# The shared alert owns its KeyListener: never add a second base or import
# its private overload into PlaylistCloseAlert (MSVC C2594 / C2876).
assert ': public KeyboardAlertWindow, private juce::Timer' in alert
assert 'using KeyboardAlertWindow::keyPressed' not in alert
assert 'interceptEscapeFromChildren();' in alert
assert '~PlaylistCloseAlert() override {stopTimer();}' in alert
shared=(Path(__file__).resolve().parents[1]/'Source/EditorKeyboardBoundary.h').read_text(encoding='utf-8')
assert 'getChildComponent(i)->addKeyListener(this)' in shared
assert 'getChildComponent(i)->removeKeyListener(this)' in shared
assert 'if(isPlainEscape(key)&&isCurrentlyModal()){exitModalState(0);return true;}' in shared
assert 'down&&!escapeWasDown' in alert and 'getCurrentlyModalComponent()!=this' in alert
assert '!hasKeyboardFocus(true)&&(!peer||!peer->isFocused())' in alert
assert 'stopTimer();exitModalState(0);' in alert
print('OK TEST31.79: playlist modal button Escape and scoped Windows fallback')

# TEST32.51: contextual fragment editing and history lifetime in both hosts.
portable=read('PortablePlayerMain.cpp')
assert 'trackerPanel->restoreAfterPreset(false);songPanel->restoreAfterPreset(false)' in portable
assert 'trackerPanel->onOpenFragment=songPanel->onOpenFragment' in portable
assert 'tree.addChild(snapshotTrackerFragments(),-1,nullptr)' in proc
assert 'restoreTrackerFragments(tree.getChildWithName("SIDFragments"))' in proc
assert 'trackerPanel->onOpenFragment=songPanel->onOpenFragment' in editor
assert 'fragmentReturnToTracker=true;' in editor and 'openTracker(false);return;}' in editor
assert 'fragmentApplyRegionSound(*localSound,regions[regionIndex],position)' in proc
assert 'fragmentApplyRegionSound(localSound,r,pos)' in read('SidFragment.h')
print('OK TEST32.51: tracker-only Undo, portable fragment persistence, shared region automation')

# TEST32.55: identical project codec in both products; full preset save stays unchanged.
assert 'processor.saveC64TrackerProject(file)' in portable and 'processor.loadC64TrackerProject(file)' in portable
assert 'safe->proc.saveC64TrackerProject(target)' in editor and 'safe->proc.loadC64TrackerProject(file)' in editor
assert editor.count('if(proc.trackerNativeMode){openC64ProjectDialog(save);return;}')==2
menus=read('CommandMenus.h')
assert '{10014,"Load C64 project"' in menus and '{10016,"Save C64 project"' in menus
assert 'onNativeFileAction' in editor
assert 'name!="trackerSongsV1"' in proc
for panel,key in [('TrackerPatternPanel.cpp','patOpen'),('TrackerSongPanel.cpp','songOpen')]:
    source=read(panel);start=source.index('if(matches("'+key+'"))');block=source[start:start+300]
    assert 'if(onPresetBrowser)onPresetBrowser(false);' in block and 'BISCOT_PORTABLE_PLAYER' not in block
print('OK TEST32.55: shared C64 project codec and native VST load/save routing')
