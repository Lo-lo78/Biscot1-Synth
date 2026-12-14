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

# 0.99.10 TEST13: asynchronous loading and completion for both entry paths.
start=e.split('void BiscotEditor::startDigiImportAfterFocus(',1)[1].split('void BiscotEditor::announceDigiImportResult(',1)[0]
assert 'peer->isFocused()' in start and 'handler->getNativeImplementation()' in start
assert 'safe->proc.importDigiFile(file)' in start and '"Loading Digi samples"' in start
assert 'safe->enterDigiAfterImport=started&&fromEmpty' in start
assert 'true);' in start
poll=e.split('void BiscotEditor::timerCallback()',1)[1].split('if(digiMappingOpen)',1)[0]
assert 'digiSpeechReady' in poll and 'std::exchange(enterDigiAfterImport,false)' in poll
assert poll.index('announceDigiImportResult(digiImportMessage(result,proc.digiCount()))')<poll.index('sidPanel->refresh();return;')
assert 'refreshDigiList()' in poll and 'openSamplerPage(4)' in poll
print('OK TEST13: focus-aware Digi loading and completion in both import paths')

# TEST32.26: optional reuse of the loaded source; no change to extraction.
current=e.split('juce::File BiscotEditor::currentDigiSource()',1)[1].split('void BiscotEditor::openDigiSamples',1)[0]
assert 'proc.sidActive.load()' in current and 'proc.sidIsCapturedItem()' in current
assert 'file.existsAsFile()' in current and 'file.hasFileExtension("sid")' in current
assert 'if(file==juce::File{})return;' in current and 'proc.importDigiFile(file)' in current
assert 'digiPendingJobs.load()>0' in current
assert 'canEnterSampler(int target){return target==4||target==13;}' in e
assert 'digiCurrent.triggerClick()' in e and 'focusSamplerList(true)' in e
print('OK TEST32.26: current SID import and keyboard entry')
