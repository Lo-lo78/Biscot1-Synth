"""TEST31.20 source-wiring checks, not a host/UI test."""
from pathlib import Path
root=Path(__file__).resolve().parents[1]
read=lambda name:(root/'Source'/name).read_text(encoding='utf-8')
panel=read('SidPlayerPanel.h'); editor=read('PluginEditor.cpp'); processor=read('PluginProcessor.cpp'); fx=read('SidPlayerFxPanel.h'); export=read('SidWavExport.h'); timing=read('SidPlaylistTiming.h'); h=read('PluginProcessor.h'); plan=read('SidExportPlan.h')
assert 'isSynthGroup(group)&&chord.mods==0&&code==juce::KeyPress::escapeKey)return requestHostClose()' in editor
assert editor.index('sidPanel->rememberHostLocation();')<editor.index('PostMessageW(root,WM_CLOSE')
activate=panel.split('void activate(){',1)[1].split('void refresh(){',1)[0]
assert 'target->isShowing()' not in activate and 'target->grabKeyboardFocus()' not in activate
assert 'lastFocus=target;' in activate and 'serviceHostFocus();' in activate
assert 'hostRestorePending=true' in activate and 'hostFocusKnown=false' in activate
assert 'hostFocusKnown&&!hostRestorePending&&!hostClosing' in panel
assert 'recordControlFocus(this)' in panel and 'hostClosing=true;hostRestorePending=true' in panel
assert 'proc.sidPlayerUi.fxOpen=false' in activate and 'rememberFocus(target)' in activate
assert 'fxPanel->restoreUiFocus()' in panel and 'fxSlot=0,fxFocus=0' in h
assert 'int& slot;int& focusMemory' in fx and 'trackFocus=false' in fx
assert 'fxPanel->activate()' not in panel.split('void restoreAfterHostFocus(){',1)[1].split('void serviceHostFocus()',1)[0]
assert 'if(chooser||durationDialog||exportNameDialog||(!hostRestorePending&&returningFromDialog))return;' in panel
assert 'sidParsePauseMilliseconds(text.toStdString())' in panel and 'pauseText(ms)' in panel
assert 'std::int64_t pauseMs' in plan and 'std::atomic<std::int64_t> sidPauseAfterMs' in h
assert 'juce::int64(ms)' in processor and 'sidRealtimePauseFrames(sidPauseAfterMs.load()' in processor
assert '0,2000' not in '\n'.join(line for line in (panel+processor).splitlines() if 'pauseAfterMs' in line or 'sidPauseAfterMs' in line)
assert 'sidPauseFrameCount(t.pauseMs,rate)' in export
assert 'render->renderTail(audio,n);write(n,true)' in export and 'keptEnd+pause,latency' in export
assert 'render->applyMix(t.mix,bpm);fxMix=t.mix' not in export
assert 'matches("sidCtlPauseRow"))beginPauseEdit' in panel
print('OK TEST31.20: deferred host focus, synth Escape, exact long pause storage and latency-aligned export tail')

# TEST31.44: fixed Global, explicit recall, immediate boundary dialogs, and leading silence.
assert 'sidConsumeIntroFrames(sidIntroFrames,main.getNumSamples())' in processor
assert 'out.getWritePointer(ch)+intro' in processor
assert 'sidPauseFrameCount(t.introMs,rate)' in export and 'keptEnd-keptStart+pause+intro' in export
assert 'for(auto& writer:writers)writer.write(l.data(),r.data(),n)' in export
assert 'dialog->addTextEditor("intro"' in panel and 'setSidIntro' in processor
assert 'captureRegions.scrubAnchor=position;' in processor
snapshot=processor.split('BiscotProcessor::SidSliceUiSnapshot BiscotProcessor::sidSliceUiSnapshot()',1)[1].split('bool BiscotProcessor::setSidSliceEditValue',1)[0]
assert 'captureRegions.containing(' not in snapshot and 'captureRegions.clipboardRegion()' in snapshot
selection=read('SidCaptureRegions.h').split('const SidCaptureRegion* clipboardRegion()',1)[1].split('bool copySelected(',1)[0]
assert 'editMode>0&&(draft<0||editPinned)?current():nullptr' in selection
assert 'containing(' not in selection
assert 'captureRegions.leaveSlice();' in processor and 'if(entering){captureRegions.loop=' in processor
assert 'sliceBoundaryDialog' not in panel and 'setSidSliceBoundary(end,pos,pos,&boundaryTarget)' in panel and 'callAfterDelay(250,' not in panel
assert 'changed&&hadListFocus' in panel and 'returnFocus!=&safe->playlist' in panel
print('OK TEST31.44: intro, pause marker, explicit slice context and stable list focus wiring')
