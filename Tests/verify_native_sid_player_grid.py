"""Source-level UI wiring checks; not a runtime NVDA test."""
from pathlib import Path
r=Path(__file__).resolve().parents[1]
s=(r/'Source/SidPlayerPanel.h').read_text(encoding='utf-8')
e=(r/'Source/PluginEditor.cpp').read_text(encoding='utf-8')
for token in ['struct Grid final : juce::ComboBox','struct Value final : juce::Slider','struct Edit final : juce::TextEditor','rowsPerColumn=8','if(n==selected)return','if(n<1||n>8||n==page)return','code==K::tabKey&&ctrl&&!alt','matches("sidCtlOpen")','matches("sidCtlPauseRow")','matches("sidCtlPlay")','matches("sidCtlPause")','matches("sidCtlAuto")','proc.toggleReaperEnvelopeActive(p)','moveGrid(-1,0)','moveGrid(1,0)','moveGrid(0,-1)','moveGrid(0,1)','grid.setSelectedId(n+1,juce::dontSendNotification)','if(onClose)onClose()','proc.stopNativeSid()','proc.pauseSidPlayer()','proc.setNativeSidPlaying(true)']:
    assert token in s, token
assert 'sidPanel->shortcutSettings=&shortcutSettings' in e
assert 'std::array<juce::TextButton,sidPlayerParameters.size()>' not in s
assert 'void BiscotEditor::closeSidPlayer()' in e and 'sidPanel->setVisible(false)' in e and 'showSynthWidgets(true)' in e
assert 'proc.leaveSidMode();sidPanel->setVisible(false)' in e
assert 'unloadButton' not in s
assert 'struct PlaylistList final : juce::ListBox' in s
assert 'canSelectMultipleItems' in s
assert 'returnFocus->grabKeyboardFocus()' in s
assert 'listMatches("sidCtlListDelete")' in s
print('OK: SID player grid controls, section boundaries, transport and automation wiring')

for token in ['lengthMode.addItem("Manual",2)', 'beginDurationEdit(&playlist)', 'dialog->addTextEditor("start"', 'dialog->addTextEditor("end"', 'safe->proc.setSidTrim(start,end)', 'safe->restoreFocus()']:
    assert token in s, token
p=(r/'Source/PluginProcessor.cpp').read_text(encoding='utf-8')
for token in ['Songlengths_User.tsv', 'cacheSidEntryLengths', 'createMD5New(key)', 'entry.setProperty("startSong"', 'sidValidTrim(start,end', 'effectiveSidLength(personalSidLengths', 'entry.setProperty("md5"']:
    assert token in p, token
print('OK: personal song lengths and manual edit routing')

# TEST08: source-level routing for per-entry memory and decimal cutoff.
params=(r/'Source/SidPlayerParameters.h').read_text(encoding='utf-8')
for token in ['SidPlayerParameter,2570', '"SID Cutoff Offset",6,-100,100,0.001f,0','sidLPGain','sidBPGain','sidHPGain']:
    assert token in params,token
for token in ['playlist.setTitle(', 'updateCurrentRowAccessibility();', 'formatted(i,gridValue(i))','void setValue(double n','text.getDoubleValue()', 'value.setRange(d.min,d.max,d.step)']:
    assert token in s,token
for token in ['bool BiscotProcessor::captureSidMix(bool includeFx)', 'void BiscotProcessor::restoreSidMix(', 'for(size_t i=1;i<sidPlayerParameters.size();++i)', 'restoreSidMix(entry);', 'storeSidRegions();captureSidMix();', 'storeSidRegions();captureSidMix();stripLegacySidMapping();\n auto tree=sidPlaylistTree();', 'device.setFilterGains(sidValue(47)/100.,sidValue(48)/100.,sidValue(49)/100.)', 'param(262)/100.,param(263)/100.,param(264)/100.']:
    assert token in p,token
assert 'if(sidMixSwitching.load()&&!songPriority&&dawRoute.allowLocalPlayer){clockSidFx(false);midi.clear();return;}' in p
print('OK: TEST08 current row title, decimal cutoff, mix snapshot and recall, independent filter gains')
# TEST09: native dialog return must not reopen the player, and all six stereo buses exist.
for token in ['lastFocus=focused','returningFromDialog=true','safe->chooser.reset();safe->restoreFocus();','returnFocus->grabKeyboardFocus()','handler->grabFocus()','restoreAfterHostFocus()']:
    assert token in s,token
assert 'sidPanel->restoreAfterHostFocus()' in e
assert '.withOutput("Output 11/12",juce::AudioChannelSet::stereo(),false)' in p
assert 'l.outputBuses.size()!=7' in p
assert 'sidSession->render(audio[0].data(),audio[1].data(),n,1.f,sidStems,&step,sendPtrs,fxTapPtrs)' in p
print('OK: native dialog focus restoration and seven stereo output buses')

# TEST10: choice IDs, accessible labels, per-song recall and host order.
for token in ['sidOp1Output','sidOp2Output','sidOp3Output','sidFilterOutput','sidDigiOutput','sidDelayOutput','1/2|3/4|5/6|7/8|9/10|11/12']:
    assert token in params,token
assert 'id.endsWith("Output")' in s
assert p.index('if(d.index>=262&&d.index<=264)addCatalogParameter(d)') < p.index('for(size_t i=sidOutputFirst;')
assert 'device.setOutputRouting(routing,mix!=nullptr)' in p
assert 'sidProcessWet(frame,sidDelay,blockOutput,bpm,blockMaster,blockWidth,&send)' in p
print('OK: TEST10 exclusive routing, wet return and stable parameter order')

# TEST11 synth output IDs, order and accessible pages.
cat=(Path(__file__).resolve().parents[1]/'Source/ParameterCatalog.h').read_text()
for i,name in enumerate(('Op1 Output','Op2 Output','Op3 Output','Filter Output Routing'),265):
    assert f'{{{i}, "{name}",' in cat
assert p.index('for(size_t i=sidOutputFirst;') < p.index('if(d.index>=265&&d.index<=268)addCatalogParameter(d)')
assert '||i==268||i==269)g=4' in e
assert 'const auto routed=synthBusMix(routes,sources);' in p
assert 'put(extraOut,stems[8],stems[9])' in p
print('OK: TEST11 append-only main synth routing and sixth bus')

# TEST12: scoped accelerators, focus areas, transport and seek.
for token in ['auto* target=static_cast<juce::Component*>(&playlist)','target->grabKeyboardFocus()','safe->lastFocus=&safe->playlist','gridFocus, playerFocus','rememberFocus(source)','announceArea(target)','proc.selectSidEntry(song,true)','sidSeekStepMs(proc.sidUserSeekSeconds.load())','shortcutSettings->assigned(chord,scope)','shortcutSettings->original(chord,scope)','matches("sidCtlList")','matches("sidCtlLengthMode")','matches("sidCtlPlaylistSave")']:
    assert token in s,token
for token in ['pauseButton','stopButton','closeButton','Alt+Space: Stop']:
    assert token not in s,token
for token in ['keepTransport&&sidTransportPlaying()','loadNativeSid(sidLibrary().getChildFile(name)','sidSession->render(nullptr,nullptr,count,1.f,{},&advanced)','serviceSidSeek();','const bool rewind=sidStopped||sidSeekTarget<sidRendered','sidSeekTarget>=0','Subsong ']:
    assert token in p,token
print('OK: TEST12 player focus, scoped commands, play-state preservation, SID seeking and list metadata')

# TEST13: append-only transport controls, stable 0/1 transport, and offline render.
assert 'sidLegacyCount=56' in params
for token in ['sidSongStep','sidSubsongStep','sidSeekStep','sidSpeed','sidTempoSync','sidSourceBpm','sidIsMixParameter','sidPlaybackRate']:
    assert token in params,token
