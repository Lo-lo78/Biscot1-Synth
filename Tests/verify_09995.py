"""0.99.95 production wiring, complemented by real DSP and JUCE tree tests."""
from pathlib import Path
root=Path(__file__).resolve().parents[1]
read=lambda p:(root/p).read_text(encoding="utf-8")
panel=read("Source/SidPlayerPanel.h"); proc=read("Source/PluginProcessor.cpp")
native=read("Source/SidNativeSession.h"); trace=read("Source/SidMultiTraceSession.h")
params=read("Source/SidPlayerParameters.h"); contents=read("Source/SidPlaylistContent.h")
assert 'sidMaster","Song Volume"' in params
assert 'sidChipVolumeFirst=sidOplDelaySend+1' in params
assert 'i>=sidOplFirst&&i<=sidOplDelaySend' in params
assert proc.index("addCatalogParameter(dawTransportTargetDef)")<proc.index("for(size_t i=sidChipVolumeFirst;i<sidPlayerParameters.size();++i)addSidParameter")
assert "device.setChipGain(sidValue(sidChipVolumeFirst)/100.f)" in proc
assert "session.setChipGain(v(sidChipVolumeFirst)/100.f)" in read("Source/SidOfflineRender.h")
assert native.index("frame(k);if(chipGains[0]!=1.f)")<native.index("pending[k][c]+=fm[c]")
assert "sidScaleStereoMatrix" in native and "sidScaleStereoMatrix" in trace
assert "gain*chipGains[0]" in trace
assert "sidAdjacentOperator(chip,page,int(sidChips()),dir)" in panel
assert "sidAdjacentPhysicalChip(chip,int(sidChips()),dir)" in panel
assert "hybridMasterSliceGroups" in panel
assert 'matches("sidCtlPlaylistCloseAll")' in panel
assert "if(!proc.sidAllPlaylistsDirty()){closeAllPlaylistsNow();return;}" in panel
assert "if(error.isEmpty()&&closeAfterSave){safe->closeAllPlaylistsNow();return;}" in panel
assert "if(result==0){safe->restoreFocus();return;}if(result==2)" in panel
close=proc.split("void BiscotProcessor::closeAllSidPlaylists(){",1)[1].split("void BiscotProcessor::parkSidPlaylist",1)[0]
assert "closeNativeSid()" in close and "sidSavedPlaylists.clear()" in close and "deleteFile" not in close
dirty=proc.split("bool BiscotProcessor::sidAllPlaylistsDirty(){",1)[1].split("void BiscotProcessor::closeAllSidPlaylists",1)[0]
assert "sidPlaylistTabCount()" in dirty and "sidPlaylistTabTree(i)" in dirty and "sidImportContentUnchanged" in dirty
assert 'row.removeProperty("locked",nullptr)' in contents and "sidSavedContentComparison" in contents
assert panel.index("report(proc.captureFragment())")<panel.index("beginDurationEdit(&playlist)")
portable=read("Source/PortablePlayerMain.cpp")
assert "fragmentPanel->setVisible(false)" in portable
assert "safe->openFragments(true)" in portable and "juce::MessageManager::callAsync" in portable
assert "populateGroup();refreshDigiList();" in read("Source/PluginEditor.cpp")
print("OK 0.99.95 independent chip gain, navigation, deferred Portable capture and loss-safe playlist close")
