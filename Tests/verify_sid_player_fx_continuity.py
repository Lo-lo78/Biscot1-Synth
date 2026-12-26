"""Transport and live rack lifetime regression checks (source wiring)."""
from pathlib import Path
root=Path(__file__).resolve().parents[1]
rack=(root/'Source/SidPlayerFx.h').read_text()
proc=(root/'Source/PluginProcessor.cpp').read_text()
export=(root/'Source/SidWavExport.h').read_text()
assert 'sidPlayerFx.requestReset()' not in proc
assert 'void requestReset()noexcept{if(offline)' in rack
assert 'if(offline&&s.instance)s.instance->reset()' in rack
restore=rack.split(' void restore(){',1)[1].split(' Snapshot snapshot()',1)[0]
same=restore.split('if(same){',1)[1].split('Slot s;s.saved=',1)[0]
assert 'applyParameters(*old.instance,target.parameters)' in same
assert 'old.saved=std::move(target)' in same and 'continue;' in same
assert 'setStateInformation' not in same and 'replace(' not in same
assert 'auto decoder=instantiate(target,error)' in same and 'decoder->releaseResources()' in same
assert 's.saved.parameters=readParameters(*s.instance)' in rack
assert 'e->setAttribute("parameters",values.joinIntoString(" "))' in rack
assert 'slot.parameters=old.parameters' in rack
assert 'prepared&&rate==newRate&&block>=newBlock)return' in rack
assert 'if(routing)lastSendModes=routing->send' in rack
assert 'routing.send=lastSendModes' in rack
assert 'SidFxRoutingBlock routing{}' in rack.split('bool processIdleLocked',1)[1]
assert 'if(sidSeekTarget>=0){clockSidFx(true)' in proc
assert '}else clockSidFx(true);' in proc
assert 'renderedFrames<available&&sidPlayerFx.hasActiveFx()' in proc
assert 'sidPlayerFx.processIdleLocked(rest,sidComparingOriginal())' in proc
assert 'fxIdleClock{clockSidFx,dawRoute.allowLocalPlayer&&sidMode.load()&&!songPriority}' in proc
assert 'silent.clear();if(!sidPlayerFx.processIdleLocked(silent,sidComparingOriginal()))' in proc
assert 'if(effects)effects->requestReset()' in export
print('OK: transport-independent live processing, in-place recall, silent sends, no live reset, isolated export')
