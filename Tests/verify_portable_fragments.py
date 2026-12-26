"""Static source integration guards; actual JUCE/NVDA behavior needs Windows."""
from pathlib import Path
import re
root=Path(__file__).resolve().parents[1]
read=lambda path:(root/path).read_text(encoding='utf-8')
app=read('Source/PortablePlayerMain.cpp'); editor=read('Source/PluginEditor.cpp'); prefs=read('Source/ShortcutPreferences.h'); panel=read('Source/SidPlayerPanel.h'); proc=read('Source/PluginProcessor.cpp'); cmake=read('CMakeLists.txt'); ci=read('.github/workflows/build-windows.yml')
assert 'Definition {"sidCtlOpenTracker", "SID Player: Open Commodore 64 tracker", {\'Q\', alt|shift}}' in prefs
assert 'Definition {"sidCtlSliceStart", "SID Player: Edit Slice Start", {\'Q\', alt}}' in prefs
assert 'matches("sidCtlOpenTracker")&&onOpenTracker' in panel
assert 'panel.onCaptureCompleted=[this]{' in app and 'safe->openFragments(true)' in app and 'juce::MessageManager::callAsync' in app
assert 'panel.onOpenSampler=[this](int target){if(target==13)openFragments();}' in app
assert 'fragmentPanel=std::make_unique<BiscotEditor>(processor)' in app
assert 'if(fragmentPage())return true; // list Enter never opens MIDI mapping in portable' in editor
assert 'fragmentPanel->onPortableFragmentSave=[this]{projectDialog(true);}' in app
assert 'fragmentPanel->onPortableFragmentSaveAs=[this]{projectDialog(true,true);}' in app
assert 'processor.saveC64TrackerProject(file)' in app
assert 'tree.addChild(snapshotTrackerFragments(),-1,nullptr)' in proc
assert 'processor.snapshotSidWorkspace(true)' in app
assert 'fragmentOriginChip' in app and 'activateAfterWorkspace()' in app
assert 'onPortableShortcutSave(proposed)' in editor and 'shortcutsState=next;panel.updateShortcutHints()' in app
assert 'Source/PluginEditor.cpp' in cmake.split('target_sources(Biscot1Player PRIVATE',1)[1].split('target_compile_features',1)[0]
assert 'BiscotPortableShortcutSettingsTest' in cmake
assert 'build_vst3:' in ci and 'default: true' in ci
assert "if: ${{ github.event_name != 'workflow_dispatch' || inputs.build_vst3 }}" in ci
assert "if: ${{ github.event_name == 'workflow_dispatch' && !inputs.build_vst3 }}" in ci
assert 'cmake --build build --config Release --target Biscot1Player --parallel 2' in ci
block=ci.split('Build shared regression executables (Player only)',1)[1].split('--parallel 2',1)[0]
assert 'Biscot1_VST3' not in block and re.search(r'\bBiscot1\b',block) is None
built=set(block.split('--target',1)[1].split()); smoke=set(re.findall(r'--target (\w+) --parallel',ci))
executables=set(re.findall(r'run: \.\\build\\Release\\(\w+)\.exe',ci))
assert executables<=built|smoke,executables-built-smoke
for target in built|smoke:
    assert re.search(r'(?:add_executable|juce_add_gui_app)\s*\(\s*'+re.escape(target)+r'\b',cmake),target
print('OK: shared portable Fragment workspace, project/playlist separation, shortcut, and complete Player-only CI target coverage')
# TEST32.58: shared offline export must snapshot inputs before starting a worker,
# announce percentage progress, and retain both artifacts on normal pushes.
job=read('Source/TrackerC64ExportJob.h'); compiler=read('Source/TrackerC64Program.h'); cycles=read('Source/TrackerC64CycleMeasure.h')
for src,processor in ((editor,'proc'),(app,'processor')):
    assert f'safe->{processor}.prepareNativeTrackerExport(profile)' in src
    assert f'safe->{processor}.rememberNativeTrackerExportReport(stamp,program)' in src
    assert 'c64ExportOperation.start(*safe' in src
assert 'patternBanks=trackerNativePatterns,songBanks=trackerNativeSongs' in proc
assert 'fragments=std::move(imported)' in proc
assert 'class C64ExportOperation final:private juce::Timer' in job
assert 'PlayerOperationDialog' in job and 'updateProgress(p,' in job
assert 'worker->signalThreadShouldExit()' in job and 'waitForThreadToExit(-1)' in job
assert 'verifiedNominalPeak(p)' in proc and 'deep->verify(candidate)' in compiler
assert 'elapsed!=40+28*written' in cycles and '!bus.valid' in cycles
assert 'SID file size, Legacy estimate' in proc
assert ci.count("if: ${{ github.event_name != 'workflow_dispatch' || inputs.build_vst3 }}")==3
print('OK: shared deep C64 export, offline verification, progress and default two-product CI')

