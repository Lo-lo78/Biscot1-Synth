from pathlib import Path
r=Path(__file__).resolve().parents[1]
read=lambda p:(r/p).read_text(encoding='utf-8')
p=read('Source/PluginProcessor.cpp'); h=read('Source/PluginProcessor.h'); ui=read('Source/PluginEditor.cpp'); player=read('Source/SidPlayerPanel.h'); keys=read('Source/ShortcutPreferences.h'); clip=read('Source/SidFragment.h')
for cmd in ('sidCtlCaptureStart','sidCtlCaptureEnd','sidCtlCaptureLoop','sidCtlCapturePrev','sidCtlCaptureNext','sidCtlCaptureNearestPrev','sidCtlCaptureNearestNext'):
    assert cmd in keys and f'matches("{cmd}")' in player
assert 'sidAdjacentCaptureRow(current,tree.getNumChildren(),direction' in p and 'captureRegions.navigate(position,direction,exact)' in p
assert 'captureRegions.finish(pos)' in p and 'proc.captureReady()' in player
assert 'region.saved=true' in p and 'if((!region.saved||(recoverSaved&&(&region==captureRegions.current())))&&region.content==SidSliceContent::normal)' in p
assert 'captureRegions.leaveSlice();sidRegionsRecallDirty.store(true)' in p
assert 'editSidFragmentBoundary(f->startSeconds,f->endSeconds,id==1008,entered)' in p
assert 'toggleSamplerPreview(proc.fragmentSelected.load(),chord.mods==0?0:chord.mods==shortcuts::ctrl?1:2)' in ui
assert 'sidSeekTarget=std::llround(r->start*sidHostRate.load())' in p
assert 'for(size_t i=0;i<f->mix.size();++i)f->mix[i]=sidValue(i)' in p
assert 'f->trace=traces[i]' in p and 'SidFragmentSourcePool pool' in p
assert 'n.setProperty("source",id->second,nullptr)' in p and 'else f->sid=decode' in p
assert 'PCM' not in clip or 'No PCM stored' in clip
assert 'SidFragmentSource sid' in clip and 'SidOfflineRender' in clip
assert 'tree.addChild(serializeFragments(),-1,nullptr)' in p
assert p.count('tree.addChild(serializeFragments(),-1,nullptr)')==2
assert 'restoreFragments(tree.getChildWithName("SIDFragments"))' in p
assert 'if(bool(n.getProperty("mapped",false)))' in p
assert 'for(const auto& item:*bank)' in p and 'n.setProperty("mapped",f.mapped,nullptr)' in p
playlist=p[p.index('juce::String BiscotProcessor::saveSidPlaylist'):p.index('juce::String BiscotProcessor::openSidPlaylist')]
assert 'serializeFragments' not in playlist
assert 'groups[13].push_back' in ui and 'fragmentBaseMix(i)' in ui
assert 'proc.previewFragment(' in ui and 'proc.setFragmentMapping(' in ui
assert 'proc.mappingNotes[i].exchange(-1)' in ui and 'digiMapDraft[i]=note' in ui
assert 'mappingNotes[size_t(target)].store(m.getNoteNumber())' in p
assert 'fragmentWorker=std::thread' in p and 'fragmentRequest.notify_one()' in p
assert 'fragmentRequest.wait(seen)' in p
assert 'renderFragmentBlock(buffer,midi)' in p
assert 'fragmentChannel{5}' in h
print('OK: synthetic SID capture, independent preset library, MIDI range entry and worker playback wiring')

assert 'void BiscotProcessor::setFragmentValue(int id,double entered)' in p
assert 'fragmentBoundaryStepIndex=2' in read('Source/PluginEditor.h')
assert '!fragmentTimeBoundary(currentIndex())' in ui
assert 'id==1007||fragmentStatus.load()==1' in p
print('OK: independent fragment trim step, double precision edit, preview refresh')

# TEST26: active slot receives current controls without a new request.
active=p[p.index('void BiscotProcessor::renderFragmentBlock'):p.index('void BiscotProcessor::getStateInformation')]
assert 'fragmentEngine->updateControls(f)' in active
assert '*(*b)[size_t(slot)]' in active and 'fragmentSelected' not in active
assert 'f.sustain*.01f,f.release,sampleRateHz' in active
assert 'engine->applyMix(clip.mix,hostBpm,pitch,false,clip.noiseFixed,clip.keyFixed,rootPitch,clip.fixedFrequencies())' in clip
assert 'sourcePosition+=advanced' in clip
assert 'void applyMix(' in read('Source/SidOfflineRender.h')
print('OK: live controls for the active fragment and source-time tracking')

