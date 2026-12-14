"""Read-only protection must not turn a mixed SID into Original or strip its FX."""
from pathlib import Path
root=Path(__file__).resolve().parents[1]
p=(root/'Source/PluginProcessor.cpp').read_text();h=(root/'Source/PluginProcessor.h').read_text();ui=(root/'Source/SidPlayerPanel.h').read_text();fx=(root/'Source/SidPlayerFx.h').read_text()
def body(name,next_name):return p.split('BiscotProcessor::'+name+'(',1)[1].split('BiscotProcessor::'+next_name+'(',1)[0]
assert 'return !sidEntryLocked()&&sidOriginalAudition.load();' in h
assert 'if(sidEntryLocked())return "SID locked";' in body('toggleSidCompare','setSidGridEditing')
lock=body('toggleSidEntryLocks','toggleSidCompare')
assert lock.index('storeSidRegions();captureSidMix()') < lock.index('e.setProperty("locked",locking')
assert 'setSidSliceEditMode(0,true)' in lock and 'sidEntryMixDefault(e,i)' in lock
assert 'sidPlayerFx.setReadOnly(sidEntryLocked())' in body('applySidEntryLock','stripLegacySidMapping')
assert 'if(locked)clearDelta()' in fx
assert 'if(proc.sidEntryLocked()){proc.sidPlayerUi.fxOpen=false' in ui
assert 'fxButton.setEnabled(!locked)' in ui and 'if(fxOpen()&&proc.sidEntryLocked())closePlayerFx()' in ui
assert 'gridOpen&&!unavailable' in ui and 'editing=editing&&!sidEntryLocked()' in p
assert "const bool unavailable=locked||playlistNames.isEmpty();" in ui
for n,n2 in [('setSidPauseAfter','setSidIntro'),('setSidIntro','setSidSongFade'),('setSidSongFade','sidTabsTree'),('setSidTrim','cacheSidEntryLengths'),('setSidSliceFade','setSidSliceEditValue'),('splitSidSlice','deleteSidMixSlice'),('deleteSidSliceContent','copySidSliceSettings'),('pasteSidSlice','renameSidMix'),('editSidFxTopology','restoreSidFx'),('copySidSlice','pasteSidSlice')]:
 assert 'SID locked' in body(n,n2),n
for sig in ['load(int i,','paste(int i,','remove(int i)','move(int from,','bypass(int i)','toggleDelta(int i)','set(int i,int p,float v)','setText(int i,int p,']:
 assert 'if(readOnly.load())return "SID locked";' in fx.split('juce::String '+sig,1)[1].split('}',1)[0],sig
assert 'entry.isValid()&&!bool(entry.getProperty("locked",false))' in body('captureSidFx','editSidFxTopology')
assert 'if(bool(entry.getProperty("locked",false))){sidRegionsDirty.store(false)' in body('storeSidRegions','restoreSidRegionsLocked')
copy=body('copySidPlaylistSong','cutSidPlaylistSong');cut=body('cutSidPlaylistSong','pasteSidPlaylistSong');paste=body('pasteSidPlaylistSong','moveSidPlaylistSong')
assert 'entry.createCopy()' in copy and 'removeProperty("fxState"' not in copy
assert cut.index('copySidPlaylistSong()') < cut.index('removeSidEntries({row},true)')
assert 'if(!explicitCut)rows.erase' in body('removeSidEntries','readPersonalSidLengths')
assert 'sidPlaylistSongClipboard.createCopy()' in paste and 'sidPlayerFx' not in paste # independent slot snapshot, no live rack edits
assert 'listMatches("sidCtlSliceCut")&&proc.sidEntryLocked()' in ui
assert 'proc.cutSidPlaylistSong()' in ui
# Audio path still applies slice automation/fades and FX when the item is locked.
assert 'const bool sliceAutomation=!sidComparingOriginal()&&captureRegions.hasAutomation();' in p
assert 'const bool sliceFades=!sidComparingOriginal()&&sidHasSliceFades(captureRegions.regions);' in p
assert 'sidPlayerFx.processLocked(fxView,&fxRouting,silence,sidComparingOriginal())' in p
assert 'sidLocked.load()&&sidIsSongSetting(i)?sidLockedMix[i].load' in h
print('OK TEST31.69: read-only playback, guarded timing/slices/FX, complete locked song clipboard and protected Delete')

# TEST32.05: locking removes editing, not navigation or listening.
context=body('setSidSliceEditMode','sidSliceUiSnapshot')
assert 'const bool contextToggle=mode<0;' in context
assert 'if((sidEntryLocked()&&!contextToggle)||sidComparingOriginal())' in context
nav=body('navigateCaptureRegion','captureReady')
assert 'if(nearest&&sidEntryLocked())' in nav and 'captureRegions.navigate(position,direction,exact)' in nav
assert 'sidEntryLocked()' not in nav.split('std::lock_guard<std::mutex> lock(sidMutex);',1)[1]
assert 'grid.setEnabled(!unavailable);value.setEnabled(!unavailable);edit.setEnabled(!unavailable)' in ui
assert 'if(proc.sidEntryLocked()){playlist.grabKeyboardFocus();report("SID locked. Grid unavailable");return;}' in ui
assert 'report(message+". "+gridName(i)+", "+formatted(i,gridValue(i)))' in ui
assert 'else if(matches("sidCtlList")){if(source==&edit&&!commitEdit(false))return true;if(gridOpen){closeGrid();return true;}' in ui
assert 'sidEntryLocked()' in body('setSidSliceEditValue','clearSidSliceLane')
assert 'sidEntryLocked()' in body('clearSidSliceLane','rewindSidSong')
assert 'captureRegions.leaveSlice();' in body('seekNativeSid','requestSidSliceSeekLocked')
print('OK TEST32.05: listening context with lock, open-only grid, explicit list focus and guarded editing')
