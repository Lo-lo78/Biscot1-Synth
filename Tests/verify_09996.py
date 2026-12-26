from pathlib import Path
r=Path(__file__).resolve().parents[1]
read=lambda f:(r/f).read_text(encoding="utf-8")
p=read("Source/SidPlayerPanel.h"); c=read("Source/PluginProcessor.cpp"); h=read("Source/PluginProcessor.h"); pa=read("Source/SidPlayerParameters.h"); fm=read("Source/SidNativeSession.h"); k=read("Source/ShortcutPreferences.h")
assert 'if(sidIsChipVolume(i))return juce::String(v,1)+" %";' in p
assert 'const int next=chip+dir;if(next>=0&&next<int(availableChips()))selectChip(next)' in p
assert 'if(page==8){const auto c=sidChips();' in p
assert 'for(unsigned c=0;c<count;++c)g.push_back(sidChipVolumeIndex(c))' in p
assert 'oplGroups[6].push_back(sidOplFxSendIndex(slot,v))' in p
assert 'sidOplFxSendFirst=sidChipVolumeFirst+sidMaxChips' in pa
assert 'pendingOpl[k]=builder.device->oplVoiceFrame(k)' in fm and 'adlib->render(speed,&voiceTaps)' in fm
assert 'sidOplFxSendIndex(slot,v)' in read("Source/SidFxSendRouting.h")
assert 'effective[j]=sidValue(j);effective[45]' in c # new parameters are live, not UI-only
assert 'sidSongRepeat.store(false)' in c and 'if(entry!=sidRepeatEntry)' in c
assert 'sidLoopPlaylists.clear()' in c and 'sidLoopPlaylists.erase(std::remove(sidLoopPlaylists.begin(),sidLoopPlaylists.end(),current)' in c
assert 'if(repeatSong||(repeatList&&count==1&&current==0)){setNativeSidPlaying(true);return;}' in c
assert '(next+attempt)%count' in c and 'sidPlaylistRepeat.load()' in h
assert '||!proc.sidHasClosablePlaylist())return;' in p
assert 'sidUserSeekMs{5000}' in h and 'sidParseScrubZoom' in p
assert 'sidAdjacentScrubZoom(old,' in p and '*proc.sidUserSeekMs.load()' in p
for id in ['sidCtlSongLoop','sidCtlPlaylistLoop','sidCtlScrubZoomIn','sidCtlScrubZoomOut']:
 assert id in k and f'matches("{id}")' in p
print('OK 0.99.96 FM sends, numeric master, actual chip bounds, temporary loops, silent close and millisecond scrub zoom')