trace=read('Source/SidTrace.h')
assert 'source=sidSession->sourceBytes()' in p and 'fragmentCaptureWorker=std::thread' in p
assert 'n.setProperty("trace",' in p and 'decodeSidTrace(' in p
assert 'fragmentEngine->rewindSustain(f,' in active and 'rewindCapturedRange(clip,start,end)' in clip
assert 'traceEngine=std::make_unique<SidTraceRender>' in clip
assert 'class SidTraceSession' in trace and 'chip.restoreSnapshot' in trace
assert 'captureMultiSidTraces(source,rate,' in p and 'takeCaptureMessage(&captured)' in player
print('OK: autonomous register capture, legacy compatibility, asynchronous capture and loop rewind')

# TEST03: list-only unmapped libraries, capture completion and all three MIDI key fields.
assert 'bool BiscotEditor::samplerGridAvailable()const' in ui
assert 'grid.setVisible(enabled);value.setVisible(enabled);edit.setVisible(enabled)' in ui
assert 'proc.fragmentCount()>0:proc.hasMappedDigi()' in ui
assert 'onCaptureCompleted=[this]{openSamplerFromSidPlayer(13,true);}' in ui
assert 'fragmentSelected.store(first+int(selectedCapture))' in p
assert 'proc.mappingTarget.store(row)' in ui
assert 'target>=0&&target<3' in p
assert 'i<3;++i){const int note=proc.mappingNotes[i].exchange(-1)' in ui
print('OK: sampler mapping and capture focus wiring')

# TEST10: additional chip traces remain synchronized and persist, with conditional chip grids.
assert 'captureMultiSidTraces(source,rate,' in p and 'f->extraTraces.assign' in p
assert 'traceSID' in p and 't->cycles!=f->trace->cycles' in p
assert 'class MultiSidTraceSession' in read('Source/SidMultiTraceSession.h')
assert 'std::make_unique<SidTraceRender>(clip.traces()' in clip
assert 'unsigned(next)<safe->proc.fragmentChipCount()' in ui and 'effectiveFragmentId' in ui
print('OK: multi-SID fragment capture, per-chip selection and preset persistence')

# TEST32.20: independent MIDI performance voice and non-colliding virtual controls.
assert 'SID Fragments' in ui and 'fragmentSelectId' in ui and 'fragmentRootId' in ui
assert 'fragmentSynthWorker=std::thread' in p and 'renderFragmentSynth(buffer,midi);renderDigiBlock(buffer,midi);renderFragmentBlock(buffer,midi)' in p
assert 'engine->setMidiPitch(' in p and 'engine->rewindCaptured(f)' in p
assert 'fragmentSynthGridMode' in ui and 'fragmentChip=(fragmentChip+1)%n' in ui
assert 'fragmentMixBase=10000' in read('Source/SidFragmentControls.h')
print('OK: Single SID Fragments, independent mapped channel, dynamic chip selection and virtual control namespace')

# TEST32.21: per-fragment, per-chip noise follow; host Space and operator navigation.
assert 'Op1 Noise Pitch' in ui and 'Op1 Noise Key Follow' in ui
assert 'fragmentNoiseFollowId' in ui and 'f->noiseFixed==old.noiseFixed' in p
assert 'n.getProperty(juce::Identifier(juce::String("noiseFixed")' in p
assert 'setNoiseFixed' in read('Source/SidOfflineRender.h')
assert 'code==juce::KeyPress::spaceKey)return proc.toggleReaperTransport();' in ui
assert 'command(40044,0)' in p
assert 'lastSelected[size_t(next)]=selected' in ui and 'rememberOperatorRow(directSection)' in ui and 'rememberOperatorRow(next)' in ui
print('OK: independent fragment noise follow, saved controls, synth transport and equivalent operator rows')

# TEST32.23: fragment envelope bank is local, per chip, and shared by both grids.
assert 'fragmentEnvControl(id)' in ui and 'fragmentEnvForChip(id' in ui
assert 'fragmentEnvPage(id)' in ui and 'fragmentEnvDefs' in ui
assert 'f->envelopes==old.envelopes' in p
assert 'juce::String("fragmentEnv")' in p and 'fragmentEnvField(f->envelopes[c],j)' in p
assert 'configureEnvelopes(localSlices?localSound:clip,true)' in clip
assert 'fragmentAudioControl' in read('Source/SidRegisterSynth.h')
print('OK: independent fragment envelope and Ring/Sync controls, saved controls and rewind')