# TEST32.59 BuildFix: the portable editor inherits Component, which has no
# getHostContext(). The two host-context callers and shortcut gestures must
# be compiled out, not merely bypassed at runtime.
header=read('Source/PluginEditor.h')
assert re.search(r'#if defined\(BISCOT_PORTABLE_PLAYER\)\s+using BiscotEditorBase = juce::Component;\s+#else\s+using BiscotEditorBase = juce::AudioProcessorEditor;\s+#endif',header)
for name, next_name, fallback, host_token in (
    ('getHostAutomationEnvelopeState','syncAutomationIndicator','return -1;','getHostContext()'),
    ('toggleHostAutomationEnvelope','handleAutomationShortcut','return false;','getHostContext()'),
    ('handleAutomationShortcut','keyPressed','return false;','param->beginChangeGesture()'),
):
    block=editor.split('BiscotEditor::'+name+'(',1)[1].split('BiscotEditor::'+next_name+'(',1)[0]
    guard=re.search(r'\{\s*#if defined\(BISCOT_PORTABLE_PLAYER\)(.*?)#else(.*?)#endif\s*\}',block,re.S)
    assert guard, name
    portable, hosted=guard.groups()
    assert fallback in portable and host_token not in portable and host_token in hosted,name
    assert 'getHostContext()' not in portable and 'param->beginChangeGesture()' not in portable,name
assert editor.count('getHostContext()')==2
print('OK: portable Component excludes DAW-only host-context calls and gestures')

# 0.99.84: only the verified Fast export is exposed; project I/O is a
# separate File action in F1/F2/F3.
native=read('Source/TrackerC64NativeCompiler.h')
monitor=read('Source/TrackerC64Monitor.h')
menus=read('Source/CommandMenus.h').split('inline CommandMenus::Items nativeTrackerFileItems',1)[1].split('inline int trackerMenuCategory',1)[0]
for item,label in ((10014,'Load C64 project'),(10016,'Save C64 project'),(10018,'Export SID'),(10019,'Export PRG')):
    assert f'{{{item},"{label}"' in menus
assert menus.index('"Load C64 project"')<menus.index('"Open SID Fragments"')<menus.index('"Save C64 project"')<menus.index('"Export"')
assert 'Legacy' not in menus
for src in (editor,app):
    export=src.split('void '+('BiscotEditor::' if src is editor else '')+'openC64TrackerExport(int action',1)[1]
    assert 'const bool sidFormat=result==7;' in export
    assert 'const auto profile=c64tracker::ExportProfile::fast;' in export
    assert 'prepareNativeTrackerExport(profile)' in export
    assert 'menu.addItem(1,"Export SID, Legacy")' not in export
assert 'onNativeFileAction' in app and 'onNativeFileAction' in editor
assert 'if(profile==c64tracker::ExportProfile::legacy)' in proc
assert 'resolveNativeArrangement(cfg' in proc and 'compileGeneralNative(input,profile,&deep,true)' in proc
assert 'verifyZeroPageFreeImage(in,image' in native and 'compileResolvedLegacy(' not in native
assert 'Select Legacy explicitly' not in native
assert 'i<12' in monitor and ',0,11)' in monitor
assert 'nativeTrackerLastCompiledReport->stamp==nativeTrackerExportStamp()' in proc
for field in ('RAM loaded','BSS','Zero Page','CPU mean','CPU maximum'):
    assert field in proc
print('OK: official Export with direct project actions, matching revision monitor and standalone native verification')

# TEST32.64: automatic recovery is not a user-selected project destination.
assert 'loadTrackerProject(trackerProjectFile(),false)' in app
assert 'processor.saveC64TrackerProject(trackerProjectFile(),false)' in app
assert 'if(ok&&remember){c64SavedProjectFile=file;' in proc
assert 'if(remember){c64SavedProjectFile=file;' in proc
assert 'currentC64Project.existsAsFile()' in app
reset=read('Source/TrackerResetConfirmation.h')
assert 'c64SavedProjectFile.existsAsFile()' in reset
assert 'juce::MessageManager::callAsync([safe,&processor,reset,report,subject]' in reset
assert 'if(file==juce::File{}){report("Initialize cancelled");return;}' in reset
assert 'target.getFileName()' in reset
assert 'bestBudget' in native and 'in.config.cyclesPerFrame()*preferredPeak/100' in native
print('OK: recovery cannot become the first named project save; verified native candidate budget selection')

# TEST32.65: both project setup dialogs use the shared integer-frame selector,
# while the project loader preserves legacy free BPM until the user converts.
tempo=read('Source/TrackerC64TempoDialog.h')
for src in (editor,app):
    assert 'addC64TempoSelector(*d,c,true)' in src
    assert 'addTextEditor("bpm"' not in src and 'getTextEditorContents("bpm")' not in src
    assert 'const unsigned selectedFrames=unsigned(d->getComboBoxComponent("bpm")->getSelectedId());' in src
    assert 'config.setNativeStepFrames(selectedFrames)' in src
    assert 'applyNativeTrackerProjectProperties(std::move(config))' in src
    assert 'if(result==10)' in src and 'showC64TempoDialog(*safe' in src
for panel in (read("Source/TrackerPatternPanel.cpp"),read("Source/TrackerSongPanel.cpp")):
    assert '{10021,"Project BPM"' in panel
assert 'box.addItem(c64TempoLabel(c,n),int(n))' in tempo
assert 'bpm->setEditableText(false)' in tempo and 'clock->onChange=' in tempo
assert 'c64TrackerFramesPerStep' in proc and 'c.restoreTempo(' in proc
assert 'grid=cfg.stepFrames()' in read('Source/TrackerC64Song.h')
assert 'TrackerC64TempoTest' in cmake and 'TrackerC64TempoTest.exe' in ci
print('OK: shared native tempo selector, PAL/NTSC clock changes, project persistence and explicit legacy conversion')
