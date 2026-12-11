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

# Windows static CRT and system library link regression (TEST31.98).
cm=Path('CMakeLists.txt').read_text(); workflow=Path('.github/workflows/build-windows.yml').read_text()
assert 'MultiThreaded$<$<CONFIG:Debug>:Debug>' in cm
assert 'libarchive[lzma]:x64-windows-static\n' in workflow
assert '-DVCPKG_TARGET_TRIPLET=x64-windows-static\n' in workflow
assert 'target_link_libraries(BiscotHvscArchive INTERFACE bcrypt)' in cm
for target in ('Biscot1','Biscot1Player','HvscArchiveTest'):
    assert f'target_link_libraries({target} PRIVATE BiscotHvscArchive' in cm
assert workflow.index('--target HvscArchiveTest') < workflow.index('cmake --build build --config Release --parallel 4')
print('OK HVSC static CRT, BCrypt linkage and early Windows link test wiring')
