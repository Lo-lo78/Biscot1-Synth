#include "../Source/ShortcutPreferences.h"
#include <iostream>
static int testShortcutSettings()
{
    using namespace biscot::shortcuts;
    Settings settings;
    int errors = 0;
    const auto check = [&] (bool ok) { if (! ok) ++errors; };
    const auto theme = indexOf ("theme");
    const auto grid = indexOf ("grid");
    const auto defaultTheme = settings.get (theme);
#if defined(BISCOT_NATIVE_SID_PLAYER)
    check (definitions.size() == 52);
    check (settings.get ("sidPlayer") == Chord {'P', alt});
    check (settings.get ("sidCtlAuto") == Chord {'A', ctrl|shift});
    check (settings.get ("sidCtlFaster") == Chord {K::pageUpKey, ctrl});
    check (settings.get ("sidCtlInfo") == Chord {'I', alt});
    check (settings.get ("sidCtlExport") == Chord {'W', alt});
    check (settings.get ("sidCtlSlower") == Chord {K::pageDownKey, ctrl});
    check (settings.assigned ({'P', alt}) == indexOf ("sidPlayer"));
    check (settings.assigned ({'O', ctrl}) == indexOf ("browserAlias"));
    check (settings.assigned ({'O', ctrl},true) == indexOf ("sidCtlOpen"));
    check (settings.assigned ({'L', alt},true) == indexOf ("sidCtlToggle"));
    check (settings.change(indexOf("sidCtlOpen"),settings.get("sidCtlList")).isNotEmpty());
    check (settings.change(indexOf("sidCtlOpen"),{'B',alt}).isEmpty());
    check (settings.assigned ({'B',alt},true)==indexOf("sidCtlOpen"));
    check (settings.assigned ({'B',alt})==indexOf("browser"));
#else
    check (definitions.size() == 27);
    check (indexOf ("sidPlayer") < 0);
    check (settings.assigned ({'P', alt}) < 0);
#endif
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
    check (settings.change (theme, {K::F4Key, 0}).isEmpty());
    check (settings.assigned (defaultTheme) < 0 && settings.original (defaultTheme) == theme);
    check (settings.assigned ({K::F4Key, 0}) == theme);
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
    check (restored.get (theme) == Chord {K::F4Key, 0});
    check (restored.get (grid) == defaultTheme);
    check (restored.hint ("grid") == name (defaultTheme));
    check (restored.hint ("theme") == name ({K::F4Key, 0}));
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
