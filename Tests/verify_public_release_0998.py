from release_version_guard import ROOT, release_version, release_artifact
import re
src=lambda path:(ROOT/path).read_text(encoding='utf-8')
e=src('Source/PluginEditor.cpp'); h=src('Source/PluginEditor.h'); prefs=src('Source/ShortcutPreferences.h'); panel=src('Source/ShortcutEditorPanel.h')
assert tuple(map(int, release_version.split('.'))) >= (0,99,8)
assert f'constexpr auto biscotVersion="{release_version}"' in e and '30 November 2026' in e
assert release_artifact in src('.github/workflows/build-windows.yml')
ids=re.findall(r'Definition \{"([^"]+)"',prefs)
assert len(ids)==len(set(ids))==27
for id in ids: assert f'matches("{id}")' in e,id
for needle in ['keyboardThemeFile()', 'loadKeyboardThemes();','keyboardThemes[(size_t)group]=next','shortcutSettings.original(chord)>=0','editShortcuts.grabKeyboardFocus()','grid.setDescription(hint("grid"))','edit.setDescription(hint("numeric"))','parameterKeyboard::keyTarget','parameterKeyboard::blockTarget','keyboardTheme()?", Keyboard. "']:
    assert needle in e,needle
assert 'std::array<bool,12> keyboardThemes' in h
assert 'navigateList' in panel and 'disableSelected' in panel
for doc in [f'Docs/BISCOT1_{release_version}_GUIDE_EN.md',f'Docs/BISCOT1_{release_version}_GUIDA_IT.md',f'Docs/GITHUB_RELEASE_{release_version}_BODY_EN.md',f'RELEASE_NOTES_{release_version}.md']:
    for needle in [release_version,'Ctrl+Alt+K','Edit Shortcuts','27']: assert needle in src(doc),(doc,needle)
print(f'OK: {release_version} metadata, 27 command dispatches, theme and editor wiring')