assert p.index('if(d.index>=265&&d.index<=268)addCatalogParameter(d)') < p.index('for(size_t i=sidLegacyCount;')
for token in ['sidNavigationPending','sidSession->setPlaybackRate(speed,rates.tempo)','sidRendered+=advanced','sidValue(0)*2.f','if(!sidIsSongSetting(i))continue;']:
    assert token in p,token
for token in ['matches("sidCtlSlower")','matches("sidCtlFaster")','exportMenu()','Stereo and Outputs, submenu','std::make_unique<SidWavExportJob>']:
    assert token in s,token
print('OK: TEST13 appended transport controls, speed, BPM reference, offline export wiring')

# TEST14: named exports and simultaneous real output capture.
offline=(r/'Source/SidOfflineRender.h').read_text(encoding='utf-8')
export=(r/'Source/SidWavExport.h').read_text(encoding='utf-8')
for token in ['sidExportRoutes{1,2,3,4,5}', 'multitrack?sidExportRoutes:originalRoutes', 'renderBuses', 'multitrack?6:delayOutput']:
    assert token in offline,token
for token in ['askExportName','Enter render name','sidExportMenuMode(modeIndex)']:
    assert token in s,token
for token in ['if(stereo)add(stereoFolder,{})','destination.getChildFile(base+suffix','render->renderBuses(audio,n,&advanced,&fxTaps,&t.fade,sourcePosition-rate*sidRippleSeconds(t.slices,0.,sourcePosition/rate),fadeStart,fadeEnd,silence,sliceFades,sourcePosition)','audio[2*j]','j<7','currentTrack.store']:
    assert token in export,token
print('OK: TEST14 named stereo and seven routed output exports')

# TEST15: separate timeline tempo, accessible metadata and worker seek.
for token in ['sidTempoIndex=62','"sidSpeed","SID Varispeed"','"sidTempo","SID Tempo"','sidPlaybackRates']: assert token in params,token
for token in ['setReadOnly(true)','matches("sidCtlInfo")','SystemClipboard::copyTextToClipboard(info.getText())','matches("sidCtlExport")','kind==Dialog::playlistOpen','proc.setSidValue(sidTempoIndex,next)']: assert token in s,token
for token in ['sidSeekWorker=std::thread','sidSeekWake.notify_one()','sidSession->scanSilent(','if(sidSeekTarget>=0){clockSidFx(true);midi.clear();return;}','nativeSidInformation()','sidSession->setPlaybackRate(speed,rates.tempo)']: assert token in p,token
print('OK: TEST15 tempo and varispeed, metadata, worker seek and silent scanning')

# TEST17: adjustable silent seek, stable transport automation, and focus memory.
for token in ['sidSeekSpeedIndex=63','sidSeekSecondsIndex=64','"Seek Speed",1,1,64,1,32','"Seek Step",1,1,60,1,5','sidTransportGridValue','sidSeekWarmupSeconds']: assert token in params,token
for token in ['matches("sidCtlSeekInterval")','matches("sidCtlReset")','proc.sidPlayerUi.focus=id','proc.sidPlayerUi.selected=lastSelected','focusSlot(proc.sidPlayerUi.focus)','if(source==&edit){if(commitEdit(true))grid.grabKeyboardFocus();return true;}','sidTransportGridValue(proc.sidValue(i))']: assert token in s,token
for token in ['sidSession->scanSilent(left-rate*sidSeekWarmupSeconds,advanced)','seekStep*sidSeekStepMs(sidUserSeekSeconds.load())','sidSession->discardPendingAudio()','if(sidSeekTarget>=0){clockSidFx(true);midi.clear();return;}']: assert token in p,token
assert 'sidPreview' not in p
assert 'v<.25f?"Off":v<.75f?"Pause":"Play"' in p # host endpoints unchanged
shortcuts=(r/'Source/ShortcutPreferences.h').read_text(encoding='utf-8')
for token in ['sidCtlScanDown','sidCtlScanUp','sidCtlSeekStepDown','sidCtlSeekStepUp','sidCtlReset','sidSeekKeys']: assert token in shortcuts,token
print('OK: TEST17 seek settings, silence, focus memory, reset, preserved automation mapping')

# TEST18: same calibrated oscillator in synth and player, new main controls at tail.
wave=(r/'Source/SidWaveCore.h').read_text()
register=(r/'Source/SidRegisterSynth.h').read_text()
assert 'bool musicalPulse=true' in wave and 'SidResidPulseTables::prepare();' in wave and 'SidResidPulseTables::render(' in wave
assert 'double sample=waveCore.render(base,v.phase,' in p
assert 'settings.fuse(sample,noise)' in p and 'SidWaveCore::combineNoise(map[tonal]' in register
assert 'srcPhase,srcInc,!original&&(tonal&4)!=0' in register
assert p.index('for(size_t i=sidLegacyCount;') < p.index('if(d.index>=269&&d.index<=274)addCatalogParameter(d)')
for i,name in enumerate(('Filter Resonance Boost','Op1 Noise Combine','Op2 Noise Combine','Op3 Noise Combine'),269):
    assert f'{{{i}, "{name}",' in cat
assert 'param(269)/100.,engine==sidBiscotWarm8580,&liveFilterCoefficients[Path==SynthParamPath::generic?size_t(channel):0u])' in p
assert 'resonanceOffset,filterEngine==sidBiscotWarm8580,&playerFilterCoefficients)*filterOutputGain' in register
assert 'static_cast<SidFilterCore&>(filters[c]).process' in register
assert 'resonanceOffset,filterEngine==sidBiscotWarm8580)*filterOutputGain' in register
assert 'sidUsesResidFilter(engine)' in p and 'sidUsesResidFilter(filterEngine)' in register
assert '{295, "Filter Engine", 0.0f, 6.0f' in cat
for name in ('SID Filter Engine','SID 2 Filter Engine','SID 3 Filter Engine'):
    assert f'"{name}",6,0,6,1,1' in (r/'Source/SidPlayerParameters.h').read_text()
assert 'reSIDfp Very Dark|Biscot 8580 Warm' in (r/'Source/SidResidFilter.h').read_text()
assert 'resonance+15.*resonanceOffset' in (r/'Source/SidFilterCore.h').read_text()
print('OK: TEST18 shared mixed Pulse and noise DSP, resonance boost, append-only main controls')

# TEST23.1: host transport cannot depend on editor visibility.
block=p[p.index('void BiscotProcessor::processBlock'):p.index(' // UI -> audio command only;') ]
assert 'if(sidActive.load())' in block
assert 'if(sidMode.load()&&sidActive.load())' not in block
assert block.index('sidDawHostAction') < block.index('sidRenderRequested((sidMode.load()') < block.index('sidSession->render(')
assert 'sidMode.store(mode);state.state.setProperty("nativeSidMode",mode,nullptr);' in p
assert 'sidActive.store(true);sidMode.store(true)' not in p
assert 'if(!sidSession||!sidActive.load()){sidSeekTarget=-1;sidPreparingStart=false;return;}' in p
assert 'if(!sidAdvance.exchange(false)||!sidActive.load()||sidCommand.load()!=0)return;' in p
print('OK: TEST23.1 host transport is independent of panel visibility')

