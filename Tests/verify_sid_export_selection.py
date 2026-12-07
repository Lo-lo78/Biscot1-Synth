"""TEST31.21: selection, one row per song, hierarchical keys, export rate."""
from pathlib import Path
r=Path(__file__).resolve().parents[1]
read=lambda f:(r/'Source'/f).read_text(encoding='utf-8')
p=read('SidPlayerPanel.h'); c=read('PluginProcessor.cpp'); e=read('SidWavExport.h')
assert 'names.add(songs[i]+".  "+(intro>0?' in p and '"Tail, "+pauseText(ms)+" seconds"' in p
assert 'displayRows.emplace_back(i,true)' not in p
assert 'sidExportRows(std::move(selectedSongs),proc.currentSidEntry(),int(playlistRows.size()))' in p
assert 'makeSidExportPlan(rows,tracks)' in p and 'for(int i:rows)' in c.split('BiscotProcessor::makeSidExportPlan',1)[1].split('BiscotProcessor::removeSidEntry',1)[0]
assert 'Entire playlist:' not in p and 'Current song:' not in p
assert 'cloneForExport(track.effects,rate,fxError)' in p and 'std::move(tracks),rate,proc.sidCurrentBpm.load()' in p
assert 'args.add("48000")' not in e and e.count('args.add(juce::String(int(std::lround(rate))))')==2
assert 'owner.accept(true)' in p and 'owner.accept(false)' in p and 'owner.back()' in p
assert 'else if(confirm){rateIndex=row;exitModalState(1);}' in p
print('OK TEST31.21: unified row, selected/current export, hierarchical navigation and independent rate')
