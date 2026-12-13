from pathlib import Path
r=Path(__file__).resolve().parents[1]
h=(r/'Source/PluginProcessor.h').read_text()
c=(r/'Source/PluginProcessor.cpp').read_text()
st=(r/'Source/SidMidiNoteState.h').read_text()
assert 'SidMidiNoteState heldNotes;' in h
assert 'heldNotes.noteOn(mode,ch,note,filterLegato)' in c
assert 'heldNotes.noteOff(midiMode,channel,note)' in c
# Legacy Chord shares Op1 legato; Dual Chord 6 does so only with Op1 Master.
assert 'param((mode==1||(dualRenderOwner==this&&mode==2&&chordMaster()))?10:10+i)' in c
assert 'filterEnvelope.noteOn(false);' in c
assert 'pressedCounts' in c
assert 'static constexpr int capacity = 16' in st
assert 'removeNewest(int note)' in st
assert 'for(int i=count-1;i>=0;--i)' in st
assert 'Source/SidMidiNoteState.h' in (r/'CMakeLists.txt').read_text()
assert 'SidMidiNoteStateTest' in (r/'.github/workflows/build-windows.yml').read_text()
# Normal Dual modes remain shared; Tracker can be enabled independently per chip.
ed=(r/'Source/PluginEditor.cpp').read_text()
assert 'controls.push_back(synthChip?dualMode2:dualMode1);' in ed
assert 'dualPerformanceModes' in c
assert 'dualRenderMode=mode1;second.dualRenderMode=mode2;' in c
assert 'const std::array<int,4> routing{{ch1,six?ch1:ch2,mode1,mode2}};' in c
assert c.count('liveSynthVoiceSeed(i,synthOnlyEngine)')==2
assert 'dispatchChip(*this,trackerMode,ch1);dispatchChip(second,trackerMode2,ch2);' in c
assert 'second.tickSoundTracker(bpm)' in c
assert 'dualEngine->soundTrackerParent=this;' in c
assert 'soundTrackerOpId(id,soundTrackerParent!=nullptr,op)' in h
assert 'std::array<SoundTrackerLane,3> soundTrackerLanes' in h
assert 'soundTrackerOperatorParameter(index,op)' in c
assert 'e.onMidi(juce::MidiMessage::noteOn(op+1,base' in c
assert 'e.onMidi(juce::MidiMessage::noteOff(op+1,t.activeNote))' in c
assert 'soundTrackerParent?soundTrackerParent->soundTrackerBank:soundTrackerBank' in c
assert 'ensureDual(soundTrackerDualMode2,1.f)' in c
assert 'dualEngine->clearSoundTrackerEngine()' in c
assert 'soundTrackerOpId(id,second,op)' in ed
assert 'soundTrackerCorrespondingChip(previous,dual&&synthChip==1)' in ed
print('MIDI note-stack, shared Dual mode and seed wiring checks passed')
