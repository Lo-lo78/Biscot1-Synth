from release_version_guard import ROOT, release_version, release_artifact
import re
src=lambda path:(ROOT/path).read_text(encoding='utf-8')
e=src('Source/PluginEditor.cpp'); h=src('Source/PluginEditor.h'); prefs=src('Source/ShortcutPreferences.h'); panel=src('Source/ShortcutEditorPanel.h')
assert tuple(map(int, release_version.split('.'))) >= (0,99,8)
assert f'constexpr auto biscotVersion="{release_version}"' in e and '21 December 2026' in e
assert release_artifact in src('.github/workflows/build-windows.yml')
# The experimental player is compiled only when the feature flag is set.
flag=r'^#if defined\(BISCOT_NATIVE_SID_PLAYER\)\s*\n(.*?)^#endif[^\n]*'
def without_player(source):
    return re.sub(flag, '', source, flags=re.M | re.S)
def command_ids(source):
    return re.findall(r'Definition \{"([^"]+)"', source)
portable_definition=r'^#if defined\(BISCOT_PORTABLE_PLAYER\)\s*\n\s*Definition \{"sidCtlOpenTracker"[^\n]*\n#endif\s*'
vst_prefs=re.sub(portable_definition,'',prefs,flags=re.M)
assert 'sidCtlOpenTracker' in command_ids(prefs) and 'sidCtlOpenTracker' not in command_ids(vst_prefs)
base_ids=command_ids(without_player(vst_prefs))
ids=command_ids(vst_prefs)
assert len(base_ids)==len(set(base_ids))==217, base_ids
base_main=[i for i in base_ids if not i.startswith(("trackerPage","pat","song"))]
tracker_ids=[i for i in base_ids if i.startswith(("trackerPage","pat","song"))]
assert len(base_main)==42 and len(tracker_ids)==175
assert len(ids)==len(set(ids))==390 and ids[:44]==base_main+['fragmentPage','sidPlayer'] and all(i.startswith('sidCtl') for i in ids[44:-len(tracker_ids)]) and ids[-len(tracker_ids):]==tracker_ids, ids
assert "Definition {\"sidPlayer\", \"Open SID player\", {'P', alt}}" in prefs
assert "Definition {\"sidCtlPlayerFx\", \"SID Player: Open playlist VST3 FX\", {'F', alt}}" in prefs
assert "Definition {\"sidCtlPlaylistNew\", \"SID Player: New Playlist\", {'N', ctrl}}" in prefs
assert 'sidCtlAutosave' not in ids
base_editor=without_player(e)
for id in base_main: assert f'matches("{id}")' in base_editor,id
assert 'matches("sidPlayer")' in e and 'matches("sidPlayer")' not in base_editor
assert 'option(BISCOT_NATIVE_SID_PLAYER "Enable experimental native register-driven SID player" ON)' in src('CMakeLists.txt')
for needle in ['keyboardThemeFile()', 'loadKeyboardThemes();','keyboardThemes[(size_t)group]=next','shortcutSettings.original(chord)>=0','editShortcuts.grabKeyboardFocus()','grid.setDescription({})','edit.setDescription({})','parameterKeyboard::keyTarget','parameterKeyboard::blockTarget','keyboardTheme()?", Keyboard. "']:
    assert needle in e,needle
assert 'std::array<bool,mainGroupCount> keyboardThemes' in h
assert 'navigateList' in panel and 'disableSelected' in panel
for doc in [f'Docs/BISCOT1_{release_version}_GUIDE_EN.md',f'Docs/BISCOT1_{release_version}_GUIDA_IT.md',f'Docs/GITHUB_RELEASE_{release_version}_BODY_EN.md',f'RELEASE_NOTES_{release_version}.md']:
    for needle in [release_version,'Ctrl+Alt+K','Edit Shortcuts']: assert needle in src(doc),(doc,needle)
print(f'OK: {release_version} metadata, 42 base main commands + 172 optional SID commands + 175 tracker commands, theme and editor wiring')
