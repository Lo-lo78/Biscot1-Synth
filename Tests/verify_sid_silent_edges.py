"""TEST16 source wiring: no speech / native control mutation on no-op navigation."""
from pathlib import Path
root=Path(__file__).resolve().parents[1]
p=(root/'Source/SidPlayerPanel.h').read_text(encoding='utf-8')
e=(root/'Source/PluginEditor.cpp').read_text(encoding='utf-8')
c=(root/'Source/PluginProcessor.cpp').read_text(encoding='utf-8')
assert 'if(!entering&&(title==rowTitle||title=="List. "+rowTitle))return;' in p
assert 'if(song==proc.currentSidEntry())return;' in p
assert 'if(playlist.getSelectedRow()!=row)playlist.selectRow(row,true,true)' in p
assert 'if(next!=old)playlist.selectRow(next)' in p
assert 'else if(changed){refreshMarks();' in p
assert 'if(speak&&explicitRequest)announceToActiveScreenReader(grid,formatted(i,gridValue(i)));return;' in p
assert 'if(selectedLabelChanged||grid.getSelectedId()!=selected+1)' in p
assert 'if(next==current)return;' in p
assert 'if(next!=old)selectRow(next)' in p # export choices
assert 'if(target!=row)digiList.selectRow(target)' in e
assert 'if(digiList.getSelectedRow()!=target)digiList.selectRow(target,true,true)' in e
assert '||!titleChanged)return;' in e
assert 'if(proc.param(d.index)!=before)announce(grid,currentIndex()==275?proc.digiNoteLabel():formatValue(currentIndex()));' in e
assert 'f->startSeconds==old.startSeconds&&f->endSeconds==old.endSeconds' in c
assert 'f->mix==old.mix)return;' in c
# Explicit Keyboard-theme recall, unlike a navigation edge, stays audible.
assert 'if(target==selected)announceToActiveScreenReader(grid,labelFor(selected))' in p
assert 'if(target==selected)announce(grid,labelFor(selected))' in e
print('OK: SID player and fragment no-op navigation, list titles, trim limits and intentional recall')

# TEST31.54.1: playlist shortcut is a transient Tab announcement, never row metadata.
assert 'playlist.setDescription({});' in p
assert 'hint(playlist,"sidCtlList")' not in p
assert 'playlist.setDescription(shortcut' not in p
move=p.split('void moveFocus(',1)[1].split('void playStop()',1)[0]
assert 'source!=target&&target==&playlist&&shortcutSettings&&playlist.hasKeyboardFocus(true)' in move
assert 'shortcutSettings->hint("sidCtlList")' in move
assert 'announceToActiveScreenReader(playlist,shortcut,true)' in move
assert p.count('shortcutSettings->hint("sidCtlList")')==1
assert 'if(code==K::tabKey&&(m==0||m==shortcuts::shift)){if(source!=&edit||commitEdit(false))moveFocus(source,shift?-1:1);return true;}' in p
print('OK TEST31.54.1: list shortcut is spoken only on Tab entry, not stored as accessible metadata')
