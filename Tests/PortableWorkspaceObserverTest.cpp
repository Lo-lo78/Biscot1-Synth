// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../Source/PortableWorkspaceObserver.h"
#include <cstdlib>
#include <iostream>

static void require(bool condition, const char* message)
{
    if (!condition) { std::cerr << message << '\n'; std::exit(1); }
}

int main()
{
    juce::ValueTree root("Root"), playlist("SIDPlaylist"), sid("SID"), regions("SIDRegions"), region("Region");
    root.addChild(playlist, -1, nullptr);
    playlist.addChild(sid, -1, nullptr);
    sid.addChild(regions, -1, nullptr);
    regions.addChild(region, -1, nullptr);
    biscot::PortableWorkspaceObserver observer(root);
    require(!observer.pending(), "clean initial state");
    root.setProperty(juce::Identifier("transport"), 1, nullptr);
    playlist.setProperty(juce::Identifier("selected"), 1, nullptr);
    playlist.setProperty(juce::Identifier("autosave"), true, nullptr);
    sid.setProperty(juce::Identifier("resumeSeconds"), 2.0, nullptr);
    regions.setProperty(juce::Identifier("selected"), 1, nullptr);
    regions.setProperty(juce::Identifier("recallSlice"), 1, nullptr);
    regions.setProperty(juce::Identifier("recallMode"), 1, nullptr);
    regions.setProperty(juce::Identifier("recallLoop"), true, nullptr);
    region.setProperty(juce::Identifier("saved"), true, nullptr);
    require(!observer.pending(), "cursor and bookkeeping changes must be ignored");
    sid.setProperty(juce::Identifier("duration"), 100.0, nullptr);
    require(observer.pending() && observer.take() && !observer.take(), "musical edit must latch once");
    juce::ValueTree next("SID");
    playlist.addChild(next, -1, nullptr);
    require(observer.take(), "append must latch");
    playlist.moveChild(1, 0, nullptr);
    require(observer.take(), "reorder must latch");
    playlist.removeChild(next, nullptr);
    require(observer.take(), "remove must latch");
    for (int i = 0; i < 1000; ++i) sid.setProperty(juce::Identifier("duration"), i, nullptr);
    require(observer.take() && !observer.take(), "multiple edits must coalesce");
    std::cout << "OK real JUCE portable workspace observer\n";
}
