"""Source wiring regression checks, not a JUCE or NVDA runtime test."""
from pathlib import Path
root = Path(__file__).resolve().parents[1]
panel = (root / 'Source/SidPlayerFxPanel.h').read_text()
rack = (root / 'Source/SidPlayerFx.h').read_text()
processor = (root / 'Source/PluginProcessor.cpp').read_text()
for token in ('pluginSearch{*this,"Search VST3"}', '&find,&pluginSearch,&plugins,&browse',
              'filterModules();pluginSearch.grabKeyboardFocus()', 'path.containsIgnoreCase(word)',
              'plugins.addItem(file.getFileNameWithoutExtension(),i+1)',
              'plugins.setEnabled(count>0)', 'plugins.setSelectedId(first,juce::dontSendNotification)',
              'const int i=plugins.getSelectedId()-1', 'module(modules[i])',
              'if(filteredQuery!=pluginSearch.getText())filterModules()',
              'if(loadSingle&&count==1)', 'if(count==0){speak("No matching VST3 modules")',
              'source==&pluginSearch&&k!=K::tabKey', 'focusResults(false)', 'focusResults(true)',
              'source==&pluginSearch||source==&plugins||source==&types'):
    assert token in panel, token
assert 'descriptions.clear();types.clear(juce::dontSendNotification);plugins.clear' in panel
assert 'SIDPlayerFX.xml' not in rack
assert 'juce::TemporaryFile temp(file)' not in rack
assert 'replace(i,std::move(s));return changed();' in rack
assert 's.state.fromBase64Encoding' in rack
assert 's.instance=instantiate(s.saved,s.error)' in rack
timer=processor.split('void BiscotProcessor::timerCallback(){',1)[1]
assert 'sidPlayerFx.restore();' in timer and timer.index('sidPlayerFx.restore();')<timer.index('serviceNativeTrackerSongWarm();')
assert 'sidPlayerFx.prepare(sr,maxBlock);' in processor
assert 'tree.removeProperty("fxChain",nullptr)' in processor and 'migrateSidSongFx(tree)' in processor
assert 'entry.setProperty("fxState",SidPlayerFx::encode(sidPlayerFx.snapshot()),nullptr)' in processor
assert 'restoreSidFx(tree,entry);restoreSidMix(entry)' in processor
assert 'sidPlayerFx.setSnapshot({});' in processor
assert 'captureSidFx();tracks.clear()' in processor
assert 't.effects=SidPlayerFx::decode(e.getProperty("fxState").toString())' in processor
assert 'auto fxGuard=sidPlayerFx.beginBlock()' in processor
assert 'sidPlayerFx.processLocked(fxView,&fxRouting,silence,sidComparingOriginal())' in processor
export=(root/'Source/SidWavExport.h').read_text()
player=(root/'Source/SidPlayerPanel.h').read_text()
assert 'SidPlayerFx::cloneForExport(track.effects,rate,fxError)' in player
assert 'track<chains.size()?chains[track].get():nullptr' in export
assert 'startGate.reset(latency())' in rack and 'audio.clear(0,mute)' in rack
print('OK: VST3 search, independent per-song topology and state, independent export and start gate wiring')
# TEST31.26: topology mutations only touch the active row; export uses each row's full rack.
edit=processor.split('juce::String BiscotProcessor::editSidFxTopology',1)[1].split('void BiscotProcessor::restoreSidFx',1)[0]
assert 'for(int row=0;row<tree.getNumChildren();++row)' not in edit
assert 'tree.getChild(sidLoadedRow.load())' in edit
assert 'slot.identity=juce::Uuid().toString()' in processor
assert 'if(changedTopology)needsReset.store(true)' in rack