# TEST23.2: arbitration occurs before both audio paths, with no GUI requirement.
assert block.index('songHasTransportPriority(') < block.index('sidDawHostAction')
assert 'songPriority?SidHostAction::stop' in block
assert 'if(command&&!songPriority&&!suppressPlayer)' in block
assert 'if(!songPriority && !suppressPlayer && sidRenderRequested(' in block
assert 'sidTransportEngaged.store(true)' in block
assert 'rejectedSongTransport.store(rawSongTransport)' in block
assert 'rejectedSidTransport.store(requested)' in block
assert 'songRequested.exchange(0)' in block
assert 'if(proc.songTransportBlocksSid())' in s
assert 'return v<.25?0.:v<.75?.5:1.;' in params
print('OK: TEST23.2 mutual transport exclusion and consistent Off/Pause/Play order')

# TEST28: UI/processor wiring, not a substitute for host MIDI/NVDA tests.
for token in ['sidCtlLock','sidCtlPlaylistNew','grid.setVisible(show)']:
    assert token in s, token
for token in ['copy.removeProperty("autosave",nullptr)','cancelLiveCaptureLocked()','playerTrace->resetTrace()','liveCapture->finishLive()','samplerAuditionPage.load()']:
    assert token in p, token
assert 'samplerAuditionPage.store(0)' in e
print('OK: TEST28 live trace loops, MIDI page isolation, playlist protection and mapping wiring')

# TEST29: distinct sampler pages and contextual save routes.
nav=(r/'Source/SynthSectionNavigation.h').read_text()
assert 'g>=0&&g<13&&g!=4' in nav
assert 'if(next==4)next+=direction;' in nav
assert 'adjacentSynthSection(group,dir)' in e
for token in ['void BiscotEditor::openSamplerPage(int target)', 'void BiscotEditor::closeSamplerPage()', 'editorLastDigiParameter','editorLastFragmentParameter','matches("digiPage")||matches("fragmentPage")','if(presetBrowser->active())showSynthWidgets(false)']:
    assert token in e,token
assert 'if(code==K::tabKey&&ctrl&&!alt)return true;' in s
assert 'Definition {"save", "Save preset", {\'S\', ctrl}}' in shortcuts
assert 'Definition {"fragmentPage", "Open SID Fragments", {\'S\', alt}}' in shortcuts
assert 'Definition {"digiPage", "Open Digi Tune", {\'D\', alt}}' in shortcuts
assert 'Definition {"sidCtlPlaylistSave", "SID Player: Save Playlist", {\'S\', ctrl}}' in shortcuts
assert 'stripPlayerState(tree);' in p and 'serializeFragments()' in p and 'serializeDigiBank()' in p
assert 'for(const char* key:{"mapped","root","low","high"})e.removeProperty(key,nullptr)' in p
assert 'auto copy=tree.createCopy();copy.removeProperty("importCleanHash",nullptr);copy.removeProperty("autosave",nullptr);copy.removeProperty("explorerOpenPlaylist",nullptr);copy.removeProperty("trackerOpenPlaylist",nullptr);copy.setProperty("libraryFile",dest.getFileName(),nullptr)' in p
print('OK TEST29: distinct pages, independent parameter recall, contextual save and playlist mapping')

# TEST29.1: local tracker save/open bindings and independent scopes.
assert 'trackerPanel->shortcutSettings=&shortcutSettings;' in e
assert 'songPanel->shortcutSettings=&shortcutSettings;' in e
assert 'scopesOverlap(commandScope(i),commandScope(j))' in shortcuts
for panel,commands in [('TrackerPatternPanel.cpp',('patSave','patOpen','patSavePreset')),('TrackerSongPanel.cpp',('songSave','songOpen','songSaveAll'))]:
    content=(r/'Source'/panel).read_text()
    for cmd in commands:
        assert f'if(matches("{cmd}"))' in content
        assert f'Definition {{"{cmd}"' in shortcuts
    assert 'openSamplerPage' not in content
assert 'onOpenSampler(target)' in s and 'samplerPageForPlayer(chord,scope)' in s
print('OK TEST29.1: tracker library defaults and scoped customizable shortcuts')

# TEST30: page shortcuts and a three-group, row-safe shortcut editor.
import re
panel=(r/'Source'/'ShortcutEditorPanel.h').read_text()
main_pages_with_keys=re.findall(r'Definition \{"(synthPage\w+)", "[^"]+", \{K::F(\d+)Key, 0\}\}', shortcuts)
main_pages=[cmd for cmd,key in main_pages_with_keys]
assert [int(key) for cmd,key in main_pages_with_keys]==list(range(1,13))
assert len(main_pages)==12 and len(set(main_pages))==12
assert all(f'matches("{cmd}")' in e for cmd in main_pages)
for i in range(1,5):
    assert re.search(r'Definition \{"sidCtlPage'+str(i)+r'", "[^"]+", \{K::F'+str(i)+r'Key, 0\}\}', shortcuts)
    assert f'if(matches("sidCtlPage{i}"))directPage=' in s
for i in range(5,9):
    assert f'id=="sidCtlPage{i}"' in shortcuts
    assert f'if(matches("sidCtlPage{i}"))directPage=' not in s
for cmd in ('trackerPagePattern','trackerPageSong'):
    assert f'Definition {{"{cmd}"' in shortcuts
    for f in ('TrackerPatternPanel.cpp','TrackerSongPanel.cpp'):
        assert f'bindings.matches("{cmd}",shortcut)' in (r/'Source'/f).read_text()
assert 'trackerNavScope=4' in shortcuts
assert 'scopesOverlap(commandScope(i),scope)' in shortcuts
assert 'if(!shortcutSettings&&code>=K::F1Key' in s
assert 'if(!shortcutSettings&&alt&&shift' in s
for token in ('activeGroup=0','rememberedRows','definitionRow(list.getSelectedRow())','localRow(found)','switchGroup(next)','list.deselectAllRows()','editorGroup(i)==activeGroup','"Unassigned"','list.setTitle (title);'):
    assert token in panel, token
assert 'pending.change (row, chord)' in panel
assert 'const int row = definitionRow(list.getSelectedRow());' in panel
print('OK TEST30: all direct page bindings, three groups, scoped conflicts and local/global row mapping')

# TEST30.2: shared sampler entry keys with context-aware return.
assert 'sidPanel->onOpenSampler=[this](int target){openSamplerFromSidPlayer(target);}' in e
assert 'samplerReturnsToPlayer' not in e and 'resumeSidPlayer' not in e
assert 'proc.leaveSidMode();sidPanel->setVisible(false)' in e
assert 'samplerGridOpen=false;group=target;' in e
assert 'showSynthWidgets(false);sidPanel->activate()' in e
assert 'group=isSynthGroup(synthReturnGroup)?synthReturnGroup:0;' in e
assert 'focusSamplerList(true)' in e
assert 'rememberFocus(source);onOpenSampler(target);return true;' in s
assert 'if (matches("digiPage",chord)) return 4;' in shortcuts
assert 'if (matches("fragmentPage",chord)) return 13;' in shortcuts
assert 'assigned(chord,scope)>=0' in shortcuts
print('OK TEST30.2: shared sampler shortcuts, scoped conflict priority and contextual return')

