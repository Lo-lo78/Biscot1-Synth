"""Static regression checks for TEST31.19 integration (not a GUI/audio test)."""
from pathlib import Path
import re
root=Path(__file__).resolve().parents[1]
player=(root/'Source/SidPlayerPanel.h').read_text()
fx=(root/'Source/SidPlayerFxPanel.h').read_text()
editor=(root/'Source/PluginEditor.cpp').read_text()
proc=(root/'Source/PluginProcessor.cpp').read_text()
shortcuts=(root/'Source/ShortcutPreferences.h').read_text()
shared=player.split('bool sharedFxKey(',1)[1].split('void openPlayerFx(',1)[0]
for command in ['sidCtlBack','sidCtlForward','sidCtlSliceBack','sidCtlSliceForward','sidCtlCapturePrev','sidCtlCaptureNext','sidCtlJumpSliceStart','sidCtlJumpSliceEnd','sidCtlCompare','sidCtlPlay','sidCtlPause','sidCtlPlayerFx','sidCtlTheme']:
    assert f'"{command}"' in shared, command
assert 'closePlayerFx();return true;' in shared
assert 'onPlayerKey(key,' in fx and 'return sharedFxKey(key,typing)' in player
assert 'lastFocus=focusSlot(proc.sidPlayerUi.focus)' in player and 'lastFocus=target' in player
assert 'restoreAfterHostFocus()' in editor and 'rememberFocus(&playlist)' in player
assert 'WM_CLOSE' in editor and 'equalsIgnoreCase("REAPERwnd")' in editor
assert 'chord.code==\'C\'&&chord.mods==alt' in shortcuts
copy=editor.split('bool BiscotEditor::copyPasteOperator',1)[1].split('void BiscotEditor::requestHostClose',1)[0]
for token in ['group<1||group>3','op<=3','other->low!=d.low','other->high!=d.high','other->step!=d.step','other->choices','p->getValue()','p->setValueNotifyingHost(item.second)']:
    assert token in copy,token
catalog=(root/'Source/ParameterCatalog.h').read_text()
rows=re.findall(r'\{(\d+),\s*"Op([123]) ([^"]+)",\s*([^,]+),\s*([^,]+),\s*([^,]+),\s*[^,]+,\s*"([^"]*)"\}',catalog)
by_op={n:{suffix:(low,high,step,choices) for _,op,suffix,low,high,step,choices in rows if op==str(n)} for n in range(1,4)}
common={s for s,v in by_op[1].items() if all(by_op[n].get(s)==v for n in [2,3])}
assert {'Wave','Level','Pan','Drift'}<=common
assert len(common)>10
compare=proc.split('juce::String BiscotProcessor::toggleSidCompare()',1)[1].split('void BiscotProcessor::setSidGridEditing',1)[0]
assert 'captureSidMix(' not in compare  # audition is non-destructive; timer persists mix
assert 'previousKey==nextKey' in compare and '!pitchAutomation' in compare
# TEST31.41: switching audition must preserve both compatible checkpoint banks.
# The live path applies controls without seeking; changed source keys seek at
# the current position, without globally invalidating the song generation.
assert 'sidCheckpointGeneration' not in compare
assert compare.index('const auto previousKey=sidCheckpointKey()')<compare.index('sidOriginalAudition.store(original)')<compare.index('const auto nextKey=sidCheckpointKey()')
live=compare.split('if(canReuse&&',1)[1].split('sidDelay.clearDelay();',1)[0]
assert 'previousKey==nextKey' in live and 'previousSpeed==sidValue(sidSpeedIndex)' in live
assert 'applySidRenderControls(&mix)' in live and 'sidSeekWake.notify_one()' not in live
assert live.index('applySidRenderControls(&mix)')<live.index('return original?')
assert compare.index('applySidRenderControls(&mix)')<compare.index('sidSeekTarget=target;sidSeekWake.notify_one()')
assert 'if(idle)prepareSidStartLocked()' in compare
seek=proc.split('void BiscotProcessor::sidSeekLoop()',1)[1]
select=seek.split('auto selectCache=',1)[1].split('Cache::Point building',1)[0]
assert 'if(activeCacheKey==key)return;' in select
assert 'activeCacheKey.generation==key.generation&&activeCacheKey.rate==key.rate' in select
for token in ['std::swap(sidCheckpoints,alternateCheckpoints)', 'std::swap(sidHistory,alternateHistory)', 'std::swap(historyStride,alternateStride)', 'alternateCheckpoints.reset({})', 'alternateHistory.reset({},0.)', 'sidCheckpoints.reset(key)']:
    assert token in select, token
assert 'selectCache(key)' in seek.split('serviceSidSeek();',1)[0]
cache=(root/'Source/SidSeekCache.h').read_text()
assert 'if(key==next)return;' in cache and 'if(key==next&&spacing==stride)return;' in cache
print('Shared FX shortcuts, focus restoration, oscillator clipboard and live Compare wiring checked; common named catalog parameters:',len(common))

