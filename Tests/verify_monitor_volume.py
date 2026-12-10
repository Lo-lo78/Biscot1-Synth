from pathlib import Path
r=Path(__file__).resolve().parents[1]
def read(f):return (r/f).read_text(encoding='utf-8')
p=read('Source/PluginProcessor.cpp'); h=read('Source/PluginProcessor.h'); s=read('Source/SidPlayerPanel.h'); a=read('Source/PortablePlayerMain.cpp'); k=read('Source/ShortcutPreferences.h')
assert 'monitorVolumeDefault=80, monitorVolumeStep=5' in read('Source/MonitorVolume.h')
assert 'globalVolumePreference().exchange(level' in p and 'GlobalVolume.txt' in p
gain_body=p.split('void BiscotProcessor::applyMonitorVolume(',1)[1].split('BiscotProcessor::BiscotProcessor()',1)[0]
assert 'isNonRealtime' not in gain_body and 'monitorRamp.setTarget(globalVolume())' in gain_body
assert 'buffer.applyGain(gain)' in gain_body and 'monitorRamp.next()' in gain_body
assert p.index('monitorOutputOnExit{monitorOutput}')<p.index('monitorOnExit{mixMonitor}')
assert 'buffer.applyGain(gain)' in p and 'buffer.getNumChannels()' in p
assert a.index('processor.processBlock(block,emptyMidi)')<a.index('l*=gain;r*=gain;')
for f in ['Source/SidWavExport.h','Source/SidOfflineRender.h','Source/ParameterCatalog.h','Source/SidPlayerParameters.h','Source/SidExportPlan.h']:
 assert 'globalVolume' not in read(f) and 'monitorVolume' not in read(f),f
assert '&playlist,&globalVolume,&info' in s and 'globalVolume.setRange(0,100,monitorVolumeStep)' in s
handler=s.split('bool handleKey(const juce::KeyPress& k,juce::Component* source,bool fromFx=false)',1)[1]
assert handler.index('changeGlobalVolume(')<handler.index('onHistoryCheckpoint') and handler.index('changeGlobalVolume(')<handler.index('syncSliceMode()')
assert 'onSlider&&volumeChord.mods==0' in handler and 'changeGlobalVolume(volumeChord.code==juce::KeyPress::upKey?1:-1)' in handler
assert 'if(up||down){changeGlobalVolume(up?1:-1);return true;}' in handler
assert 'changeSongVolume' not in s and 'globalMonitorKeys' in k
assert 'class ExportChoiceDialog final : public juce::Component' in s and 'class ExportChoiceDialog final : public KeyboardAlertWindow' in s
assert 'addAndMakeVisible(*dialog);dialog->setBounds(getLocalBounds());' in s
assert 'if(embeddedExport)return embeddedExport->dispatchKey(k);' in s
assert 'if(embeddedExport)return; // keep the underlying controls hidden' in s
assert 'safe->restoreEmbeddedExport();' in s and 'handler->grabFocus()' in s
print('OK monitoring gain isolation, same output gain for realtime and offline host renders, portable final gain, shortcut and export focus wiring')