# Post-release: scoped modified Page keys, toggle transport with the same shortcut ID.
key_handler=s[s.index(' bool handleKey('):s.index(' explicit SidPlayerPanel(')]
page_guard='if(param&&(code==K::pageUpKey||code==K::pageDownKey)&&(ctrl||alt)){'
assert 'if(m==shortcuts::alt&&source!=&edit)adjust(code==K::pageUpKey?1:-1,40);' in key_handler
assert 'else if(m==(shortcuts::alt|shortcuts::shift)&&source!=&edit&&keyboardTheme())' not in key_handler
keyboard_branch=key_handler[key_handler.index('if(keyboardTheme()){', key_handler.index('if(param){')):key_handler.index('// Same Grid / Value contract')]
assert 'if(m==shortcuts::alt&&(code==K::upKey||code==K::downKey))' in keyboard_branch
assert 'parameterKeyboard::blockTarget(selected,code==K::upKey?-1:1,int(entries().size()))' in keyboard_branch
assert 'adjust(code==K::upKey?1:-1)' in keyboard_branch
standard_branch=key_handler[key_handler.index('// Same Grid / Value contract'):key_handler.index('if(ctrl&&!alt&&!shift&&(code==K::homeKey||code==K::endKey))')]
for token in ['if(code==K::upKey){adjust(1);return true;}','if(code==K::downKey){adjust(-1);return true;}','if(code==K::upKey){adjust(1,10);return true;}','if(code==K::downKey){adjust(-1,10);return true;}','if(code==K::leftKey){changeStep(-1);return true;}','if(code==K::rightKey){changeStep(1);return true;}']:
    assert token in standard_branch, token
assert s.count('explicitRequest||!sidGridSame(d,before,gridValue(i))')==2
assert 'adjustLimit(code==K::homeKey)' in key_handler
assert 'if(sidGridSame(d,current,next))return;' in s
assert 'if(sidGridSame(d,raw,gridValue(i)))' in s
assert 'beginSeekInterval(source)' in key_handler
assert 'if(m==(shortcuts::alt|shortcuts::shift)&&source!=&edit)adjust' not in key_handler
assert 'if(id=="sidCtlSeekLargeDown"||id=="sidCtlSeekLargeUp")return sidPlayerAreaScope;' in shortcuts
assert key_handler.index(page_guard)<key_handler.index('if(assigned>=0){')
assert key_handler.index(page_guard)<key_handler.index('if(param){')
assert 'if(param&&(matches("sidCtlSlower")||matches("sidCtlFaster")))return true;' in key_handler
assert 'seekStepCommand' not in key_handler
assert key_handler.count('adjust(code==K::pageUpKey?1:-1,40)')==2 # Alt+Page in Grid/Value and fallback plain Page in Value
assert 'else if(matches("sidCtlPause"))playPause();' in key_handler
toggle=s[s.index(' void playPause(){'):s.index(' void changeSpeed(')]
for token in ['proc.songTransportBlocksSid()', 'proc.sidActive.load()', 'const bool wasPlaying=proc.sidTransportPlaying()', 'if(wasPlaying)', 'proc.setSidValue(sidTriggerIndex,.5f)', 'proc.pauseSidPlayer()', 'proc.setSidValue(sidTriggerIndex,1)', 'proc.setNativeSidPlaying(true)']:
    assert token in toggle, token
assert 'stopNativeSid' not in toggle
assert '"sidCtlPause", "SID Player: Play / Pause", {K::spaceKey, ctrl}' in shortcuts
print('OK: scoped Page seek and Alt+Page parameter adjustment; Ctrl+Page player-only; Ctrl+Space toggles Play/Pause')

# New imports are inserted after the selected row and start at their first entry.
append=p[p.index('BiscotProcessor::SidImportResult BiscotProcessor::prepareSidFiles('):p.index('juce::String BiscotProcessor::selectSidEntry(')]
assert 'lastAdded=int(rows.size());' in append and 'const int firstAdded=appendAtEnd?oldCount:(oldCount==0?0:std::clamp(currentSidEntry()+1,0,oldCount));' in append
assert 'for(int song=1;song<=count;++song)' in append and 'rows.push_back(std::move(entry));' in append and 'tree.addChild(result.rows[i],firstAdded+int(i),nullptr);' in append
assert 'if(firstAdded==oldCount)refreshSidLengths(firstAdded,&result.embeddedLengths);' in append
assert 'selectSidEntry(firstAdded,false,false)' in append
assert 'selectSidEntry(first)' not in append
# TEST31.68: lock only freshly imported rows; preserve normal filter engines.
assert append.index('for(int song=1;song<=count;++song)') < append.index('entry.setProperty("locked",true,nullptr)') < append.index('rows.push_back(std::move(entry))')
assert 'for(size_t i=sidFilterEngineIndex;i<sidPlayerParameters.size();++i)' in append
assert 'defaults.setProperty(juce::Identifier(juce::String("mix_")+d.id),d.initial,nullptr)' in append and 'auto entry=defaults.createCopy()' in append
assert 'sidStoredFilterDefault(i,bool(entry.getProperty("locked",false)))' in (r/"Source/SidPlaylistContent.h").read_text(encoding="utf-8")
assert 'sidIsFilterEngine(i)&&legacyLocked?0.f:sidPlayerParameters[i].initial' in params
print('OK TEST31.68: every imported subsong is locked with modern filter defaults')
assert 'const auto previousCount=safe->playlistNames.size();' in s
assert 'kind==Dialog::sid&&safe->playlistNames.size()>previousCount' in s
assert 'safe->syncPlaylist();safe->syncSongs();' in s
assert 'playlist.selectRow(row,true,true)' in s
assert 'safe->playlist.scrollToEnsureRowIsOnscreen(row)' in s
print('OK: newest successful SID selects its first track and dialog focuses playlist')

# 0.99.10 TEST03: neutral-default dB gains appended without moving old host parameters.
assert '"sidFilterInputGain","Filter Input",6,-36,36,0.1f,0' in params
assert '"sidFilterOutputGain","Filter Output",6,-36,36,0.01f,0' in params
assert p.index('if(d.index>=269&&d.index<=274)addCatalogParameter(d)') < p.index('for(size_t i=sidFilterInputGainIndex;')
assert 'wet[c]*filterInputGain' in register
assert 'device.setFilterIO(sidValue(sidFilterInputGainIndex),sidValue(sidFilterOutputGainIndex))' in p
assert 'session.setFilterIO(v(sidFilterInputGainIndex),v(sidFilterOutputGainIndex))' in (r/'Source/SidOfflineRender.h').read_text()
assert 'setFilterIO(double input,double output)' in (r/'Source/SidTrace.h').read_text()
print('OK: append-only filter input/output controls and shared rendering')

# TEST05: row identity, legacy migration, independent trim, global navigation.
assert 'sidCtlSubsong' not in shortcuts and 'songs.onChange' not in s
assert '"sidCtlList", "SID Player: Focus SID List", {\'G\', ctrl}' in shortcuts
assert '"sidCtlTrim", "Retired SID trim shortcut", disabledChord' in shortcuts
assert 'expandSidPlaylistRows(tree)' in p and 'if(song!=old)' in p
assert 'entry.getProperty("song",0))!=int(sidSong.load())' in p
assert 'sidValidTrim(start,end' in p and 'sidStartMs.store' in p
assert 'if(start>0){if(sidPlaying.load()||sidTransportEngaged.load()){sidSeekTarget=start;sidSeekWake.notify_one();}else prepareSidStartLocked();}' in p
assert 'Legacy SID Playlist MIDI Channel (unused)' in params and 'sidHostMidiConsumes(message)' not in p
assert 'const auto next=currentSidEntry()+1' in p
assert 'if(songStep&&!fileStep)' in p
assert 'hostTimelineRunning)?0:samplerAuditionPage.load()' in p
assert 'makeSidExportPlan(rows,tracks)' in s and 't.startMs=std::max(0,int(e.getProperty("trimStart",0)))' in p and 'live?sidWorkingValue(j)' in p and 'pos>=f.start' in export
print('OK TEST05: unified track rows, independent start/end, legacy navigation, host MIDI routing and trimmed export')