# TEST31.29: whole-rack dry Compare path, contextual FX clipboard, and audio review.
from pathlib import Path
root=Path(__file__).resolve().parents[1]
rack=(root/'Source/SidPlayerFx.h').read_text()
player=(root/'Source/SidPlayerPanel.h').read_text()
fxpanel=(root/'Source/SidPlayerFxPanel.h').read_text()
prefs=(root/'Source/ShortcutPreferences.h').read_text()
assert 'SidFxDelta originalHistory' in rack
assert rack.index('originalHistory.capture(')<rack.index('s.instance->processBlock(view,emptyMidi)')<rack.index('if(dryAudition)originalHistory.copyAligned(')
assert 'const bool audition=!offline&&!dryAudition&&s.delta' in rack
# Original must bypass the normal Insert AND Send input, not just the output.
silent=rack.split('if(s.saved.bypass||dryAudition){',1)[1].split('if(!s.instance){audio.clear()',1)[0]
assert 'std::fill_n(c.data(),n,0.f)' in silent
assert 's.deltaHistory.capture(channels[0],channels[1],n,0,false)' in silent
assert 's.sendHistory.capture(channels[0],channels[1],n,prefix,false)' in silent
assert 's.instance->processBlock(silent,emptyMidi);}continue;}' in silent
assert 'routing->input' not in silent and 'audio.getArrayOfWritePointers' not in silent
assert rack.index('if(s.saved.bypass||dryAudition){')<rack.index('const bool sendMode=!dryAudition')
# TEST31.34: hard audition boundary; no pre-switch tail or dry-history leakage.
cut=rack.split('void cutAuditionTails(){',1)[1].split('void requestReset()',1)[0]
assert 'if(offline)return' in cut and 'std::lock_guard<std::shared_mutex> l(mutex)' in cut
assert 's.deltaHistory.reset();s.sendHistory.reset();if(s.instance)s.instance->reset();' in cut
assert 'originalHistory.reset();contentGate.reset();updateLatencyLocked();startGate.reset(latency());' in cut
assert 'saved.' not in cut and 's.delta=' not in cut
assert 'sidPlayerFx.cutAuditionTails();sidDelay.clearDelay();' in compare
assert proc.count('sidPlayerFx.cutAuditionTails()')==1
assert compare.index('sidOriginalAudition.store(original)')<compare.index('sidPlayerFx.cutAuditionTails()')<compare.index('if(canReuse&&')


assert 's.saved.identity=juce::Uuid().toString();s.instance=instantiate(s.saved,s.error)' in rack
assert 'proc.sidFxClipboard=saved' in player and 'proc.sidPlayerFx.paste(slot,*proc.sidFxClipboard)' in player
assert 'matches("sidCtlFxCopy")||matches("sidCtlFxPaste")' in fxpanel
assert 'fxPanel->sharedAuditionCommand(assigned)' in player and 'sidFxSharedScope' in prefs
assert 'sliceMode>0&&sidSliceCurveRowsVisible(sliceNumber)' in player
assert 'if(param&&m==0&&(code==K::pageUpKey||code==K::pageDownKey))' in player
assert 'seekStepCommand' not in player
assert 'beginSeekInterval(source,true)' in player and 'beginSeekInterval(source)' in player
assert 'if(error.isEmpty())proc.sidLastAudioExport=folder' in player
listen=player.split('void listenExport(){',1)[1].split('void pollExport(){',1)[0]
assert 'folder.startAsProcess()' in listen and 'getChildFile("audio")' in listen
assert 'FileChooser' not in listen and 'launchAsync' not in listen and 'files[0]' not in listen
print('OK TEST31.29: dry audition, FX clipboard, shared commands, local curves, grid page keys, exported audio review')

# TEST31.63: reusable audition indexes and metadata-only Remember Position.
remember=proc.split('juce::String BiscotProcessor::toggleSidRememberPosition()',1)[1].split('juce::String BiscotProcessor::sidCueMarker',1)[0]
assert 'storeSidRegions(' not in remember and 'sidSeekTarget=' not in remember
assert 'sidCursorSecondsLocked()' in remember and 'setProperty("resumeSeconds",cursor' in remember
assert 'sidRegionsRecallDirty.store(true)' in remember
assert 'sidCheckpointKey(!sidComparingOriginal())' in seek
assert 'selectIndex(key);archiveLane.cancelIfDifferent(key)' in seek
assert 'advanceIndex(otherKey,maximum,warmupTargetFrame,false,playing);selectIndex(key)' in seek
assert 'saved==wanted&&bytes==source&&song==sourceSong' in seek
assert 'sidSnapshotIndex.rebindGeneration(key.generation)' in seek
assert 'sidSeekTarget>=0&&!sidMixSwitching.load()' in seek
print('TEST31.63: independent audition indexes, source-compatible reuse and lightweight remember wiring checked')

# TEST31.63.1: Windows SDK defines the legacy near/far macros.
import re
assert not re.search(r"\b(?:double|float|int|auto)\s+(?:near|far)\s*=", seek)
