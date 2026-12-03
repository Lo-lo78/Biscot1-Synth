"""TEST16 source wiring: no speech / native control mutation on no-op navigation."""
from pathlib import Path
root=Path(__file__).resolve().parents[1]
p=(root/'Source/SidPlayerPanel.h').read_text(encoding='utf-8')
e=(root/'Source/PluginEditor.cpp').read_text(encoding='utf-8')
c=(root/'Source/PluginProcessor.cpp').read_text(encoding='utf-8')
assert 'if(!entering&&(title==rowTitle||title=="List. "+rowTitle))return;' in p
assert 'if(row==proc.currentSidEntry())return; // ignore duplicate native selection callbacks' in p
assert 'if(playlist.getSelectedRow()!=row)playlist.selectRow(row,true,true)' in p
assert 'if(next!=old)playlist.selectRow(next)' in p
assert 'else if(changed){refreshMarks();' in p
assert 'if(speak&&explicitRequest)announceToActiveScreenReader(grid,labelFor(selected));return;' in p
assert 'if(selectedLabelChanged||grid.getSelectedId()!=selected+1)' in p
assert 'if(next==current)return;' in p
assert 'if(next!=old)selectRow(next)' in p # export choices
assert 'if(target!=row)digiList.selectRow(target)' in e
assert 'if(digiList.getSelectedRow()!=target)digiList.selectRow(target,true,true)' in e
assert '||!titleChanged)return;' in e
assert 'if(proc.param(d.index)!=before)announce(grid,labelFor(selected));' in e
assert 'f->startSeconds==old.startSeconds&&f->endSeconds==old.endSeconds' in c
assert 'f->mix==old.mix)return;' in c
# Explicit Keyboard-theme recall, unlike a navigation edge, stays audible.
assert 'if(target==selected)announceToActiveScreenReader(grid,labelFor(selected))' in p
assert 'if(target==selected)announce(grid,labelFor(selected))' in e
print('OK: SID player and fragment no-op navigation, list titles, trim limits and intentional recall')