# Retired playlist MIDI: preserve host IDs but remove all operational code and shortcut.
h=(r/'Source/PluginProcessor.h').read_text()
assert 'sidPlaylistMidiChannelIndex=67, sidPlaylistMidiExclusiveIndex=68' in params
assert 'i!=sidPlaylistMidiChannelIndex&&i!=sidPlaylistMidiExclusiveIndex' in s
assert 'matches("sidCtlMap")' not in s and 'beginMapping()' not in s
assert 'sidMidiRequest' not in p and 'sidKeyRows' not in h and 'sidMidiExclusive()' not in p
assert 'stripLegacySidMapping()' in p and 'sidSynthAcceptsChannel(integer(param(3)),message.getChannel())' in p
assert 'startTimerHz(30)' in p
assert 'HostTimelineCursor' not in h and 'sidTimelineOrigin' not in p
print('OK: retired playlist MIDI, retained synth channels, no host timeline')

# TEST07: fixed full-speed scan, pre-positioned Start and terse focus locations.
assert 'sidIsLegacySeekSpeed(i)' in s
assert 'matches("sidCtlScanUp")' not in s
assert 'c==&grid?"Grid":c==&info?"Info":nullptr' in s and 'juce::String("List. ")' in s
assert 'sidPreparingStart' in h and 'prepareSidStartLocked()' in p
assert 'sidSeekTarget>=0&&!sidPreparingStart' in block
assert 'sidValue(sidSeekSpeedIndex)' not in p
assert 'retiredSeekCommand' in shortcuts
print('OK TEST07: full-speed seek, idle Start pre-positioning and focus words')

# TEST09: independent chip banks, shared transport/master, dynamic chip count.
assert 'sidSingleParameterCount=69, sidChipParameterCount=48' in params
assert '"sidCtlChipSelector"' in shortcuts and 'matches("sidCtlChipSelector")' in s
for i in range(1,5):
    assert f'"sidCtlChip{i}"' not in shortcuts
assert 'next>=int(availableChips())' in s and 'sidChipParameter(i,c)' in s
assert 'sidSession->selectChip(c);apply(*sidSession,c)' in p
assert 'sidChipCount.store(next->chipCount())' in p
assert 'Multi-SID fragment capture is not supported yet' not in p
assert 'sidSession->chipCount()==1&&!playerTrace' in p # live trace is single-chip; worker captures all chips
print('OK TEST09/10: per-chip parameter banks, conditional navigation and multi-chip capture')

# TEST10.1: Windows SDK defines the legacy near macro.
cache=(r/"Source/SidSeekCache.h").read_text(encoding="utf-8")
assert "bool hasCheckpointNear(" in cache
assert "sidCheckpoints.closestFrame(pos,lower)" in p
assert "bool near(" not in cache and "sidCheckpoints.near(" not in p
print("OK: Windows-safe SID checkpoint lookup name")

# TEST11: selection marks are independent of focus and of persisted row locks.
assert 'SidPlaylistSelection marks' in s and '"Selected. "' in s
assert 'marks.all()' in s and 'marks.toggle(old)' in s and 'marks.extend(old,' in s
assert 'listMatches("sidCtlListClear")' in s
assert 'safe->marks.clear()' in s and 'proc.removeSidEntries(std::move(songs))' in s
assert 'juce::String BiscotProcessor::removeSidEntries(std::vector<int> rows,bool explicitCut)' in p
assert 'locked SID(s) protected from deletion' in p
assert 'proc.toggleSidEntryLocks(std::move(songs))' in s
assert 'const bool locking=std::any_of(rows.begin(),rows.end()' in p
assert 'if(rows.empty())return notice;' in p
assert 'for(auto it=rows.rbegin();it!=rows.rend();++it)tree.removeChild(*it,nullptr)' in p
assert 'capacity=48' in cache and 'class SidSeekHistory' in cache and cache.count('capacity=48')==2 and 'sidPrefetchCandidate' in p and 'building.frame<=sidSeekTarget' in p
print('OK TEST11: independent playlist marks, batch deletion protecting locked rows and dense seek prefetch')

# 0.99.10 TEST13: the row name (not only a transient status message) carries position.
row=s.split('juce::String getNameForRow(int row) override',1)[1].split('void paintListBoxItem',1)[0]
assert 'playlistNames[row]+".  "+juce::String(row+1)+" of "+juce::String(playlistNames.size())' in row
assert 'mappingOpen' not in row
assert 'currentRowTitle()' in s and 'safe->dialogResult+". "+(returnFocus==&safe->playlist?safe->currentRowTitle():label)' in s
assert 'juce::String("SID opened")' in s and '"Playlist opened"' in s
assert 'if(target.getComponent()==&safe->playlist&&row!=safe->playlist.getSelectedRow())return;' in s
# Named, focused modal choices, not pre-focus popup announcements.
menu=s.split('class ExportChoiceDialog',1)[1].split('void pollExport()',1)[0]
assert 'public PlaylistCloseAlert' in menu and 'showLevel(0,0)' in menu
assert 'safe->list.hasKeyboardFocus(true)' in menu and 'peer->isFocused()' in menu
assert 'safe->menuTitle+". "+safe->labels[row],true' in menu
assert 'menuTitle="Audio Export Format"' in menu and 'WAV, 32 bit float, submenu' in menu
assert 'menuTitle="Sample Rate"' in menu and 'sidExportRates(formatIndex+1)' in menu
assert 'owner.accept(true)' in menu and 'owner.accept(false)' in menu and 'owner.back()' in menu
assert 'else if(confirm){rateIndex=row;exitModalState(1);}' in menu
assert 'safe->askExportName(mode,format,rate,rows)' in menu
assert 'owner.exitModalState(0)' in menu and 'lastFocus=&exportButton;dialogResult.clear();restoreFocus()' in menu
assert 'showMenuAsync' not in menu
print('OK TEST13: accessible row position, combined open result, focused export choices and Escape restoration')

# TEST17: no silent buffer on ordinary mutex contention; speculative work does not own the audio mutex.
lock=(r/'Source/SidAudioLock.h').read_text(encoding='utf-8')
assert 'if(seeking)(void)lock.try_lock();else lock.lock();' in lock
assert 'auto lock=sidLockAudio(sidMutex,sidSeekTarget.load()>=0);' in p
worker=p.split('void BiscotProcessor::sidSeekLoop(){',1)[1].split('void BiscotProcessor::serviceSidSeek(){',1)[0]
assert 'std::mutex sleepMutex;' in worker and 'lock(sleepMutex)' in worker
assert 'selectCache(key);\n  if(!(buildKey==key))' in worker and 'std::swap(sidCheckpoints,alternateCheckpoints)' in worker
assert 'if(building.session&&building.frame>=buildTarget){if(buildingHistory)sidHistory.put(' in worker
assert '++sidCheckpointGeneration;sidCheckpoints.reset' not in p
wet=(r/'Source/SidWetRouting.h').read_text(encoding='utf-8')
assert 'if(width==1.f){if(master!=1.f)for(auto& x:frame)x*=master;return;}' in wet
print('OK TEST17: continuous playback lock policy, worker-owned checkpoints and exact neutral output')

assert 'storeSidRegions();captureSidMix();sidLoadedRow.store(-1)' in p
assert 'restoreSidRegionsLocked(entry)' in p and 'sidAdjacentCaptureRow' in p
assert 'Playlist-"+juce::Uuid()' not in p
assert 'sidHistory.closestFrame(limit,after)>sidCheckpoints.closestFrame(limit,after)' in p
print('OK: persistent per-row slices, cross-song navigation, explicit-only playlist saving and two-level seek cache')