# TEST32.25: list focus and sparse source-time editing.
assert 'if(samplerPage())return samplerGridOpen&&samplerGridAvailable()?' in ui
assert 'focusSamplerList(true)' in ui
assert "code=='G'" in ui and 'focusSamplerList();return true;' in ui
assert 'proc.copyFragment(proc.fragmentSelected.load())' in ui and 'proc.pasteFragment()' in ui
assert 'fragmentSubsliceEndpoint' in ui and 'fragmentSubsliceRecall(slot)' in ui
assert 'fragmentSubsliceValue(id,fragmentSubsliceEndpoint)' in ui and 'setFragmentSubsliceValue(d.index' in ui
assert 'juce::ValueTree subs("FragmentSubslices")' in p and 'getChildWithName("FragmentSubslices")' in p
assert 'if(!localSlices)return renderPlain(out,requested);' in clip
print('OK: fragment list navigation, independent copies, subslice scope, automation and persistence wiring')

# TEST32.27: transport anchor independent of the advancing preview cursor.
preview=p.split('void BiscotProcessor::previewFragment(int slot,int action)',1)[1].split('void BiscotProcessor::fragmentWorkerLoop()',1)[0]
assert 'if(action==1)fragmentResumeAnchor.store(std::clamp(fragmentCursor(slot),lo,hi));' in preview
assert 'if(playing&&action!=2)' in preview and 'action==2?lo:' in preview
assert 'fragmentResumeAnchor.store(pos)' in preview
assert 'status==2&&preview?fragmentCursorPosition.load():fragmentResumeAnchor.load()' in p
assert 'fragmentCursorPosition.store(fragmentEngine->positionSeconds())' in p
assert 'fragmentResumeAnchor.store(pos);fragmentPreviewAt.store(pos)' in p
assert 'samplerGridOpen=false;updateSamplerControls();resized();' in ui
assert 'const auto name=fragmentPage()?juce::String("SID Fragments"):juce::String("Digi Tune")' in ui
assert 'name+". List. "' in ui
print('OK TEST32.27: separate preview anchor and cursor, pause/start, list-only entry')

# TEST32.28: direct list/grid Tab, no controls on an empty fragment list.
assert 'if(source==&digiList&&samplerGridAvailable()&&(!backwards||fragmentPage())){focus(Control::grid);return;}' in ui
assert 'controls.size()<2)return;' in ui
assert 'editShortcuts.setVisible(false);hostClose.setVisible(false);' in ui
assert 'if(samplerGridOpen)focusSamplerList();' in ui
assert 'juce::String("Empty");' in ui
print('OK TEST32.28: fragment list/grid Tab, empty list and shared sampler controls')

# TEST32.29: follow current host tempo in both MIDI paths, with no preset ID shift.
assert 'if(hostPosition)if(auto bpm=hostPosition->getBpm())tempoBpm=juce::jlimit(1.,999.,*bpm);\n  renderFragmentSynth' in p
assert 'engine->setModulationTempo(tempoBpm);engine->updateControls(f)' in p
assert 'fragmentEngine->setModulationTempo(tempoBpm);fragmentEngine->updateControls(f)' in p
assert 'clip.mix,hostBpm,pitch,false,clip.noiseFixed,clip.keyFixed,rootPitch' in clip
assert 'hostBpm=bpm;localFrames=0' in clip
assert 'fragmentKeyFollowId' in ui and 'Op1 Key Follow' in ui and 'f->keyFixed==old.keyFixed' in p
assert 'juce::String("keyFixed")' in p and 'fragmentMixMinimum(j)' in p
assert 'const auto* choices=sidPlayerChoices(d)' in ui
assert 'None|Original SID|Triangle|Saw|Triangle + Saw|Pulse|Triangle + Pulse|Saw + Pulse|Triangle + Saw + Pulse|Noise|Noise + Triangle|Noise + Saw|Noise + Triangle + Saw|Noise + Pulse|Noise + Triangle + Pulse|Noise + Saw + Pulse|All' in read('Source/SidPlayerParameters.h')
assert 'fragmentMixMinimum(size_t(j))' in read('Source/SidFragmentControls.h')
print('OK TEST32.29: live BPM, per-chip tonal Key Follow, None and persistence')

