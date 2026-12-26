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
assert 't.positionPrefix=sidExportPositionPrefix(i,tree.getNumChildren())' in c
assert 'juce::String(t.positionPrefix.c_str())+title' in e
assert 'folder.getChildFile("audio")' in e and 'folder.getChildFile("sid")' in e
assert 'destination.getChildFile(base+suffix' in e and 'sidFolder.getChildFile(base+t.source.getFileExtension()).replaceWithData(data.getData(),data.getSize())' in e
assert 'else if(!t.traces.empty())' in e and 'else{juce::MemoryBlock data;' in e
listen=p.split('void listenExport(){',1)[1].split('void showExportComplete(){',1)[0]
assert 'renderFolder.getChildFile("audio")' in listen and 'folder.startAsProcess()' in listen
assert 'FileChooser' not in listen and 'restoreFocus()' not in listen
assert 'sidExportStereoFolder(audioFolder,mode)' in e and 'sidExportStemFolder(audioFolder,mode,base)' in e
assert 'if(stereo&&stereoFolder.createDirectory().failed())' in e and 'if(split&&stemFolder.createDirectory().failed())' in e
assert 'if(stereo)add(stereoFolder,{})' in e and 'if(split)for(unsigned j=0;j<7;++j)add(stemFolder,' in e
print('OK TEST31.58: original playlist positions, separate SID/audio folders, mode-specific audio layout, native file manager, selection and independent rate')

assert 'labels={"Stereo Mix, submenu","Seven Stereo Outputs, submenu","Stereo and Outputs, submenu"}' in p
assert 'return sidExportMenuMode(modeIndex);' in p
assert 'const bool stereo=mode!=SidExportMode::multitrack,split=mode!=SidExportMode::stereo;' in e
print('OK TEST31.59: stereo first, multitrack second, both third; exclusive writer selection')
