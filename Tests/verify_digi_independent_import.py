from pathlib import Path
root=Path(__file__).resolve().parents[1]
read=lambda p:(root/p).read_text(encoding='utf-8')
p=read('Source/PluginProcessor.cpp'); e=read('Source/PluginEditor.cpp'); h=read('Source/SidDigiSampler.h'); panel=read('Source/SidPlayerPanel.h')
assert 'queueDigiExtraction' not in p and 'extractCurrentDigi' not in p+panel
assert 'importDigiFile' not in panel and 'sidCtlExtractDigi' not in panel
assert 'safe->proc.importDigiFile(file)' in e
assert 'using DigiBank=std::vector<DigiSample>' in h
assert 'for(int i=0;i<int(bank->size());++i)' in p
s=p.split('juce::ValueTree BiscotProcessor::serializeDigiBank()',1)[1].split('void BiscotProcessor::restoreDigiBank',1)[0]
assert 'if(!s.pcm)continue;' in s and 'slot.setProperty("pcm"' in s and 'slot.setProperty("low",s.low' in s
assert 'if(s.low<0)' not in s
assert 'version==1||version==2||version==3' in p
preset=p.split('void BiscotProcessor::getSynthPresetInformation',1)[1].split('void BiscotProcessor::setSynthPresetInformation',1)[0]
assert 'serializeDigiBank()' in preset and 'stripPlayerState(tree)' in preset
print('OK: independent Digi import, dynamic bank and unmapped PCM preset serialization wiring')

assert 'extractEmbeddedDigi(source)' in p and 'setThcmCapture' in p
assert 'for(unsigned song=1;song<=songs' in p and 'scanSilent(target-elapsed' in p
assert 'digiMaxFrames=10*digiSampleRate' in h
assert 'inline std::optional<EmbeddedDigiBank> polly' in read('Source/SidEmbeddedDigi.h')
assert 'inline std::optional<EmbeddedDigiBank> thcm' in read('Source/SidEmbeddedDigi.h')
print('OK: direct sample banks and multi-chip/multi-subsong DAC fallback')
