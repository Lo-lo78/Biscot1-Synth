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
assert 'SIDPlayerFX.xml' in rack
assert 'juce::TemporaryFile temp(file)' in rack
assert 'if(!ready.load()||offline)return' in rack
assert 'replace(i,std::move(s));return persist();' in rack
assert 's.saved.state.fromBase64Encoding' in rack
assert 's.instance=instantiate(s.saved,s.error)' in rack
assert 'void BiscotProcessor::timerCallback(){\n sidPlayerFx.restore();' in processor
assert 'sidPlayerFx.prepare(sr,maxBlock);' in processor
print('OK: search focus, filtered module ID mapping, no-match safety and global restore/persist wiring')
