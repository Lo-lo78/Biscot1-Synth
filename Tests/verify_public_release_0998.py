from release_version_guard import ROOT, release_version, release_artifact
import re
src=lambda path:(ROOT/path).read_text(encoding='utf-8')
e=src('Source/PluginEditor.cpp'); h=src('Source/PluginEditor.h'); prefs=src('Source/ShortcutPreferences.h'); panel=src('Source/ShortcutEditorPanel.h')
assert release_version=='0.99.8'
assert 'constexpr auto biscotVersion="0.99.8"' in e and '29 November 2026' in e
assert release_artifact in src('.github/workflows/build-windows.yml')
ids=re.findall(r'Definition \{"([^"]+)"',prefs)
assert len(ids)==len(set(ids))==27
for id in ids: assert f'matches("{id}")' in e,id
for needle in ['keyboardThemeFile()', 'loadKeyboardThemes();','keyboardThemes[(size_t)group]=next','shortcutSettings.original(chord)>=0','editShortcuts.grabKeyboardFocus()','grid.setDescription(hint("grid"))','edit.setDescription(hint("numeric"))','parameterKeyboard::keyTarget','parameterKeyboard::blockTarget','keyboardTheme()?", Keyboard. "']:
    assert needle in e,needle
assert 'std::array<bool,12> keyboardThemes' in h
assert 'navigateList' in panel and 'disableSelected' in panel
for doc in ['Docs/BISCOT1_0.99.8_GUIDE_EN.md','Docs/BISCOT1_0.99.8_GUIDA_IT.md','Docs/GITHUB_RELEASE_0.99.8_BODY_EN.md','RELEASE_NOTES_0.99.8.md']:
    for needle in ['0.99.8','Ctrl+Alt+K','Edit Shortcuts','27']: assert needle in src(doc),(doc,needle)
print('OK: 0.99.8 metadata, 27 command dispatches, theme and editor wiring')
