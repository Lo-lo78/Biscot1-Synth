from pathlib import Path
s=Path('Source/SidPlayerPanel.h').read_text();p=Path('Source/PluginProcessor.cpp').read_text();h=Path('Source/HvscManager.h').read_text();a=Path('Source/HvscArchive.h').read_text()
assert 'Dialog::lengths' not in s and 'Import Songlengths / STIL (legacy)' not in s
assert 'if(!hvscJob){try{hvscLocal=hvsc::installed' in s and 'startHvsc();' in s
assert 'getChildFile("HVSC")' in s and 'menu.addItem(2,hvscLocal==0?"Download HVSC":"Download update")' in s
assert 'proc.refreshSidLengths();syncPlaylist();syncSongs();' in s
assert 'manualLengthMs' in p and 'sidHvscDocument("Songlengths.md5")' in p and 'record.database=ms' in p
assert 'protectFiles(source)' in a and 'fs::rename(source,root)' in a
assert 'hvsc::publish(source,root,remote.version)' in h and 'hvsc::recover(root)' in h
assert 'juce::InterProcessLock' in h and 'hvscPath(directory.getChildFile("HVSC"))' in h
print('OK HVSC activation, menu, independent root, staged update and database integration')
