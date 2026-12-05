"""Static regression checks for TEST31.19 integration (not a GUI/audio test)."""
from pathlib import Path
import re
root=Path(__file__).resolve().parents[1]
player=(root/'Source/SidPlayerPanel.h').read_text()
fx=(root/'Source/SidPlayerFxPanel.h').read_text()
editor=(root/'Source/PluginEditor.cpp').read_text()
proc=(root/'Source/PluginProcessor.cpp').read_text()
shortcuts=(root/'Source/ShortcutPreferences.h').read_text()
shared=player.split('bool sharedFxKey(',1)[1].split('void openPlayerFx(',1)[0]
for command in ['sidCtlBack','sidCtlForward','sidCtlSliceBack','sidCtlSliceForward','sidCtlCapturePrev','sidCtlCaptureNext','sidCtlJumpSliceStart','sidCtlJumpSliceEnd','sidCtlCompare','sidCtlPlay','sidCtlPause','sidCtlPlayerFx','sidCtlTheme']:
    assert f'"{command}"' in shared, command
assert 'closePlayerFx();return true;' in shared
assert 'onPlayerKey(key,' in fx and 'return sharedFxKey(key,typing)' in player
assert 'lastFocus=focusSlot(proc.sidPlayerUi.focus)' in player and 'lastFocus=target' in player
assert 'restoreAfterHostFocus()' in editor and 'rememberFocus(&playlist)' in player
assert 'WM_CLOSE' in editor and 'equalsIgnoreCase("REAPERwnd")' in editor
assert 'chord.code==\'C\'&&chord.mods==alt' in shortcuts
copy=editor.split('bool BiscotEditor::copyPasteOperator',1)[1].split('void BiscotEditor::requestHostClose',1)[0]
for token in ['group<1||group>3','op<=3','other->low!=d.low','other->high!=d.high','other->step!=d.step','other->choices','p->getValue()','p->setValueNotifyingHost(item.second)']:
    assert token in copy,token
catalog=(root/'Source/ParameterCatalog.h').read_text()
rows=re.findall(r'\{(\d+),\s*"Op([123]) ([^"]+)",\s*([^,]+),\s*([^,]+),\s*([^,]+),\s*[^,]+,\s*"([^"]*)"\}',catalog)
by_op={n:{suffix:(low,high,step,choices) for _,op,suffix,low,high,step,choices in rows if op==str(n)} for n in range(1,4)}
common={s for s,v in by_op[1].items() if all(by_op[n].get(s)==v for n in [2,3])}
assert {'Wave','Level','Pan','Drift'}<=common
assert len(common)>10
compare=proc.split('juce::String BiscotProcessor::toggleSidCompare()',1)[1].split('void BiscotProcessor::setSidGridEditing',1)[0]
assert 'captureSidMix(false)' in compare
assert 'previousKey==nextKey' in compare and '!pitchAutomation' in compare
assert compare.index('applySidRenderControls(&mix)')<compare.index('++sidCheckpointGeneration')<compare.index('sidSeekWake.notify_one()')
print('Shared FX shortcuts, focus restoration, oscillator clipboard and live Compare wiring checked; common named catalog parameters:',len(common))
