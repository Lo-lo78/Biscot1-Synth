"""Source-level UI wiring checks; not a runtime NVDA test."""
from pathlib import Path
r=Path(__file__).resolve().parents[1]
s=(r/'Source/SidPlayerPanel.h').read_text(encoding='utf-8')
e=(r/'Source/PluginEditor.cpp').read_text(encoding='utf-8')
for token in ['struct Grid final : juce::ComboBox','struct Value final : juce::Slider','struct Edit final : juce::TextEditor','rowsPerColumn=8','if(n==selected)return','if(n<1||n>8||n==page)return','code==K::tabKey&&ctrl&&!alt','matches("sidCtlOpen")','matches("sidCtlSubsong")','matches("sidCtlPlay")','matches("sidCtlPause")','matches("sidCtlAuto")','proc.toggleReaperEnvelopeActive(p)','moveGrid(-1,0)','moveGrid(1,0)','moveGrid(0,-1)','moveGrid(0,1)','grid.setSelectedId(n+1,juce::dontSendNotification)','if(onClose)onClose()','proc.stopNativeSid()','proc.setNativeSidPlaying(false)','proc.setNativeSidPlaying(true)']:
    assert token in s, token
assert 'sidPanel->shortcutSettings=&shortcutSettings' in e
assert 'std::array<juce::TextButton,sidPlayerParameters.size()>' not in s
assert 'sidPanel->setVisible(false);showSynthWidgets(true)' in e
assert 'proc.leaveSidMode();sidPanel->setVisible(false)' in e
assert 'unloadButton' not in s
assert 'struct PlaylistList final : juce::ListBox' in s
assert 'canSelectMultipleItems' in s
assert 'returnFocus->grabKeyboardFocus()' in s
assert 'code==K::deleteKey' in s
print('OK: SID player grid controls, section boundaries, transport and automation wiring')

for token in ['lengthMode.addItem("Manual",2)', 'beginDurationEdit(&playlist)', 'beginDurationEdit(&songs)', 'finishDurationEdit(true)', 'finishDurationEdit(false)', 'durationReturn->grabKeyboardFocus()', 'proc.sidSubsongLength(i)', 'proc.setSidManualLength(ms)']:
    assert token in s, token
p=(r/'Source/PluginProcessor.cpp').read_text(encoding='utf-8')
for token in ['Songlengths_User.tsv', 'cacheSidEntryLengths', 'createMD5New(key)', 'entry.setProperty("startSong"', 'rec.manual=ms', 'effectiveSidLength(personalSidLengths', 'entry.setProperty("md5"']:
    assert token in p, token
print('OK: personal song lengths and manual edit routing')

# TEST08: source-level routing for per-entry memory and decimal cutoff.
params=(r/'Source/SidPlayerParameters.h').read_text(encoding='utf-8')
for token in ['SidPlayerParameter,63', '"SID Cutoff Offset",6,-100,100,0.01f,0','sidLPGain','sidBPGain','sidHPGain']:
    assert token in params,token
for token in ['playlist.setTitle(', 'updateCurrentRowAccessibility();', 'formatted(i,proc.sidValue(i))','void setValue(double n','text.getDoubleValue()', 'value.setRange(d.min,d.max,d.step)']:
    assert token in s,token
for token in ['bool BiscotProcessor::captureSidMix()', 'void BiscotProcessor::restoreSidMix(', 'for(size_t i=1;i<sidPlayerParameters.size();++i)', 'restoreSidMix(entry);', 'if(captureSidMix()){sidMixDirty=true;', 'captureSidMix();\n auto tree=sidPlaylistTree();if(!tree.isValid())return "No playlist";', 'sidSession->setFilterGains(sidValue(47)/100.,sidValue(48)/100.,sidValue(49)/100.)', 'param(262)/100.,param(263)/100.,param(264)/100.']:
    assert token in p,token
assert 'if(sidMixSwitching.load())return;' in p
print('OK: TEST08 current row title, decimal cutoff, mix snapshot and recall, independent filter gains')
# TEST09: native dialog return must not reopen the player, and all six stereo buses exist.
for token in ['lastFocus=focused','returningFromDialog=true','safe->chooser.reset();safe->restoreFocus();','returnFocus->grabKeyboardFocus()','handler->grabFocus()','restoreAfterHostFocus()']:
    assert token in s,token
assert 'sidPanel->restoreAfterHostFocus()' in e
assert '.withOutput("Output 11/12",juce::AudioChannelSet::stereo(),false)' in p
assert 'l.outputBuses.size()!=6' in p
assert 'sidSession->render(l,r,count,1.f,sidStems,&advanced)' in p
print('OK: native dialog focus restoration and six stereo output buses')

# TEST10: choice IDs, accessible labels, per-song recall and host order.
for token in ['sidOp1Output','sidOp2Output','sidOp3Output','sidFilterOutput','sidDigiOutput','sidDelayOutput','1/2|3/4|5/6|7/8|9/10|11/12']:
    assert token in params,token