# TEST23: independent archive lane, key-checked publication, rewind priority.
parallel=(r/'Source/SidSeekParallel.h').read_text(encoding='utf-8')
assert 'sidExtraScanBusy.compare_exchange_strong' in parallel and 'seek.load()>=0' in parallel
assert 'archiveLane.collect(buildKey,archived)&&archived.session&&sidHistory.matches(buildKey)' in worker
assert 'archiveLane.cancelIfDifferent(key)' in worker and 'historyStride=sidHistoryStride(key.rate,maximum)' in worker
assert 'centre-(index-1)*step' in cache
assert 'if(!eligible){if(currentGeneration!=0)archiveLane.cancel();' in worker
print('OK TEST23: parallel rewind archive, stale-generation rejection, playback budget')

# TEST24: row-owned settings, temporary edit hold, non-destructive A/B and dynamic columns.
assert 'sidIsSongSetting(size_t i)' in params and 'i==sidSeekSecondsIndex' in params
assert 'sidLoadedRow.load()!=row' in p and 'sidLoadedRow.store(index);captureSidMix()' in p
assert 'entry.setProperty("lengthMode",int(mode),nullptr)' in p and 'const auto mode=sidRowMode(e,tree)' in p
assert 'tree.removeProperty("sidSeekSeconds",nullptr)' in p
assert 'sidPlaybackEndMs()' in h and 'sidEditingEnd(sidDurationMs.load(),sidGridIsEditing())' in h
# Captured clips use an exact frame boundary rather than a rounded ms duration.
assert 'const auto limit=sidPlaybackEndFrames(sidHostRate.load());' in p
assert 'const auto limit=sidPlaybackEndFrames(rate);' in p
assert 'if(sidGridIsEditing()){setNativeSidPlaying(true);return;}' in p
assert 'const int ms=sidPlaybackEndMs();' in h and 'std::llround(seconds*rate)' in h and 'return sidLengthFrames(ms,rate);' in h
assert 'proc.setSidGridEditing(editing)' in s and 'matches("sidCtlGridInfinite")' in s
assert 'matches("sidCtlCompare")' in s and 'compareGridIndex' in s and 'groups[0]={chipGridIndex,sidTriggerIndex,compareGridIndex' in s
assert 'sidAuditionValue(i,sidWorkingValue(i),sidComparingOriginal())' in h
compare_body=p.split('juce::String BiscotProcessor::toggleSidCompare()',1)[1].split('void BiscotProcessor::setSidGridEditing',1)[0]
# F9 now flushes DSP between the mode switch and the duration update.
# Verify the required ordering rather than an obsolete contiguous source string.
compare_sequence=['sidOriginalAudition.store(original);','sidPlayerFx.cutAuditionTails();','sidDelay.clearDelay();','updateSidDuration();','sidAdvance.store(false);','if(canReuse&&']
compare_positions=[compare_body.index(token) for token in compare_sequence]
assert compare_positions==sorted(compare_positions), 'Compare transition order'
assert 'if(canReuse&&previousKey==nextKey&&previousSpeed==sidValue(sidSpeedIndex)' in p
assert '++sidCheckpointGeneration' not in compare_body and 'sidDelay.clearDelay();' in compare_body
assert 'const auto value=sidWorkingValue(i)' in p and 'live?sidWorkingValue(j)' in p
assert 'sidStoreHeaderFields' in p and 'title.dropLastCharacters(4)' in p
assert 'fields.add(author.isEmpty()' in p and 'fields.add(released.isEmpty()' in p
assert 'fields.add(title);if(count>1)fields.add' in p and 'fields.add(duration)' in p
assert 'auto columns=proc.sidEntryColumns(&songs)' in s and 'proc.sidNumberedInfo(i)' in s
assert 'proc.sidCueMarker(sidCueNumber(markerBank,i),replace)' in s and 'sidCtlPositionInfo' in s
print('OK TEST24: independent row settings, grid hold, non-destructive Original/Compare and numeric metadata columns')

# TEST25.1: concise row speech and separate numeric metadata.
assert "sidEntryColumns(juce::StringArray* shortNames)" in p
assert 'shortNames->add(label+", "+duration+(mode==SidLengthMode::manual' in p
assert 'if(count>1)label+=", Subsong "' in p
assert 'fields.joinIntoString(", ")' not in s
assert 'auto columns=proc.sidEntryColumns(&songs)' in s
print("OK TEST25.1: concise row labels, full numeric fields preserved")

assert "sidEventPanIndex(op,f)" in s and "sidEventPanFirst" in params
assert "device.setEventPan(i,sidValue(k),sidValue(k+1),sidValue(k+2),sidValue(k+3))" in p
print("OK TEST29: operator event pan grid and live wiring")

# TEST31.3: manual scrub stop does not reset to song start, while real Off does.
assert 'if(proc.sidTransportPlaying()){proc.stopSidPlayer();reportTransport(positionMessage());}' in s
# 0.99.94: transport stays silent during playback; stopped/paused seek reports position.
play=s[s.index(' void playStop(){'):s.index(' void playPause(){')]
assert 'report("Play")' not in play and 'Stopped at scrub position' not in play
assert 'Paused. Position' not in toggle and 'report(wasPlaying?' not in toggle
assert 'proc.pauseSidPlayer();' in toggle
scrub=key_handler[key_handler.index('else if(matches("sidCtlSliceBack")||matches("sidCtlSliceForward"))'):]
scrub=scrub[:scrub.index('   return true;')]
assert 'proc.seekSidSlice(' in scrub and 'proc.seekNativeSid(' in scrub and 'syncSliceMode()' in scrub
assert scrub.count('reportSeek(ms)')==2 and 'announceToActiveScreenReader' not in scrub
assert 'void reportSeek(int ms){if(!proc.sidTransportPlaying())report(' in s
assert 'playButton' not in s and '&lengthMode,nullptr,&lengthButton' in s
assert 'return target?target:&lengthButton;' in s
assert 'add(listenExportButton,"Play exported audio")' in s
assert 'matches("sidCtlDeleteSlice")' in s and 'sameBoundarySong(entry,song)?safe->proc.deleteSidSlice(target)' in s
assert 'captureRegions.scrubAnchor=double(target)/rate' in p and 'captureRegions.scrubReturnFrame(rate,minimum,maximum)' in p
assert 'if(anchored)setSidValue(sidTriggerIndex,.5f);else{setSidValue(sidTriggerIndex,0);stopNativeSid();}' in p
assert 'captureRegions.erase(target.index,target.start,target.end)' in p
print('OK TEST31.3: manual scrub anchor, scoped delete confirmation, playlist dirty tracking')

# TEST31.6: one all-page slice row builder, pinned Start/End context, prepared loops.
assert 'sliceGroups[c][pg]=sidSliceGridRows(src,curveFirst)' in s
assert 'syncSliceMode();lastSelected[size_t(n-1)]=sidPageSelection(page,n,selected,lastSelected[size_t(n-1)]);page=n;if(isOperatorPage()&&!isOplGrid())sidOperatorPage=page;proc.sidPlayerUi.page=page' in s
assert 'captureRegions.editPinned=true' in p and '!captureRegions.editPinned&&!captureRegions.loop' not in p
assert 'SidLoopPreparation' in p and 'activatePreparedLoopLocked(position)' in p
assert 'if(!looping&&limit>=0&&sidRendered>=limit)' in p
assert 'sidCheckpoints.recycleRedundant' in p
print('OK TEST31.6: all-page slice context, reusable register loop, exact boundaries and reverse ladder')

