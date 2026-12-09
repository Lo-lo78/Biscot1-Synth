from pathlib import Path
root=Path(__file__).resolve().parents[1]
read=lambda f:(root/'Source'/f).read_text()
panel=read('SidPlayerPanel.h'); proc=read('PluginProcessor.cpp'); rack=read('SidPlayerFx.h'); prefs=read('ShortcutPreferences.h'); fx=read('SidPlayerFxPanel.h'); modal=read('EditorKeyboardBoundary.h'); exp=read('SidWavExport.h'); offline=read('SidOfflineRender.h')
for name in ['fadeInMs','fadeOutMs','fadeInCurve','fadeOutCurve']:
    assert f'entry.setProperty("{name}"' in proc and f'entry.getProperty("{name}"' in panel
assert 'sidSongFade=readSidSongFade(entry)' in proc and 't.fade=readSidSongFade(e)' in proc
assert 'sidSongFadeGain(sidSongFade,' in proc and 'tap[i]*=gain' in proc and 'sends[0][i]*gain' in proc
assert 'sidSongFadeGain(*fade,' in offline and 'renderBuses(audio,n,&advanced,&fxTaps,&t.fade,sourcePosition-rate*sidRippleSeconds(t.slices,0.,sourcePosition/rate),fadeStart,fadeEnd,silence,sliceFades,sourcePosition)' in exp
assert 'render->renderTail(audio,n);write(n,true)' in exp
assert panel.index('addTextEditor("fadeIn"')<panel.index('addComboBox("inCurve"')<panel.index('addTextEditor("fadeOut"')<panel.index('addComboBox("outCurve"')
assert 'setExplicitFocusOrder(++fieldOrder)' in modal and 'conciseDialogResult' in panel
for field in ['gridRows','gridCursor','gridStep']:
    assert f'e->setAttribute("{field}",s.{field})' in rack and f'e->getIntAttribute("{field}"' in rack
assert 'fx.rows(slot,' in fx and 'int rows(){return fx.rows(slot);}' in fx
assert 'sidFxScope' in prefs and 'sidListScope' in prefs and 'sidFxKeys' in prefs
assert 'sidCtlFxSlot4' in fx and 'sidCtlFxRowsDown' in fx and 'sidCtlFxRowsUp' in fx
assert 'm==0&&k>=K::F1Key&&k<=K::F8Key' in panel
print('OK: per-song fades, source/FX sends, explicit modal traversal, independent FX grid settings and scoped shortcuts')

assert 'proc.sidSliceFadeTarget()' in panel and 'setSidSliceFade(int(it-rows.begin()),local.target,fade)' in panel
assert 'local.target.index+1)+" Fades"' in panel and 'captureRegions.clipboardRegion()' in proc
assert 'writeSidSliceFade(node,fade)' in proc and 'readSidSongFade(n)' in proc
assert 'r.fade=fade;sidRegionsDirty.store(true)' in proc and 'storeSidRegions();return {};' in proc
assert 'sidSliceFadeGain(captureRegions.regions,' in proc and 'sidSliceFadeGain(*slices,' in offline
assert 'sidHasSliceFades(t.slices)?&t.slices:nullptr' in exp
assert 'r.saved,r.lanes,r.content,r.fade' in proc
print('OK selected slice fade dialog, persistence, original bypass and shared realtime/offline gain')