# TEST32.31: fixed note and sustain markers, preview selection mode.
assert 'fragmentFixedNoteId' in ui and 'Chromatic|Fixed|Fixed Note' in ui
assert 'fragmentFixedNoteControl(id)' in p and 'fixedFrequencies()' in clip
assert 'fragmentLoopRange' in p and 'fragmentLoopBoundary' in ui
assert 'markSustainPoint' in clip and 'rewindSustainPoint' in clip
assert 'setLooping(f.loop&&!f.oneShot&&fragmentSynthNote>=0)' in p
assert 'sub.setProperty("loopStart",r.loopStart' in p and 'sub.getProperty("loopStart",-1.)' in p
assert 'if(fragmentPreviewArmed)proc.previewFragment(digiRows[size_t(row)],2)' in ui
assert 'if(digiPreviewArmed&&previous!=digiRows[size_t(row)])' in ui
assert 'digiSampler.stopPreview()' in p
print('OK TEST32.31: fixed note, independent loop points, persistent preview wiring')

# TEST32.32: host tempo continuity at processor boundaries, not just the native renderer.
assert 'if(newBpm!=bpm){bpm=newBpm;updateTiming(p);}' in read('Source/SidOfflineRender.h')
assert 'if(!preserveFragment){stopFragment();resetFragmentSynth();' in p
assert 'fragmentHostTempoChase=hostTimelineRunning&&fragmentHostWasPlaying&&*bpm!=fragmentHostTempo&&(jumped||fragmentHostReprepared)' in p
assert 'fragmentTempoChasedNote(midi,1,fragmentSynthNote,fragmentSynthVelocity)' in p
assert 'fragmentTempoChasedNote(midi,ch,fragmentPlayingNote.load(),fragmentVelocity.load())' in p
assert 'm.isAllNotesOff()||m.isAllSoundOff()||(m.isController()&&m.getControllerNumber()==64)' in p
print('OK TEST32.32: tempo-only timing and conservative host continuity wiring')

# TEST32.33: real register arrangement, not marker-only duplication.
arr=read('Source/SidFragmentArrangement.h')
assert 'fragmentDivisionId' in ui and 'Manual|2|4|6|8|10|12|14|16|18|20|22|24|26|28|30|32' in ui
assert 'fragmentSelectDivision(*f' in p and 'fragmentDivisionMemoryFits(*f)' in p
assert 'fragmentMoveSubslice(*f' in p and 'fragmentCopySubslice(*f)' in p
assert 'fragmentReplaceRange(*f' in p and 'fragmentCropTrace' in arr and 'fragmentStateAt' in arr
assert 'fragmentSilentTrace' in arr and 'fragmentJoinTrace' in arr
assert 'restoreSpliceSnapshot' in trace and 'nextReset' in trace
assert 'divisionBank' not in p[p.index('juce::ValueTree BiscotProcessor::serializeFragments'):p.index('void BiscotProcessor::restoreFragments')]
assert 'Leave silence' in ui and 'Join edges' in ui and 'Overwrite' in ui
print('OK TEST32.33: division recall, independent SID trace arrangement, active-only serialization and accessible edit choices')

# TEST32.34: non-automatable order selector, global and synth pages, saved mode.
assert 'fragmentOrderId' in ui and 'Forward|Random|Random No Repeat|Reverse|Pendulum' in ui
assert 'groups[13].push_back(fragmentOrderId)' in ui and 'fragmentRootId,fragmentOrderId' in ui
assert 'n.setProperty("playbackOrder",int(f.playbackOrder)' in p and 'n.getProperty("playbackOrder",0)' in p
assert 'window.playbackOrder=FragmentOrder::forward' in p and 'fragmentOrderLayoutEqual(*fragmentSynthAudioSource,f)' in p
print('OK TEST32.34: non-automatable playback order, independent local audition, saved mode and synth preparation')
# TEST32.35: prewarm before notes, exact division index, focus and tempo calibration.
assert 'fragmentBpmDetectionId' in ui and 'fragmentBeatsId' in ui and '|508|510|512' in ui
assert 'fragmentPreparationEqual(*e.source,*source)' in p and 'startPreparedMappedFragment(i,note' in p
assert 'requestFragment(slot,note,false)' in p and 'fragmentStatus.store(2)' in p
assert 'fragmentCalibrationBpm.store' in p and 'calibrateFragmentBpm(*f,fragmentCalibrationBpm.load())' in p
assert 'rememberSamplerLocation();clearSamplerPreview()' in ui and 'restoreSamplerLocation()' in ui
assert 'n.setProperty("bpmDetection",f.bpmDetection' in p and 'n.getProperty("fragmentBeats",4.)' in p
print('OK TEST32.35: preprepared ordered MIDI, 512 divisions, independent focus and BPM calibration')
