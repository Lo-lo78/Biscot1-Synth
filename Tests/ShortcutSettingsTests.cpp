#include "../Source/ShortcutPreferences.h"
#include <iostream>
#include <source_location>
#include "../Source/SynthSectionNavigation.h"
static int testShortcutSettings()
{
    using namespace biscot::shortcuts;
    Settings settings;
    int errors = 0;
    const auto check = [&] (bool ok, const std::source_location where = std::source_location::current()) {
        if (!ok) { ++errors; std::cerr << where.file_name() << ':' << where.line() << ": check failed\n"; }
    };
    for(int scope:{synthScope,sidScope,sidGridScope,sidPlayerAreaScope,sidFxScope,sidListScope,patternScope,songScope}) {
        check(isHostUndoChord({'Z',ctrl}));
        check(isHostUndoChord({'Z',ctrl|shift}));
        const bool tracker=scope==patternScope||scope==songScope;
        check(assignable({'Z',ctrl},scope)==tracker);
        check(assignable({'Z',ctrl|shift},scope)==tracker);
        check((settings.assigned({'Z',ctrl},scope)>=0)==tracker);
        check((settings.assigned({'Z',ctrl|shift},scope)>=0)==tracker);
    }
    check(!isHostUndoChord({'Z',ctrl|alt}));
    check(!isHostUndoChord({'Z',ctrl|alt|shift}));
    check(!isHostUndoChord({'Z',0}));
    check(isHostUndoKey(K('z',juce::ModifierKeys(ctrl),26)));
    check(isHostUndoKey(K(26,juce::ModifierKeys(ctrl|shift),26)));
    check(!isHostUndoKey(K('Z',juce::ModifierKeys(ctrl|alt),26)));
    check(settings.get("patKeyFrameEditor")==Chord{K::returnKey,ctrl|alt});
    check(settings.get("patKeyTempoUp")==Chord{K::upKey,ctrl|alt|shift});
    check(settings.get("songKeyTempoDown")==Chord{K::downKey,ctrl|alt|shift});
    check(settings.get("songKeyProjectProperties")==Chord{'P',ctrl|alt|shift});
    check(settings.get("patKeyRegionUp")==Chord{'1',ctrl});
    check(settings.get("patKeyRegionDown")==Chord{'2',ctrl});
    check(settings.get("patKeyRegionRepeat")==Chord{'3',ctrl});
    check(settings.get("songKeyRegionRepeat")==Chord{'3',ctrl});
    check(settings.get("patKeySlotPrev")==Chord{K::upKey,ctrl});
    check(settings.get("songKeySlotNext")==Chord{K::downKey,ctrl});
    check(settings.get("patKeyNonemptyPrev")==Chord{K::upKey,ctrl|alt});
    check(settings.get("songKeyNonemptyNext")==Chord{K::downKey,ctrl|alt});
    check(settings.get("songKeyExport")==disabledChord);
    check(!trackerActionKey(settings,toKey({K::returnKey,shift}),songScope,false).has_value());
    {
        juce::XmlElement old("SHORTCUTS");auto* k=old.createNewChildElement("KEY");k->setAttribute("id","songKeyExport");k->setAttribute("code",K::returnKey);k->setAttribute("mods",shift);
        const auto f=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("biscot-export-menu-migration",".xml");
        check(f.replaceWithText(old.toString()));const auto migrated=Settings::load(f);check(migrated.get("songKeyExport")==disabledChord);f.deleteFile();
    }
    const auto theme = indexOf ("theme");
    const auto grid = indexOf ("grid");
    const auto defaultTheme = settings.get (theme);
#if defined(BISCOT_NATIVE_SID_PLAYER)
#if defined(BISCOT_PORTABLE_PLAYER)
    check (definitions.size() == 399);
    check(settings.get("sidCtlOpenTracker")==Chord{'Q',alt|shift});
    check(settings.get("sidCtlSliceStart")==Chord{'Q',alt});
    for(int scope:{sidGridScope,sidPlayerAreaScope,sidListScope})check(settings.assigned({'Q',alt|shift},scope)==indexOf("sidCtlOpenTracker"));
#else
    check (definitions.size() == 398);
#endif
    for(int i=1;i<=10;++i){
        const int digit='0'+i%10;
        const auto marker="sidCtlMarker"+juce::String(i),set="sidCtlMarkerSet"+juce::String(i);
        const auto info=i==10?juce::String("sidCtlPlaylistName"):"sidCtlInfo"+juce::String(i);
        for(int scope:{sidGridScope,sidPlayerAreaScope,sidListScope}){
            check(settings.assigned({digit,0},scope)==indexOf(marker.toRawUTF8()));
            check(settings.assigned({digit,shift},scope)==indexOf(set.toRawUTF8()));
            check(settings.assigned({digit,ctrl},scope)==indexOf(info.toRawUTF8()));
        }
    }
    check(settings.get("sidCtlMarkerPrevBank")==Chord{0x27,0});
    check(settings.get("sidCtlMarkerNextBank")==Chord{0xec,0});
    check(settings.get("sidCtlPositionInfo")==Chord{0x27,ctrl});
    check(settings.get("sidCtlRememberPosition")==Chord{'P',ctrl|alt});
    check(fromKey(K(0xcc,juce::ModifierKeys(0),0xec))==Chord{0xec,0});
    {
        juce::XmlElement old("SHORTCUTS");auto* k=old.createNewChildElement("KEY");k->setAttribute("id","sidCtlPlaylistName");k->setAttribute("code",'0');k->setAttribute("mods",0);
        const auto f=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("biscot-marker-migration",".xml");
        check(f.replaceWithText(old.toString()));const auto migrated=Settings::load(f);check(migrated.get("sidCtlPlaylistName")==Chord{'0',ctrl});check(migrated.get("sidCtlMarker10")==Chord{'0',0});f.deleteFile();
    }

    check (indexOf ("sidCtlExtractDigi") < 0);
    for(int scope:{sidGridScope,sidPlayerAreaScope,sidListScope,sidFxScope})check(settings.assigned({'M',ctrl|shift},scope)==indexOf("sidCtlMetronome"));
    check (indexOf ("sidCtlAutosave") < 0);
    check (settings.get("sidCtlPlayerFx")==Chord{'F',alt});
    check(settings.get("sidCtlFade")==Chord{'I',ctrl});
    check(settings.assigned({K::F1Key,0},sidFxScope)==indexOf("sidCtlFxSlot1"));
    check(settings.assigned({K::F1Key,0},sidGridScope)==indexOf("sidCtlPage1"));
    check(settings.assigned({K::F5Key,0},sidFxScope)==indexOf("sidCtlFxRowsDown"));
    check(settings.assigned({K::F6Key,0},sidFxScope)==indexOf("sidCtlFxRowsUp"));
    check(settings.assigned({'A',ctrl},sidListScope)==indexOf("sidCtlListAll"));
    check(settings.assigned({K::deleteKey,0},sidFxScope)==indexOf("sidCtlFxRemove"));
    check(settings.assigned({K::deleteKey,0},sidListScope)==indexOf("sidCtlListDelete"));
    {
        juce::XmlElement oldFxDelete("SHORTCUTS");
        auto* key=oldFxDelete.createNewChildElement("KEY");key->setAttribute("id","sidCtlFxRemove");key->setAttribute("code",K::deleteKey);key->setAttribute("mods",ctrl);
        const auto oldFile=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("biscot-fx-delete-migration",".xml");
        check(oldFile.replaceWithText(oldFxDelete.toString()));
        check(Settings::load(oldFile).get("sidCtlFxRemove")==Chord{K::deleteKey,0});
        oldFxDelete.setAttribute("sidFxDeleteKey",1);check(oldFile.replaceWithText(oldFxDelete.toString()));
        check(Settings::load(oldFile).get("sidCtlFxRemove")==Chord{K::deleteKey,ctrl});
        oldFile.deleteFile();
    }
    check (settings.get("sidCtlPlaylistNew")==Chord{'N',ctrl});
    check(settings.get("sidCtlCompare")==Chord{K::F9Key,0});
    check(settings.assigned({K::F9Key,0},sidGridScope)==indexOf("sidCtlCompare"));
    check(settings.assigned({K::F9Key,0},sidPlayerAreaScope)==indexOf("sidCtlCompare"));
    check(settings.assigned({'M',ctrl},sidGridScope)==indexOf("sidCtlGridInfinite"));
    check(settings.assigned({'M',ctrl},sidPlayerAreaScope)<0);
    check(settings.get("sidCtlChipSelector")==Chord{'H',alt});
    for(auto* id:{"sidCtlChip1","sidCtlChip2","sidCtlChip3","sidCtlChip4"})check(indexOf(id)<0);
    check (settings.get ("fragmentPage") == Chord {'S', alt});
    check (settings.get ("sidCtlPlaylistSave") == Chord {'S', ctrl});
    check (settings.assigned({'S',ctrl},true)==indexOf("sidCtlPlaylistSave"));
    check (settings.get ("sidPlayer") == Chord {'P', alt});
    {
        Settings navigation;
        check(navigation.samplerPageForPlayer({'D',alt})==4);
        check(navigation.samplerPageForPlayer({'S',alt})==13);
        check(navigation.samplerPageForPlayer({'S',ctrl})==-1);
        check(navigation.samplerPageForPlayer({'P',alt})==-1);
        check(navigation.change(indexOf("digiPage"),{'J',alt}).isEmpty());
        check(navigation.samplerPageForPlayer({'D',alt})==-1);
        check(navigation.samplerPageForPlayer({'J',alt})==4);
        check(navigation.change(indexOf("sidCtlOpen"),{'J',alt}).isEmpty());
        check(navigation.samplerPageForPlayer({'J',alt})==-1);
        check(navigation.change(indexOf("fragmentPage"),disabledChord).isEmpty());
        check(navigation.samplerPageForPlayer({'S',alt})==-1);
    }
    // Listening volume is shared by the SID grid and playlist, not by the dedicated FX navigation.
    for(int scope:{sidGridScope,sidPlayerAreaScope,sidListScope}){
        check(settings.assigned({K::upKey,ctrl},scope)==indexOf("sidCtlVolumeUp"));
        check(settings.assigned({K::downKey,ctrl},scope)==indexOf("sidCtlVolumeDown"));
    }
    check(settings.get("sidCtlPrevFile")==disabledChord&&settings.get("sidCtlNextFile")==disabledChord);
    check(settings.assigned({K::upKey,ctrl},sidFxScope)==indexOf("sidCtlFxPrev"));
    check(settings.assigned({K::downKey,ctrl},sidFxScope)==indexOf("sidCtlFxNext"));
    check(settings.assigned({K::leftKey,ctrl},sidGridScope)==indexOf("sidCtlBack"));
    for(int scope:{sidGridScope,sidPlayerAreaScope}){
      check(settings.assigned({K::leftKey,ctrl|shift},scope)==indexOf("sidCtlSliceBack"));
      check(settings.assigned({K::rightKey,ctrl|shift},scope)==indexOf("sidCtlSliceForward"));
    }
    check(settings.assigned({K::leftKey,0},sidGridScope)<0);
    check(settings.assigned({K::leftKey,0},sidPlayerAreaScope)==indexOf("sidCtlPlayerBack"));
    check(settings.assigned({'K',ctrl|alt},sidGridScope)==indexOf("sidCtlTheme"));
    check(settings.assigned({'K',ctrl|alt},sidPlayerAreaScope)==indexOf("sidCtlTheme"));
    {
        Settings scoped;
        const Chord jump{'J',ctrl};
        const Chord freeChord{'U',ctrl};
        const auto jumpIndex=indexOf("sidCtlJumpPosition");
        // Ctrl+J belongs to precise position seeking since TEST31.47.
        for(int scope:{sidGridScope,sidPlayerAreaScope,sidListScope})
            check(scoped.assigned(jump,scope)==jumpIndex);
        for(const auto* id:{"sidCtlVolumeUp","sidCtlPrevFile","sidCtlOpen"})
            check(scoped.change(indexOf(id),jump).isNotEmpty());
        // The global volume now overlaps both grid and list scopes.
        check(scoped.change(indexOf("sidCtlVolumeUp"),freeChord).isEmpty());
        check(scoped.change(indexOf("sidCtlPrevFile"),freeChord).isNotEmpty());
        check(scoped.assigned(freeChord,sidPlayerAreaScope)==indexOf("sidCtlVolumeUp"));
        check(scoped.assigned(freeChord,sidGridScope)==indexOf("sidCtlVolumeUp"));
        check(scoped.change(indexOf("sidCtlOpen"),freeChord).isNotEmpty());
        check(scoped.change(indexOf("sidCtlVolumeUp"),{K::upKey,ctrl}).isEmpty());
        check(scoped.assigned(jump,sidGridScope)==jumpIndex);
    }
    check (settings.get ("sidCtlAuto") == Chord {'A', ctrl|shift});
    check (settings.get ("sidCtlFaster") == Chord {K::pageUpKey, ctrl});
    check (settings.get ("sidCtlInfo") == Chord {'I', alt});
    check (settings.get ("sidCtlExport") == Chord {'E', alt|shift});
    {
        Settings previous;
        const auto row=indexOf("sidCtlExport");
        check(previous.change(row,{'W',alt|shift}).isEmpty());
        const auto f=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("biscot-export-shortcut-migration",".xml");
        check(previous.save(f));auto legacy=juce::XmlDocument::parse(f);check(legacy!=nullptr);
        if(legacy){legacy->removeAttribute("sidExportEKey");check(f.replaceWithText(legacy->toString()));}
        check(Settings::load(f).get("sidCtlExport")==Chord{'E',alt|shift});
        // The new marker preserves a deliberately assigned former default.
        check(previous.save(f));check(Settings::load(f).get("sidCtlExport")==Chord{'W',alt|shift});
        check(previous.change(indexOf("sidCtlOpen"),{'E',alt|shift}).isEmpty());
        check(previous.save(f));legacy=juce::XmlDocument::parse(f);check(legacy!=nullptr);
        if(legacy){legacy->removeAttribute("sidExportEKey");check(f.replaceWithText(legacy->toString()));}
        const auto conflict=Settings::load(f);check(conflict.get("sidCtlExport")==Chord{'W',alt|shift});check(conflict.get("sidCtlOpen")==Chord{'E',alt|shift});
        f.deleteFile();
    }
    check (settings.get ("sidCtlPause") == Chord {K::spaceKey, ctrl});
    check (settings.get ("sidCtlSlower") == Chord {K::pageDownKey, ctrl});
    check (settings.get ("sidCtlScanUp") == disabledChord);
    check (settings.get ("sidCtlScanDown") == disabledChord);
    check (settings.get ("sidCtlSeekStepUp") == disabledChord);
    check (settings.get ("sidCtlSeekStepDown") == disabledChord);
    check(settings.get("sidCtlSeekLargeUp")==disabledChord);
    check(settings.get("sidCtlSeekLargeDown")==disabledChord);
    for (const int code : {K::pageUpKey,K::pageDownKey}) {
        check(settings.assigned({code,alt},sidGridScope)<0);
        check(settings.assigned({code,alt},sidPlayerAreaScope)<0);
        check(settings.assigned({code,alt},sidFxScope)==indexOf(code==K::pageUpKey?"sidCtlFxLargeUp":"sidCtlFxLargeDown"));
    }
    check (settings.get ("sidCtlReset") == Chord {K::backspaceKey, 0});
    check (settings.get ("sidCtlCaptureStart") == Chord {'Q', ctrl});
    check (settings.get ("sidCtlCaptureEnd") == Chord {'W', ctrl});
    check (settings.get ("sidCtlSliceStart") == Chord {'Q', alt});
    check (settings.get ("sidCtlSliceEnd") == Chord {'W', alt});
    check (settings.get ("sidCtlSliceGlobal") == Chord {'G', alt});
    check (settings.get ("sidCtlSeekInterval") == Chord {'V', alt});
    check (settings.get ("sidCtlSliceSeekInterval") == Chord {'V', alt | shift});
    check (settings.get ("sidCtlRewind") == Chord {K::spaceKey, ctrl|alt});
    check (settings.get ("sidCtlSliceClear") == Chord {K::backspaceKey, shift});
    check (settings.get ("sidCtlCaptureLoop") == Chord {'L', ctrl});
    check (settings.get ("sidCtlCapturePrev") == Chord {K::leftKey, ctrl | alt});
    check (settings.get ("sidCtlCaptureNext") == Chord {K::rightKey, ctrl | alt});
    check (settings.get ("sidCtlCaptureNearestPrev") == Chord {K::upKey, ctrl | alt});
    check (settings.get ("sidCtlCaptureNearestNext") == Chord {K::downKey, ctrl | alt});
    check (settings.get ("sidCtlVarispeedUp") == disabledChord);
    check (settings.get ("sidCtlMap") == disabledChord);
    check (editorGroup(size_t(indexOf("sidCtlMap")))==-1);
    // Test a legacy shortcut file with the old default varispeed chords.
    const auto legacyFile=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("biscot-seek-migration", ".xml");
    juce::XmlElement legacy("SHORTCUTS");legacy.setAttribute("sidTransportKeys",1);
    auto* legacyKey=legacy.createNewChildElement("KEY");legacyKey->setAttribute("id","sidCtlVarispeedUp");legacyKey->setAttribute("code",K::pageUpKey);legacyKey->setAttribute("mods",ctrl|shift);
    auto* legacyDown=legacy.createNewChildElement("KEY");legacyDown->setAttribute("id","sidCtlVarispeedDown");legacyDown->setAttribute("code",K::pageDownKey);legacyDown->setAttribute("mods",ctrl|shift);
    auto* retiredKey=legacy.createNewChildElement("KEY");retiredKey->setAttribute("id","sidCtlScanUp");retiredKey->setAttribute("code",'J');retiredKey->setAttribute("mods",alt);
    auto* retiredMap=legacy.createNewChildElement("KEY");retiredMap->setAttribute("id","sidCtlMap");retiredMap->setAttribute("code",K::returnKey);retiredMap->setAttribute("mods",alt);
    auto* retiredIncomplete=legacy.createNewChildElement("KEY");retiredIncomplete->setAttribute("id","sidCtlScanDown");
    auto* customKey=legacy.createNewChildElement("KEY");customKey->setAttribute("id","sidCtlOpen");customKey->setAttribute("code",'J');customKey->setAttribute("mods",alt);
    auto* oldSeek=legacy.createNewChildElement("KEY");oldSeek->setAttribute("id","sidCtlSeekStepUp");oldSeek->setAttribute("code",K::pageUpKey);oldSeek->setAttribute("mods",alt);
    auto* oldNav=legacy.createNewChildElement("KEY");oldNav->setAttribute("id","sidCtlPrevFile");oldNav->setAttribute("code",K::upKey);oldNav->setAttribute("mods",ctrl);
    check(legacyFile.replaceWithText(legacy.toString()));const auto migrated=Settings::load(legacyFile);
    check(migrated.get("sidCtlPrevFile")==disabledChord);
    check(migrated.assigned({K::upKey,ctrl},sidGridScope)==indexOf("sidCtlVolumeUp"));
    check(migrated.get("sidCtlSeekStepUp")==disabledChord);
    check(migrated.get("sidCtlSeekLargeUp")==disabledChord);
    check(migrated.get("sidCtlVarispeedUp")==disabledChord);
    check(migrated.get("sidCtlVarispeedDown")==disabledChord);
    check(migrated.get("sidCtlMap")==disabledChord);check(migrated.get("sidCtlScanUp")==disabledChord);check(migrated.get("sidCtlScanDown")==disabledChord);
    check(migrated.get("sidCtlOpen")==Chord{'J',alt});legacyFile.deleteFile();
    check (settings.assigned ({'P', alt}) == indexOf ("sidPlayer"));
    check (settings.assigned ({'O', ctrl}) == indexOf ("browserAlias"));
    check (settings.assigned ({'O', ctrl},true) == indexOf ("sidCtlOpen"));
    check (settings.assigned ({'L', alt},true) == indexOf ("sidCtlToggle"));
    check (settings.change(indexOf("sidCtlOpen"),settings.get("sidCtlList")).isNotEmpty());
    check (settings.change(indexOf("sidCtlOpen"),{'B',alt}).isEmpty());
    check (settings.assigned ({'B',alt},true)==indexOf("sidCtlOpen"));
    check (settings.assigned ({'B',alt})==indexOf("browser"));
#else
    check (definitions.size() == 217);
    check (indexOf ("sidPlayer") < 0);
    check (settings.assigned ({'P', alt}) < 0);
#endif
    // Separate editor groups and navigation bindings, including conflicts with both tracker contexts.
    std::array<int,3> counts{};
    for(size_t i=0;i<definitions.size();++i)if(editorGroup(i)>=0)++counts[size_t(editorGroup(i))];
#if defined(BISCOT_NATIVE_SID_PLAYER)
    // Retired commands remain hidden; all active tracker actions have rows.
    // TEST32.76 added one visible SID Player action: Save Multi Playlist.
#if defined(BISCOT_PORTABLE_PLAYER)
    check(counts[0]==44&&counts[1]==175&&counts[2]==168);
#else
    check(counts[0]==44&&counts[1]==175&&counts[2]==167);
#endif
    for(int scope:{sidGridScope,sidPlayerAreaScope}){
        check(settings.assigned({'A',shift},scope)==indexOf("sidCtlSplitSlice"));
        check(settings.assigned({K::leftKey,ctrl|alt|shift},scope)==indexOf("sidCtlSliceSelectPrev"));
        check(settings.assigned({K::rightKey,ctrl|alt|shift},scope)==indexOf("sidCtlSliceSelectNext"));
        check(settings.assigned({'H',ctrl},scope)==indexOf("sidCtlSliceMerge"));
        check(settings.assigned({'I',ctrl|alt},scope)==indexOf("sidCtlSliceInfo"));
        check(settings.assigned({',',ctrl},scope)==indexOf("sidCtlJumpSliceStart"));
        check(settings.assigned({'.',ctrl},scope)==indexOf("sidCtlJumpSliceEnd"));
        check(settings.assigned({K::backspaceKey,ctrl|alt},scope)==indexOf("sidCtlDeleteSlice"));
        check(settings.assigned({K::backspaceKey,ctrl|alt|shift},scope)==indexOf("sidCtlDeleteSliceContent"));
        check(settings.assigned({'C',ctrl},scope)==indexOf("sidCtlSliceCopy"));
        check(settings.assigned({'X',ctrl},scope)==indexOf("sidCtlSliceCut"));
        check(settings.assigned({'V',ctrl},scope)==indexOf("sidCtlSlicePaste"));
    }
    for(int scope:{sidGridScope,sidPlayerAreaScope,sidListScope}){
        check(settings.assigned({'C',ctrl|shift},scope)==indexOf("sidCtlSliceSettingsCopy"));
        check(settings.assigned({'V',ctrl|shift},scope)==indexOf("sidCtlSliceSettingsPaste"));
    }
    for(const auto chord:{Chord{'C',ctrl},Chord{'V',ctrl},Chord{'X',ctrl},Chord{'C',ctrl|shift},Chord{'V',ctrl|shift}}){
        const int ascii=chord.code-'A'+1;
        check(fromKey(K(ascii,juce::ModifierKeys(chord.mods),ascii))==chord);
        check(fromKey(K(0,juce::ModifierKeys(chord.mods),ascii))==chord);
        check(fromKey(K(chord.code,juce::ModifierKeys(chord.mods),ascii))==chord);
        check(fromKey(K(ascii,juce::ModifierKeys(ctrl|alt|shift),ascii)).code==ascii);
    }
    {
        juce::XmlElement old("SHORTCUTS");old.setAttribute("sidMarkerKeys",1);old.setAttribute("sidWorkspaceKeys",1);
        auto* k=old.createNewChildElement("KEY");k->setAttribute("id","sidCtlPlay");k->setAttribute("code",K::spaceKey);k->setAttribute("mods",0);
        const auto f=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("biscot-slice-settings-migration",".xml");
        check(f.replaceWithText(old.toString()));const auto migrated=Settings::load(f);
        check(migrated.get("sidCtlSplitSlice")==Chord{'A',shift});
        check(migrated.get("sidCtlSliceSettingsCopy")==Chord{'C',ctrl|shift});
        check(migrated.get("sidCtlSliceSettingsPaste")==Chord{'V',ctrl|shift});f.deleteFile();
    }
    check(settings.get("sidCtlPlaylistSaveAs")==Chord{'S',ctrl|shift});
    check(settings.get("sidCtlPlaylistSetOpen")==Chord{'O',ctrl|alt});
    for(int scope:{sidGridScope,sidPlayerAreaScope,sidListScope}){
        check(settings.assigned({'O',ctrl|alt},scope)==indexOf("sidCtlPlaylistSetOpen"));
        check(settings.assigned({K::spaceKey,ctrl|alt},scope)==indexOf("sidCtlRewind"));
        check(settings.assigned({K::backspaceKey,ctrl},scope)!=indexOf("sidCtlRewind"));
    }
    {
        juce::XmlElement old("SHORTCUTS");auto* k=old.createNewChildElement("KEY");k->setAttribute("id","sidCtlRewind");k->setAttribute("code",K::backspaceKey);k->setAttribute("mods",ctrl);
        const auto f=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("biscot-rewind-migration",".xml");
        check(f.replaceWithText(old.toString()));const auto migrated=Settings::load(f);check(migrated.get("sidCtlRewind")==Chord{K::spaceKey,ctrl|alt});check(migrated.get("sidCtlPlaylistSetOpen")==Chord{'O',ctrl|alt});f.deleteFile();
    }
    check(settings.get("sidCtlLock")==Chord{'L',ctrl|alt});
    check(settings.get("sidCtlPlaylistSetSaveCurrent")==Chord{'S',ctrl|alt});
    for(int scope:{sidGridScope,sidListScope,sidPlayerAreaScope})check(settings.assigned({'S',ctrl|alt},scope)==indexOf("sidCtlPlaylistSetSaveCurrent"));
    check(settings.get("sidCtlPlaylistSetSave")==Chord{'S',ctrl|alt|shift});
    check(settings.assigned({'S',ctrl|alt|shift},sidGridScope)==indexOf("sidCtlPlaylistSetSave"));
    check(settings.assigned({'S',ctrl|alt|shift},sidListScope)==indexOf("sidCtlPlaylistSetSave"));
    check(settings.assigned({'C',ctrl},sidListScope)==indexOf("sidCtlSliceCopy"));
    check(settings.assigned({K::upKey,alt},sidListScope)==indexOf("sidCtlListMoveUp"));
    check(settings.assigned({K::downKey,alt},sidListScope)==indexOf("sidCtlListMoveDown"));
    check(settings.assigned({K::upKey,alt},sidGridScope)!=indexOf("sidCtlListMoveUp"));
    check(settings.assigned({K::upKey,alt},sidFxScope)==indexOf("sidCtlFxValueUp"));
    check(settings.assigned({'V',ctrl},sidListScope)==indexOf("sidCtlSlicePaste"));
    check(settings.assigned({'C',ctrl},sidFxScope)==indexOf("sidCtlFxCopy"));
    check(settings.assigned({'V',ctrl},sidFxScope)==indexOf("sidCtlFxPaste"));
    for(int scope:{sidFxScope,sidListScope,sidGridScope,sidPlayerAreaScope}){
        check(settings.assigned({'B',ctrl},scope)==indexOf("sidCtlFxBypass"));
        check(settings.assigned({'D',ctrl},scope)==indexOf("sidCtlFxDelta"));
        check(settings.assigned({'D',ctrl|shift},scope)==indexOf("sidCtlFxClearDelta"));
    }
    check(settings.get("sidCtlLengthMode")==disabledChord);
    check(settings.assigned({'S',ctrl|shift},sidGridScope)==indexOf("sidCtlPlaylistSaveAs"));
    check(settings.assigned({'S',ctrl|shift},sidPlayerAreaScope)==indexOf("sidCtlPlaylistSaveAs"));
    check(settings.get("sidCtlPauseRow")==Chord{'P',ctrl});
    check(settings.assigned({'P',ctrl},sidPlayerAreaScope)==indexOf("sidCtlPauseRow"));
    check(settings.assigned({'P',ctrl},sidGridScope)==indexOf("sidCtlPauseRow"));
    check(settings.assigned({'P',alt},synthScope)==indexOf("sidPlayer"));
    check(settings.get("sidCtlPage1")==Chord{K::F1Key,0});
    check(settings.get("sidCtlPage8")==disabledChord);
    check(settings.get("sidCtlVoicePrevious")==Chord{'H',alt|shift});
    check(settings.get("sidCtlChipNext")==Chord{'H',ctrl|alt});
    check(settings.get("sidCtlChipPrevious")==Chord{'H',ctrl|alt|shift});
    check(settings.get("sidCtlSongLoop")==Chord{'R',0});
    check(settings.get("sidCtlPlaylistLoop")==Chord{'R',ctrl});
    check(settings.get("sidCtlScrubZoomIn")==Chord{'+',0});
    check(settings.get("sidCtlScrubZoomOut")==Chord{'-',0});
    for(int scope:{sidGridScope,sidPlayerAreaScope,sidListScope}){
      check(settings.assigned({'R',0},scope)==indexOf("sidCtlSongLoop"));
      check(settings.assigned({'R',ctrl},scope)==indexOf("sidCtlPlaylistLoop"));
      check(settings.assigned({'+',0},scope)==indexOf("sidCtlScrubZoomIn"));
      check(settings.assigned({'-',0},scope)==indexOf("sidCtlScrubZoomOut"));
    }
    check(settings.get("sidCtlPlaylistCloseAll")==Chord{K::F4Key,ctrl|shift});
    check(settings.assigned({'H',ctrl|alt},sidGridScope)==indexOf("sidCtlChipNext"));
    check(settings.assigned({'H',ctrl|alt|shift},sidGridScope)==indexOf("sidCtlChipPrevious"));
    for(int scope:{sidGridScope,sidPlayerAreaScope,sidListScope})check(settings.assigned({K::F4Key,ctrl|shift},scope)==indexOf("sidCtlPlaylistCloseAll"));
    check(settings.change(indexOf("sidCtlPage1"),{K::F4Key,0}).isNotEmpty());
    // F9 now belongs to Original / Compare in both player contexts.
    check(settings.change(indexOf("sidCtlPage1"),{K::F9Key,0}).isNotEmpty());
    check(settings.get("sidCtlPage1")==Chord{K::F1Key,0});
    check(settings.assigned({K::F9Key,0},sidGridScope)==indexOf("sidCtlCompare"));
    check(settings.assigned({K::F9Key,0},sidPlayerAreaScope)==indexOf("sidCtlCompare"));
    // F10 is free in the SID player; remapping must survive save/load.
    check(settings.change(indexOf("sidCtlPage1"),{K::F10Key,0}).isEmpty());
    check(settings.assigned({K::F1Key,0},sidScope)<0);
    check(settings.assigned({K::F10Key,0},sidGridScope)==indexOf("sidCtlPage1"));
    check(settings.assigned({K::F10Key,0},sidPlayerAreaScope)==indexOf("sidCtlPage1"));
#else
    check(counts[0]==42&&counts[1]==175&&counts[2]==0);
#endif
    check(settings.get("synthPageGlobal")==Chord{K::F1Key,0});
    check(settings.get("synthPageLfoCross")==Chord{K::F12Key,0});
    check(settings.change(indexOf("synthPageGlobal"),{K::F1Key,0}).isEmpty());
    check(settings.assigned({K::F1Key,0})==indexOf("synthPageGlobal"));
    check(settings.assigned({K::F1Key,0},patternScope)==indexOf("trackerPagePattern"));
    check(settings.assigned({K::F1Key,0},songScope)==indexOf("trackerPagePattern"));
    check(settings.assigned({K::F3Key,0},patternScope)==indexOf("trackerPageOrder"));
    check(settings.assigned({K::F3Key,0},songScope)==indexOf("trackerPageOrder"));
    check(settings.assigned({'P',alt},patternScope)==indexOf("trackerPagePlaybackMode"));
    check(settings.assigned({'P',alt},songScope)==indexOf("trackerPagePlaybackMode"));
    check(settings.change(indexOf("trackerPagePattern"),{'S',ctrl}).isNotEmpty());
    check(settings.change(indexOf("trackerPageSong"),{K::F1Key,0}).isNotEmpty());
    check(settings.change(indexOf("trackerPagePattern"),{K::F9Key,0}).isEmpty());
    check(settings.assigned({K::F9Key,0},songScope)==indexOf("trackerPagePattern"));
    check(settings.assigned({'S',ctrl},patternScope)==indexOf("patSave"));
    check(settings.assigned({'S',ctrl},songScope)==indexOf("songSave"));
    check(settings.assigned({'S',alt},patternScope)==indexOf("patSavePreset"));
    check(settings.assigned({'S',alt},songScope)==indexOf("songSaveAll"));
    check(settings.change(indexOf("patSave"),{'O',ctrl}).isNotEmpty());
    check(settings.change(indexOf("patSave"),{'E',alt}).isNotEmpty());
    check(settings.change(indexOf("patSave"),{'S',ctrl|shift}).isEmpty());
    check(!settings.matches("patSave",{'S',ctrl}));
    check(settings.matches("patSave",{'S',ctrl|shift}));
    check(settings.matches("songSave",{'S',ctrl}));
    check (settings.get ("save") == Chord {'S', ctrl});
    check (settings.get ("digiPage") == Chord {'D', alt});
    check (settings.assigned({'S',ctrl})==indexOf("save"));
    check (biscot::adjacentSynthSection(3,1)==5&&biscot::adjacentSynthSection(5,-1)==3);
    check (biscot::adjacentSynthSection(0,-1)==0&&biscot::adjacentSynthSection(12,1)==12);
    check (biscot::adjacentSynthSection(4,1)==4&&biscot::adjacentSynthSection(13,-1)==13);
    const auto oldPages=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("biscot-page-migration",".xml");
    juce::XmlElement oldPageKeys("SHORTCUTS");
    auto* oldSave=oldPageKeys.createNewChildElement("KEY");oldSave->setAttribute("id","save");oldSave->setAttribute("code",'S');oldSave->setAttribute("mods",alt);
    auto* oldCustom=oldPageKeys.createNewChildElement("KEY");oldCustom->setAttribute("id","grid");oldCustom->setAttribute("code",'D');oldCustom->setAttribute("mods",alt);
    check(oldPages.replaceWithText(oldPageKeys.toString()));const auto migratedPages=Settings::load(oldPages);
    check(migratedPages.get("save")==Chord{'S',ctrl});check(migratedPages.get("grid")==Chord{'D',alt});check(migratedPages.get("digiPage")==disabledChord);
    oldPages.deleteFile();
    check (settings.get ("digiLearn") == Chord {'M', alt});
    check (settings.get ("nextSection") == Chord {K::rightKey, alt | shift});
    check (settings.get ("previousSectionAlias") == Chord {K::tabKey, ctrl | shift});
    check (settings.assigned ({'K', alt}) < 0);
    check (defaultTheme == Chord {'K', ctrl | alt});
    check (settings.change (theme, settings.get (grid)).isNotEmpty());
    check (settings.change (theme, {'K', alt}).isEmpty());
    check (settings.assigned ({'K', alt}) == theme);
    check (settings.hint ("theme") == name ({'K', alt}));
    check (settings.change (theme, defaultTheme).isEmpty());
    check (settings.change (theme, {'A', 0}).isNotEmpty());
    check (settings.get (theme) == defaultTheme);
    check (settings.change (theme, {K::F4Key, ctrl}).isEmpty());
    check (settings.assigned (defaultTheme) < 0 && settings.original (defaultTheme) == theme);
    check (settings.assigned ({K::F4Key, ctrl}) == theme);
    check (settings.change (grid, defaultTheme).isEmpty());
    check (settings.change (theme, defaultTheme).isNotEmpty());
    check (fromKey (toKey (defaultTheme)) == defaultTheme);
    const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory)
        .getNonexistentChildFile ("biscot-shortcuts-test", ".xml");
    check (settings.save (file));
    const auto restored = Settings::load (file);
