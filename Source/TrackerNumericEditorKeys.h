// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "TrackerManualNumeric.h"
#include "ScreenReaderAnnouncer.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <vector>

namespace biscot{
// The text buffer is the only thing modified by these keys. Enter and Escape
// remain in the panel's existing transaction/undo/focus paths.
inline NumericKey trackerNumericNavigation(const juce::KeyPress& key){
 using K=juce::KeyPress;const auto m=key.getModifiers();if(m.isCtrlDown()||m.isAltDown()||m.isShiftDown()||m.isCommandDown())return NumericKey::none;
 const auto code=key.getKeyCode();
 return code==K::homeKey?NumericKey::minimum:code==K::endKey?NumericKey::maximum:
  code==K::upKey?NumericKey::up:code==K::downKey?NumericKey::down:
  code==K::pageUpKey?NumericKey::pageUp:code==K::pageDownKey?NumericKey::pageDown:NumericKey::none;
}
inline bool handleTrackerNumericKeys(juce::TextEditor& editor,const juce::KeyPress& key,
                                    double fallback,double lo,double hi,double step,int jump=1,
                                    const std::vector<double>& choices={},int firstAfterSentinel=-1){
 const auto action=trackerNumericNavigation(key);
 if(action==NumericKey::none)return false;
 double value=fallback;parseTrackerManualNumeric(editor.getText().toStdString(),value);
 const double next=!choices.empty()?trackerNumericChoice(value,choices,jump,action):
  firstAfterSentinel>=0?trackerNumericSentinelRange(value,int(lo),int(hi),firstAfterSentinel,jump,action):
  trackerNumericAdjust(value,lo,hi,step,jump,action);
 // Round off binary floating point tails without hiding sub-semitone values.
 auto message=juce::String(next,8).trimCharactersAtEnd("0").trimCharactersAtEnd(".");
 if(message=="-0")message="0";
 editor.setText(message,false);editor.selectAll();
 announceToActiveScreenReader(editor,message);return true;
}
}
