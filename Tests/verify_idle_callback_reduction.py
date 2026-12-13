from pathlib import Path
r=Path(__file__).resolve().parents[1]
p=(r/'Source/PluginProcessor.cpp').read_text()
h=(r/'Source/PluginProcessor.h').read_text()
block=p[p.index('void BiscotProcessor::processBlock('):p.index('// Nothing in this serializer')]
assert block.count('->getPosition()')==2 # one actual call, one unevaluated decltype
assert block.count('getPlayHead()')==1
assert 'renderDualSynth(buffer,midi,bpm,playing)' in block
assert 'songRequested.exchange(0' in block and 'trackerRequested.exchange(0' in block
assert 'clockSidFx' in block and 'applyMonitorVolume(buffer)' in block
D=p[p.index('void BiscotProcessor::renderDualSynth('):p.index('void BiscotProcessor::processBlock(')]
assert D.index('renderDigiBlock(buffer,midi,&auxiliaryRenderNeeded)')<D.index('if(midi.isEmpty()&&idleSleep.asleep&&second.idleSleep.asleep&&!auxiliaryRenderNeeded&&!soundTrackerClock.transport.running&&!second.soundTrackerClock.transport.running)')<D.index('auto mainOut=getBusBuffer')
assert D.index('renderFragmentBlock(buffer,midi,&auxiliaryRenderNeeded)')<D.index('if(midi.isEmpty()&&idleSleep.asleep&&second.idleSleep.asleep&&!auxiliaryRenderNeeded&&!soundTrackerClock.transport.running&&!second.soundTrackerClock.transport.running)')
assert 'dualRenderOwner=&second;second.advanceIdleLfos(buffer.getNumSamples());' in D
for name in ('Digi','Fragment'):
    assert f'void render{name}Block(juce::AudioBuffer<float>&,const juce::MidiBuffer&,bool* auxiliaryRenderNeeded=nullptr);' in h
D=p[p.index('void BiscotProcessor::renderDigiBlock('):p.index('bool BiscotProcessor::importDigiFile(')]
assert D.index('digiSampler.reset()')<D.index('if(midi.isEmpty()&&digiPreview.load()<0&&!digiSampler.active())return;')<D.index('if(auxiliaryRenderNeeded)*auxiliaryRenderNeeded=true;')<D.index('digiPreview.exchange(-1)')
F=p[p.index('void BiscotProcessor::renderFragmentBlock('):p.index('void BiscotProcessor::getStateInformation(')]
assert F.index('if(midi.isEmpty()&&fragmentStatus.load()==0)return;')<F.index('if(auxiliaryRenderNeeded)*auxiliaryRenderNeeded=true;')<F.index('getBusBuffer')
print('OK: one host snapshot, guarded auxiliary idle paths, Dual silent mixer bypass, transport and FX wiring')
