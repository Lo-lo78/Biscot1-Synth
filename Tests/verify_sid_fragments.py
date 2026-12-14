from pathlib import Path
r=Path(__file__).resolve().parents[1]
read=lambda p:(r/p).read_text(encoding='utf-8')
p=read('Source/PluginProcessor.cpp'); h=read('Source/PluginProcessor.h'); ui=read('Source/PluginEditor.cpp'); player=read('Source/SidPlayerPanel.h'); keys=read('Source/ShortcutPreferences.h'); clip=read('Source/SidFragment.h')
for cmd in ('sidCtlCaptureStart','sidCtlCaptureEnd','sidCtlCaptureLoop','sidCtlCapturePrev','sidCtlCaptureNext','sidCtlCaptureNearestPrev','sidCtlCaptureNearestNext'):
    assert cmd in keys and f'matches("{cmd}")' in player
assert 'sidAdjacentCaptureRow(current,tree.getNumChildren(),direction' in p and 'captureRegions.navigate(position,direction,exact)' in p
assert 'captureRegions.finish(pos)' in p and 'proc.captureReady()' in player
assert 'region.saved=true' in p and 'if(!region.saved&&region.content==SidSliceContent::normal)' in p
assert 'captureRegions.leaveSlice();sidRegionsRecallDirty.store(true)' in p
assert 'editSidFragmentBoundary(f->startSeconds,f->endSeconds,id==1008,entered)' in p
assert 'proc.previewFragment(proc.fragmentSelected.load(),chord.mods==0?0:chord.mods==shortcuts::ctrl?1:2)' in ui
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
assert 'currentIndex()!=1007 && currentIndex()!=1008' in ui
assert 'id==1007||fragmentStatus.load()==1' in p
print('OK: independent fragment trim step, double precision edit, preview refresh')

# TEST26: active slot receives current controls without a new request.
active=p[p.index('void BiscotProcessor::renderFragmentBlock'):p.index('void BiscotProcessor::getStateInformation')]
assert 'fragmentEngine->updateControls(f)' in active
assert '*(*b)[size_t(slot)]' in active and 'fragmentSelected' not in active
assert 'f.sustain*.01f,f.release,sampleRateHz' in active
assert 'engine->applyMix(clip.mix,hostBpm,pitch,false,clip.noiseFixed,clip.keyFixed,rootPitch)' in clip
assert 'sourcePosition+=advanced' in clip
assert 'void applyMix(' in read('Source/SidOfflineRender.h')
print('OK: live controls for the active fragment and source-time tracking')

trace=read('Source/SidTrace.h')
assert 'source=sidSession->sourceBytes()' in p and 'fragmentCaptureWorker=std::thread' in p
assert 'n.setProperty("trace",' in p and 'decodeSidTrace(' in p
assert 'fragmentEngine->rewindCaptured(f)' in active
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
assert 'None|Original SID|Triangle|Saw' in ui
assert 'fragmentMixMinimum(size_t(j))' in read('Source/SidFragmentControls.h')
print('OK TEST32.29: live BPM, per-chip tonal Key Follow, None and persistence')
