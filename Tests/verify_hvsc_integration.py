from pathlib import Path
import re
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
# Match the full build (not a --target smoke build), independently of the
# parallelism and optional MSBuild flags. Keep the early link test mandatory.
full_build = re.search(r'^\s*run:[ \t]+cmake --build build --config Release --parallel [0-9]+(?:[ \t]+[^\r\n]*)?$', workflow, re.MULTILINE)
assert full_build is not None, 'Full Windows Release build step missing'
assert workflow.index('--target HvscArchiveTest') < full_build.start()
assert workflow.index('HvscArchiveTest.exe') < full_build.start()
print('OK HVSC static CRT, BCrypt linkage and early Windows link test wiring')

# TEST31.99: never allow native file selection into an active install;
# keep a real modal progress window through extraction and database refresh.
d=Path('Source/PlayerOperationDialog.h').read_text();f=Path('Source/PortablePlayerMain.cpp').read_text();ff=Path('Source/PortableFfmpegInstaller.h').read_text()
assert 'if(hvscLocal>0&&!collectionInstalling())menu.addItem(1,"Open HVSC")' in s
assert 'if(id==1&&!safe->collectionInstalling()&&safe->hvscLocal>0)' in s
assert 'if(chooser||collectionInstalling()||sidImportJob||durationDialog)return;' in s
assert 'hvscDialog=dialog;dialog->enterModalState(true,nullptr,true)' in s
assert 'finishOperationDialog(hvscDialog);restoreFocus()' in s
assert 'progress.store(101);hvsc::publish' in h
assert 'addProgressBarComponent(fraction)' in d and 'requestCancel();return true;' in d and 'exitModalState' not in d
assert 'proc.signalDownloadComplete()' in s and 'processor.signalDownloadComplete()' in f
assert 'waves.pulseMip' in Path('Source/SidDownloadNotice.h').read_text() and 'downloadNotice.next(*liveWaveTables,sampleRateHz)' in p and 'if(isNonRealtime()||!liveWaveTables)return;' in p
assert 'ffmpegDialog=dialog;dialog->enterModalState(true,nullptr,true)' in f and 'progress.store(int(std::min<juce::int64>' in ff
# Multi-file import: never use the live ValueTree on the worker, and commit
# exactly once after native FileChooser callback has returned.
assert 'safe->chooser.reset();safe->startSidImport(std::move(results))' in s
assert 'BiscotProcessor::prepareSidFiles(files,' in s and 'proc.commitSidFiles(std::move(sidImportJob->result),sidImportAppendAtEnd)' in s
prep=p.split('BiscotProcessor::SidImportResult BiscotProcessor::prepareSidFiles(',1)[1].split('juce::String BiscotProcessor::commitSidFiles',1)[0]
assert 'state.state' not in prep and 'sidPlaylistTree()' not in prep and 'selectSidEntry(' not in prep
assert 'rows.push_back(std::move(entry))' in prep
refresh=p.split('void BiscotProcessor::refreshSidLengths()',1)[1].split('juce::String BiscotProcessor::importSidLengths',1)[0]
assert refresh.count('prepareHvscDurationDatabase()')==1
lookup=p.split('int BiscotProcessor::lookupHvscDuration(',1)[1].split('void BiscotProcessor::leaveSidMode',1)[0]
assert 'getLastModificationTime' not in lookup
print('OK modal download, completion cue, detached bulk SID import and database reuse')

# TEST32.00: append only new rows, without a second file read for absent lengths.
assert 'refreshSidLengths(firstAdded,&result.embeddedLengths)' in p
assert 'const bool fullRefresh=!embeddedLengths||newVersion;' in p
assert 'for(int i=first;i<tree.getNumChildren();++i)' in refresh
assert 'if(fullRefresh){' in refresh and 'expandSidPlaylistRows(tree)' in refresh
assert 'result.embeddedLengths.push_back(sidV5EmbeddedLengthMs' in prep
assert 'ms<=0&&embeddedHint!=-2' in p
assert 'copySidToPreparedFolder(folder,data,f.getFileName())' in prep
assert 'if(!panel.bulkImportInProgress())checkpointHistory();' in f
assert 'if(!changed&&!force)return;' in f
assert 'lastHistoryTick' not in f
assert 'if(left.isEquivalentTo(right))continue;' in p
assert 'if(left.getNumChildren()!=right.getNumChildren())return false;' in p
print('OK incremental import, embedded length reuse and sparse history checks')
