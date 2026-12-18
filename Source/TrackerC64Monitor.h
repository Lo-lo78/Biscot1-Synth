// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "PluginProcessor.h"
#include "ScreenReaderAnnouncer.h"
#include "ShortcutPreferences.h"
namespace biscot {
class TrackerC64Monitor final:public juce::ComboBox {
 BiscotProcessor& processor;juce::Component::SafePointer<juce::Component> previous;unsigned field=0;juce::uint32 lastPoll=0;
 void refresh(){clear(juce::dontSendNotification);for(unsigned i=0;i<12;++i)addItem(processor.nativeTrackerMonitor(i,i==0),int(i+1));setSelectedId(int(field+1),juce::dontSendNotification);}
public:
 std::function<void(int)> onSection;
 const shortcuts::Settings** configuredSettings=nullptr; int shortcutScope=shortcuts::songScope;
 explicit TrackerC64Monitor(BiscotProcessor& p):processor(p){setName("Commodore 64 monitor");setEditableText(false);setWantsKeyboardFocus(true);addItem("Ctrl+T: C64 monitor",1);setSelectedId(1,juce::dontSendNotification);}
 void poll(){if(!hasKeyboardFocus(true)||(field<3||field>4))return;const auto now=juce::Time::getMillisecondCounter();if(now-lastPoll<250)return;lastPoll=now;const auto t=processor.nativeTrackerMonitor(field,false);if(t!=getText()){changeItemText(int(field+1),t);setSelectedId(int(field+1),juce::dontSendNotification);}}
 void enter(){if(!hasKeyboardFocus(true))previous=juce::Component::getCurrentlyFocusedComponent();refresh();grabKeyboardFocus();announceToActiveScreenReader(*this,getText());}
 bool keyPressed(const juce::KeyPress& raw)override{if(shortcuts::isHostUndoKey(raw))return false;const shortcuts::Settings defaults;const auto mapped=shortcuts::trackerActionKey(configuredSettings&&*configuredSettings?**configuredSettings:defaults,raw,shortcutScope,false);if(!mapped)return true;const auto& k=*mapped;if(shortcuts::isHostUndoKey(k))return false;const int c=k.getKeyCode();const auto m=k.getModifiers();if(c>='1'&&c<='3'&&!m.isCtrlDown()&&!m.isAltDown()&&!m.isShiftDown()){if(onSection)onSection(c-'1');return true;}if(c==juce::KeyPress::escapeKey){if(previous!=nullptr)previous->grabKeyboardFocus();return true;}if(c==juce::KeyPress::leftKey||c==juce::KeyPress::rightKey){const auto next=unsigned(std::clamp(int(field)+(c==juce::KeyPress::rightKey?1:-1),0,11));if(next!=field){field=next;refresh();announceToActiveScreenReader(*this,getText());}return true;}if((k.getModifiers().isCtrlDown()||k.getModifiers().isAltDown())&&(c=='T'||c=='t')){enter();return true;}return true;}
};
}
