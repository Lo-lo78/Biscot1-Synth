"""Hosted FX routing: wiring and backward compatibility, not a JUCE runtime test."""
from pathlib import Path
r=Path(__file__).resolve().parents[1]
read=lambda name:(r/'Source'/name).read_text(encoding='utf-8')
params=read('SidPlayerParameters.h'); panel=read('SidPlayerPanel.h'); proc=read('PluginProcessor.cpp'); rack=read('SidPlayerFx.h'); synth=read('SidRegisterSynth.h'); native=read('SidNativeSession.h'); trace=read('SidTrace.h'); export=read('SidWavExport.h'); offline=read('SidOfflineRender.h')+read('SidMultiTraceSession.h')
assert 'SidPlayerParameter,1025' in params
for slot in range(1,5):
    assert f'"sidFx{slot}Mode", "FX {slot} Send Mode", 7,0,1,1,0' in params
    for source in ('Op1','Op2','Op3','Digi','Filter'):
        assert f'"sidFx{slot}{source}Send"' in params
assert 'Off (Insert)|Send' in params and '(i>=sidFxRoutingFirst)?i:' in params
assert 'groups[6].push_back(i)' in panel and 'sendUnavailable(i)' in panel
assert 'proc.editSidFxTopology(action)' in panel and 'sidFxSlotMap(before,after)' in proc
assert 'sidPutSliceLane' in proc and 'region.lanes' in proc
assert 'sidBuildFxRouting(fxRouting,fxTaps,n,effective)' in proc and 'sidPlayerFx.processLocked(fxView,&fxRouting,silence,sidComparingOriginal())' in proc
assert 'sidFxTapFirst+2*i+c' in synth and 'sidFxTapFirst+6+c' in synth and 'sidFxTapFirst+8+c' in synth
for source in (native,trace): assert 'frame[sidFxTapFirst+c]' in source and 'taps[c][i]' in source
assert 'scratchTaps[c][i]' in offline and 'renderBuses(audio,n,&advanced,&fxTaps,&t.fade,sourcePosition-rate*sidRippleSeconds(t.slices,0.,sourcePosition/rate),fadeStart,fadeEnd,silence,sliceFades,sourcePosition)' in export
assert 'sidBuildFxRouting(routing,fxTaps,n,fxMix)' in export and 'fxMix=mix' in export
assert 's.sendHistory.capture(' in rack and 'n,prefix,sendMode)' in rack
assert 's.sendHistory.copyAligned(' in rack and 's.deltaHistory.addAligned(' in rack
assert 's.deltaHistory.capture(' in rack and 'sendMode||audition' in rack
assert 'if(!effects->process(block,&routing,silence))throw' in export
assert 'fxTaps={}' in export and 'sidFxCrop(' in export
print('OK: independent source sends, insert default, per-song and slice automation, stereo export, prefix and own latency compensation')