# TEST31.29: Global hides automation curves even with a selected slice.
assert 'return (sliceMode>0&&sidSliceCurveRowsVisible(sliceNumber))?sliceGroups' in s
assert 'wasExpanded!=expandedNow' in s and 'snapshot.number=captureRegions.selected+1' in p
assert 'snapshot.automated[l.parameter]=true' in p and 'if(snapshot.mode>0)snapshot.values' in p
assert 'sidSliceCanEdit(captureRegions.selected+1,captureRegions.editMode,curve)' in p
assert 'Automation Curve' in s and 'automation available.' in s
assert 'proc.clearSidSliceLane(i,curve)' in s
print('OK TEST31.7: slice automation is visible only in local slice mode')

# TEST31.8: Enter is an import command only with actual SID List focus;
# regular buttons keep their own activation. Both seek scopes are explicit.
assert 'if(source==&playlist){' in s and 'playlist.hasKeyboardFocus(true)&&!proc.sidEntryLocked()&&proc.captureReady()' in s
assert 'button&&button->hasKeyboardFocus(true)' in s
assert 'matches("sidCtlSliceBack")' in s and 'matches("sidCtlSliceForward")' in s
assert 'captureRegions.leaveSlice();sidRegionsRecallDirty.store(true)' in p
slice_seek=p[p.index('int BiscotProcessor::seekSidSlice('):p.index('double BiscotProcessor::pauseSidPlayer(')]
assert 'captureRegions.containing(position)' in slice_seek and 'if(i<0)return -1' in slice_seek
assert 'captureRegions.scrubEntry(position,deltaMs)' in slice_seek and 'captureRegions.sliceScrubCursor' in slice_seek
assert 'entering?(deltaMs<0?last:first)' in slice_seek
assert 'callAfterDelay(250,' not in s and 'retainSidSlicePositionLocked(anchor)' in p
assert 'captureRegions.loop=true' in slice_seek and 'requestSidSliceSeekLocked(audition)' in slice_seek
pause=p[p.index('double BiscotProcessor::pauseSidPlayer('):p.index('void BiscotProcessor::serviceSidTraceSeekLocked(')]
assert 'sidMutex' in pause and 'sidPlaying.store(false)' in pause and 'sidSeekTarget>=0' in pause
assert 'serviceSidTraceSeekLocked(wanted)' in p and 'if(inLoop)requestSidSliceSeekLocked(target)' in p
print('OK TEST31.8: focus-safe Enter, separate slice scrub, synchronous positioned Pause and loop-aware Stop')

# TEST31.9: external playlist writes only from explicit save.
assert 'persistSidPlaylist' not in p and 'toggleSidPlaylistAutosave' not in p
assert 'sidCtlAutosave' not in shortcuts and 'sidCtlAutosave' not in s
assert 'Definition {"sidCtlPlaylistNew", "SID Player: New Playlist", {\'N\', ctrl}}' in shortcuts
new=p.split('void BiscotProcessor::newSidPlaylist(){',1)[1].split('void BiscotProcessor::ensureExplorerSidPlaylist',1)[0]
assert 'closeNativeSid();' in new and 'libraryPath' not in new and 'libraryFile' not in new
assert 'if(dest.existsAsFile())safe->dialogResult=' in s
assert 'numberedMatch("sidCtlPlaylistName")' in s and 'numberedInfoPress(0,code,tabTitle());' in s
assert p.count('dest.replaceWithText(xml->toString())')==1
print('OK TEST31.9: explicit playlist save, new identity, name announcement and legacy autosave removed')
# TEST31.26: tabs park the active playlist without saving or destroying it.
assert 'tabs.addChild(previous,index,nullptr)' in p
assert 'sidPlaylistParkIndex(old,index)' in p and 'sidPlaylistAfterClose(old,index)' in p
assert 'sidPlaylistDirty()' in s and 'closeAfterSave' in s
assert 'sidCtlPlaylistNext' in shortcuts and 'sidCtlPlaylistPrevious' in shortcuts and 'sidCtlPlaylistClose' in shortcuts
assert 'sidPlaylistAdjacentTab' in s and 'listSearch.next' in s
assert 'n.hasType("SIDPlaylistTabs")' in p
assert p.count('dest.replaceWithText(xml->toString())')==1

# TEST31.30: preserve the anchor of the numeric editor and reuse nearby trace states.
assert 'proc.editSidSliceRange(target,i==sliceStartGridIndex?seconds:target.start,i==sliceEndGridIndex?seconds:target.end,at)' in s
assert 'retainSidSlicePositionLocked(anchor)' in p
assert 'sidTraceScrubCache->closest(double(target)' in p and 'restoreScrubPoint(point->state)' in p
assert 'sidTraceScrubCache->put(position' in p
print('OK TEST31.30: retained slice position and bounded trace checkpoint seeks')

# TEST31.36: freeze both the scrub position and target before the double-key timer.
from pathlib import Path
boundary_panel = Path('Source/SidPlayerPanel.h').read_text(encoding='utf-8')
boundary_processor = Path('Source/PluginProcessor.cpp').read_text(encoding='utf-8')
boundary_regions = Path('Source/SidCaptureRegions.h').read_text(encoding='utf-8')
assert 'sidSliceMarkPosition(&boundaryTarget,end)' in boundary_panel
assert 'setSidSliceBoundary(end,pos,pos,&boundaryTarget)' in boundary_panel
mark=boundary_panel.split('void markSlice(',1)[1].split('void select(',1)[0]
assert mark.index('setSidSliceBoundary(end,pos,pos,&boundaryTarget)')<mark.index('report(message)')
assert 'sliceBoundaryDialog' not in boundary_panel
assert 'sliceStartGridParameter' in boundary_panel and 'sliceEndGridParameter' in boundary_panel
assert 'callAfterDelay' not in mark
assert 'const auto target=sliceUi.boundary;' in boundary_panel and 'proc.editSidSliceRange(target,' in boundary_panel
assert 'captureRegions.scrubPosition(' in boundary_processor
assert 'target?target->index:captureRegions.markerBoundaryTarget(anchor,end)' in boundary_processor
assert 'if(r.start!=target->start||r.end!=target->end)return "Slice changed. Nothing edited"' in boundary_processor
assert 'if(current()&&(loop||(editPinned&&editMode>0)))return selected;' in boundary_regions
assert 'if(!manualScrub)captureRegions.sliceScrubCursor=-1;' in boundary_processor
print('OK TEST31.36: captured target and manual cursor, in-place slice boundary edits')

# TEST31.37: FX Delete is isolated and slice recall is stored with each song.
fxpanel=Path('Source/SidPlayerFxPanel.h').read_text(encoding='utf-8')
assert '"sidCtlFxRemove", "Player FX: Remove FX", {K::deleteKey, 0}' in shortcuts
assert 'if(!fromFx&&!fxOpen())deleteMarkedRows()' in s
assert 'if(k==K::deleteKey&&source!=&edit&&source!=&pluginSearch)return true;' in fxpanel
assert 'captureRegions.restoreRecall(' in p and 'recallSlice' in p and 'recallMode' in p and 'recallLoop' in p
assert 'const auto recall=captureRegions.recall()' in p
assert 'intervalSeconds=.05' in Path('Source/SidTraceScrubCache.h').read_text(encoding='utf-8')
print('OK TEST31.37: isolated FX Delete, per-song slice recall and denser scrub cache')

# TEST31.40: navigation must retain an unfinished Start and pin the next Start.
nav = boundary_regions[boundary_regions.index('void selectForNavigation('):boundary_regions.index('void seek(double pos)')]
assert 'draft=-1' not in nav
assert 'sliceScrubCursor=draft>=0?regions[size_t(index)].start:-1.' in nav
assert 'selectForNavigation(next)' in nav and 'selectForNavigation(i)' in nav
assert 'selectForNavigation(int(it-regions.begin()))' in nav
assert '(loop||draft>=0)&&r&&sliceScrubCursor' in nav
assert 'const int i=captureRegions.markerBoundaryTarget(pos,end)' in boundary_processor
assert 'if(i==-2)*target={-2,captureRegions.draft' in boundary_processor
assert 'if(explicitIndex>=0)return explicitIndex;' in boundary_regions
assert 'const int at=containing(anchor);if(at>=0)return at;' in boundary_regions
assert 'if(draft>=start&&draft<end)draft=-1;' in boundary_regions
assert 'if(!captureRegions.finish(seconds))' in boundary_processor
print('OK TEST31.40: pending Start survives navigation to adjacent slice')