#if defined(BISCOT_NATIVE_SID_PLAYER)
    check (restored.get("sidCtlOpen")==Chord{'B',alt});
    check (restored.get("browser")==Chord{'B',alt});
#endif
    check(restored.get("synthPageGlobal")==Chord{K::F1Key,0});
    check(restored.get("trackerPagePattern")==Chord{K::F9Key,0});
#if defined(BISCOT_NATIVE_SID_PLAYER)
    check(restored.get("sidCtlPage1")==Chord{K::F10Key,0});
    check(restored.get("sidCtlCompare")==Chord{K::F9Key,0});
    check(restored.get("sidCtlGridInfinite")==Chord{'M',ctrl});
    check(restored.get("sidCtlPlaylistSaveAs")==Chord{'S',ctrl|shift});
    check(restored.get("sidCtlPauseRow")==Chord{'P',ctrl});
#endif
    check(restored.get("patSave")==Chord{'S',ctrl|shift});
    check(restored.get("songSave")==Chord{'S',ctrl});
    check (restored.get (theme) == Chord {K::F4Key, ctrl});
    check (restored.get (grid) == defaultTheme);
    check (restored.hint ("grid") == name (defaultTheme));
    check (restored.hint ("theme") == name ({K::F4Key, ctrl}));
    check (settings.hint ("grid") == name (defaultTheme));
    const auto value = indexOf ("tracker");
    check (settings.change (value, {'J', alt}).isEmpty());
    check (settings.hint ("tracker") == name ({'J', alt}));
    check (settings.change (value, disabledChord).isEmpty());
    check (settings.hint ("tracker").isEmpty());
    check (settings.change (theme, disabledChord).isEmpty());
    check (settings.change (grid, disabledChord).isEmpty());
    check (settings.assigned (disabledChord) < 0);
    check (settings.assigned (defaultTheme) < 0);
    check (name (disabledChord) == "Disabled");
    check (settings.save (file));
    const auto disabledRestored = Settings::load (file);
    check (disabledRestored.get (theme) == disabledChord);
    check (disabledRestored.get (grid) == disabledChord);
    check (disabledRestored.hint ("grid").isEmpty());
    check (disabledRestored.hint ("tracker").isEmpty());
    check (settings.change (grid, defaultTheme).isEmpty());
    check (settings.change (theme, defaultTheme).isNotEmpty());
    check (settings.change (grid, disabledChord).isEmpty());
    check (settings.change (theme, defaultTheme).isEmpty());
    file.deleteFile();
    settings.reset();
    check (settings.get (theme) == defaultTheme);
    std::cout << "Shortcut settings failures: " << errors << "\n";
    return errors != 0;
}

int main() { juce::ScopedJuceInitialiser_GUI gui; return testShortcutSettings(); }