assert 'id.endsWith("Output")' in s
assert p.index('if(d.index>=262&&d.index<=264)addCatalogParameter(d)') < p.index('for(size_t i=sidOutputFirst;')
assert 'sidSession->setOutputRouting(routing)' in p
assert 'if(dl)dl[i]+=a-l[i]' in p
print('OK: TEST10 exclusive routing, wet return and stable parameter order')

# TEST11 synth output IDs, order and accessible pages.
cat=(Path(__file__).resolve().parents[1]/'Source/ParameterCatalog.h').read_text()
for i,name in enumerate(('Op1 Output','Op2 Output','Op3 Output','Filter Output Routing'),265):
    assert f'{{{i}, "{name}",' in cat
assert p.index('for(size_t i=sidOutputFirst;') < p.index('if(d.index>=265)addCatalogParameter(d)')
assert '||i==268)g=4' in e
assert 'const auto routed=synthBusMix(routes,sources);' in p
assert 'put(extraOut,stems[8],stems[9])' in p
print('OK: TEST11 append-only main synth routing and sixth bus')

# TEST12: scoped accelerators, focus areas, transport and seek.
for token in ['lastFocus=&openButton','openButton.grabKeyboardFocus()','safe->lastFocus=&safe->playlist','gridFocus, playerFocus','rememberFocus(source)','toPlayer?"Player. ":"Grid. "','proc.selectSidEntry(row,true)','proc.seekNativeSid(matches("sidCtlBack")?-5000:5000)','shortcutSettings->assigned(chord,true)','shortcutSettings->original(chord,true)','matches("sidCtlList")','matches("sidCtlLengthMode")','matches("sidCtlPlaylistSave")']:
    assert token in s,token
for token in ['pauseButton','stopButton','closeButton','Alt+Space: Stop']:
    assert token not in s,token
for token in ['keepTransport&&sidTransportPlaying()','loadNativeSid(juce::File(path),song,true)','sidSession->render(block[0].data(),block[1].data(),count,1.f,buses,&advanced)','serviceSidSeek();','if(sidStopped||sidSeekTarget<sidRendered)','sidSeekTarget>=0','subsongs']:
    assert token in p,token
print('OK: TEST12 player focus, scoped commands, play-state preservation, SID seeking and list metadata')

# TEST13: append-only transport controls, stable 0/1 transport, and offline render.
assert 'sidLegacyCount=56' in params
for token in ['sidSongStep','sidSubsongStep','sidSeekStep','sidSpeed','sidTempoSync','sidSourceBpm','sidIsMixParameter','sidPlaybackRate']:
    assert token in params,token
assert p.index('if(d.index>=265)addCatalogParameter(d)') < p.index('for(size_t i=sidLegacyCount;')
for token in ['sidNavigationPending','sidSession->setPlaybackRate(speed,rates.tempo)','sidRendered+=advanced','sidValue(0)*2.f','if(!sidIsMixParameter(i))continue;']:
    assert token in p,token
for token in ['matches("sidCtlSlower")','matches("sidCtlFaster")','exportMenu()','Stereo and Multitrack WAV','std::make_unique<SidWavExportJob>']:
    assert token in s,token
print('OK: TEST13 appended transport controls, speed, BPM reference, offline export wiring')

# TEST14: named exports and simultaneous real output capture.
offline=(r/'Source/SidOfflineRender.h').read_text(encoding='utf-8')
export=(r/'Source/SidWavExport.h').read_text(encoding='utf-8')
for token in ['sidExportRoutes{1,2,3,4,5}', 'multitrack?sidExportRoutes:originalRoutes', 'renderBuses', 'multitrack?0:delayOutput']:
    assert token in offline,token
for token in ['askExportName','Enter render name','SidExportMode::both']:
    assert token in s,token
for token in ['getChildFile("Stereo")','getChildFile("Multitrack")','render->renderBuses(audio,n)','audio[2*j]','06 Digi']:
    assert token in export,token
print('OK: TEST14 named stereo and six-bus exports')

# TEST15: separate timeline tempo, accessible metadata, and audible worker seek.
for token in ['sidTempoIndex=62','"sidSpeed","SID Varispeed"','"sidTempo","SID Tempo"','sidPlaybackRates']: assert token in params,token
for token in ['setReadOnly(true)','matches("sidCtlInfo")','SystemClipboard::copyTextToClipboard(info.getText())','matches("sidCtlExport")','kind==Dialog::playlistOpen','proc.setSidValue(sidTempoIndex,next)']: assert token in s,token
for token in ['sidSeekWorker=std::thread','sidSeekWake.notify_one()','sidSession->setScanRate(scan)','sidPreviewCount','nativeSidInformation()','sidSession->setPlaybackRate(speed,rates.tempo)']: assert token in p,token
print('OK: TEST15 tempo and varispeed, metadata, worker seek and audible preview')