# TEST31.50: explicit transport commands and per-row cursor recall.
assert 'entry.setProperty("resumeSeconds",cursor,nullptr)' in p
assert 'row.removeProperty("resumeSeconds",nullptr)' in (r/"Source/SidPlaylistContent.h").read_text(encoding="utf-8")
assert 'if(rememberSelection)cursor=sidCursorSecondsLocked()' in p
assert 'recallPosition?sidRecallFrame(double(entry.getProperty("resumeSeconds",-1.))' in p
assert 'selectSidEntry(i,false,false)' in p
leave=p[p.index('void BiscotProcessor::leaveSidMode()'):p.index('void BiscotProcessor::detachSidPanel()')]
assert 'const double position=sidCursorSecondsLocked()' in leave and 'captureRegions.scrubAnchor=position' in leave
start=p[p.index('const auto startPlayback='):p.index('// A loaded but stopped SID must not block')]
assert 'sidAtPlaybackEnd(position,limit)' in start and 'seekMixExactBoundaryLocked(double(pending))' in start
assert 'captureRegions.scrubAnchor=loop?region->start:sidStartMs.load()/1000.' in start
assert 'sidTriggerOwns,command!=0)' in start and start.count('startPlayback();')==2
assert 'prepareTraceFirst&&r->start>0.' in p
print('OK: TEST31.50 first-slice startup and remembered source cursor wiring')

# TEST31.54: distinct per-row cue markers and opt-in position recall.
for slot in range(1,11):
    assert f'"sidCtlMarker{slot}"' in shortcuts and f'"sidCtlMarkerSet{slot}"' in shortcuts
for digit in range(1,10):
    assert f'"sidCtlInfo{digit}"' in shortcuts
assert 'sidCueNumber(markerBank,i)' in s and 'markerRow=current;markerBank=0' in s
assert 'sidRecallOnSelection(recallPosition,bool(entry.getProperty("rememberPosition",false)),restoreSession)' in p
assert 'entry.setProperty(key,std::round(position*1000.)/1000.,nullptr)' in p
assert 'if(!gridOpen&&matches("sidCtlSliceGlobal"))return true;' not in s
assert 'proc.toggleSidSliceContext()' in s
assert 'if(sidSession->isMix())return "Mix. No Global settings";' in p
assert 'matches("sidCtlSliceSeekInterval")' in s and 'is("sidCtlSliceSeekInterval")' in s
assert 'beginSeekInterval(source,true)' in s and 'sidUserSliceSeekMs.store(amount)' in s
assert '*proc.sidUserSliceSeekMs.load()' in s and 'sidValidSliceScrubStep(amount)' in s
assert 'sidMarkerKeys' in shortcuts
print('OK TEST31.54: independent numbered cue markers, recall policy, closed-grid shortcut guard')

# TEST31.56: boundary audition preserves the logical right edge; navigation
# only marks recall metadata dirty and does not serialize every automation.
assert 'sidSliceAuditionFrame(first,last,target,deltaMs,rate)' in slice_seek
assert 'requestSidSliceSeekLocked(audition)' in slice_seek
assert 'captureRegions.sliceScrubCursor=entering' in slice_seek
assert 'sidRegionsDirty.store(true)' not in slice_seek
assert 'sidRegionsRecallDirty.store(true)' in slice_seek
assert 'indices.find(std::string_view(id.toRawUTF8()))' in p
assert 'isTransportHistoryKey(k)' in s
print('OK TEST31.56: directional tail audition and lightweight transport metadata')

# TEST31.60: the split is scoped to the shared player and persisted.
assert 'settingsMatch("sidCtlSplitSlice")' in s and 'proc.splitSidSlice()' in s
assert 'captureRegions.splitSelected(position)' in p and 'retainSidSlicePositionLocked(at)' in p
assert 'Definition {"sidCtlSplitSlice", "SID Player: Split selected slice at cursor", {\'A\', shift}}' in shortcuts
print('OK TEST31.60: selected slice split command and retained cursor')

# TEST32.16: both cutoff controls on all chips share the fine grid and speech precision.
import re
for pattern in (r'"sidCutoff(?:_sid\d+)?",\s*"[^"\n]+",\s*6,\s*-100,100,0\.001f,0',r'"sidCutoffDepth(?:_sid\d+)?",\s*"Filter Cutoff Depth",6,-200,200,0\.001f,100'):
    assert len(re.findall(pattern,params))==15,pattern
assert 'base==33||base==sidCutoffDepthIndex' in params
assert '(i==sidNoiseCharacterIndex||sidIsFineCutoff(i))?3' in s
assert 'maxStepIndex(index())' in s and 'maxStepIndex(i)' in s
assert 'return float(sidGridQuantize(d,v));' in p and 'range.interval=d.step' in p
assert "text.getDoubleValue()" in s and "replaceCharacter(',','.')" in s
print('OK: TEST32.16 all 30 fine cutoff controls, three-decimal grid/edit speech and preserved coarse keyboard steps')

# TEST32.27: F1 boundary rows are UI-only, explicit parameter focus.
assert 'groups[0]={chipGridIndex,sidTriggerIndex,compareGridIndex,sidSpeedIndex,' in s
assert 'rows.insert(rows.begin()+2,{sliceStartGridIndex,sliceEndGridIndex});' in s
assert 'boundaryRow(index())||index()==compareGridIndex' in s
assert 'i==compareGridIndex||boundaryRow(i)?i:sidChipParameter(i,c)' in s
order=s.split('std::vector<juce::Component*> focusOrder()',1)[1].split('void moveFocus(',1)[0]
assert '&grid' in order and '&value' not in order and '&edit' not in order and '&playlist' in order
assert 'if(source==&value)enterEdit()' in s
assert 'source==&edit)value.grabKeyboardFocus()' in s
print('OK TEST32.27: F1 numeric boundaries and isolated list/grid Tab')

# TEST32.28: virtual boundaries are local only and read back actual values.
assert 'if(message=="Slice saved")' in s and 'report(formatted(i,after))' in s
assert 'if(source==&value)adjust(code==K::pageUpKey?1:-1,40);else if(source==&grid)' in s
assert 'if(playlistNames.isEmpty()){if(source!=&playlist)playlist.grabKeyboardFocus();return;}' in s
assert 'openMenu.addItem("Open Multi Playlist",4)' in s and 'saveMenu.addItem("Save Multi Playlist As",2)' in s
assert '&hostClose' not in order and '&playlist' in order and '&info' not in order and '&globalVolume' not in order and '&openMenu' not in order
assert 'if(source==&edit){if(commitEdit(true))grid.grabKeyboardFocus();return true;}if(source==&value)' in s
print('OK TEST32.28: local boundaries, value paging, empty grid guard, compact commands and editor cycle')

assert 'manualChoices(index())' in s and 'labels[n].equalsIgnoreCase(entered)' in s
assert 'if(source==&value)enterEdit();else if(source==&edit)value.grabKeyboardFocus();' in s
assert 'openMenu.setSelectedId(1,juce::dontSendNotification)' in s and 'saveMenu.setSelectedId(1,juce::dontSendNotification)' in s
