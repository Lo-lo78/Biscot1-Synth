// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "EditorKeyboardBoundary.h"
#include "TrackerC64Program.h"

namespace biscot {
inline juce::String c64TempoLabel(const c64tracker::Config& c,unsigned frames){
 return juce::String(c.bpmForFrames(frames),2)+" BPM, "+juce::String(int(frames))+" video frames per step";
}
inline void fillC64TempoChoices(juce::ComboBox& box,const c64tracker::Config& c,double target){
 box.clear(juce::dontSendNotification);
 for(unsigned n=c.maxStepFrames();n>=c.minStepFrames();--n)
  box.addItem(c64TempoLabel(c,n),int(n));
 box.setSelectedId(int(c.nearestStepFrames(target)),juce::dontSendNotification);
}
inline void addC64EngineSpeedSelector(KeyboardAlertWindow& dialog,const c64tracker::Config& config,bool edit){
 dialog.addComboBox("projectMode",{"Game - Raster","Music - CIA"},"Project Mode");auto* mode=dialog.getComboBoxComponent("projectMode");mode->setSelectedId(edit?(config.usesCia()?2:1):2,juce::dontSendNotification);mode->setEnabled(!edit);
 dialog.addComboBox("engineSpeed",{"1x","2x","3x","4x"},"Engine Speed");
 auto* speed=dialog.getComboBoxComponent("engineSpeed");
 speed->setEditableText(false);speed->setSelectedId(int(config.engineMultiplier()),juce::dontSendNotification);speed->setEnabled(!edit&&mode->getSelectedId()==2);mode->onChange=[mode,speed,edit]{if(mode->getSelectedId()==1)speed->setSelectedId(1,juce::dontSendNotification);speed->setEnabled(!edit&&mode->getSelectedId()==2);};
}
inline void addC64TempoSelector(KeyboardAlertWindow& dialog,const c64tracker::Config& config,bool followClock){
 dialog.addComboBox("bpm",{"BPM"},"BPM");
 auto* bpm=dialog.getComboBoxComponent("bpm");
 bpm->setEditableText(false);
 fillC64TempoChoices(*bpm,config,config.bpm);
 if(followClock){
  auto* clock=dialog.getComboBoxComponent("clock");
  clock->onChange=[clock,bpm,previous=config]() mutable {
   const auto frames=unsigned(bpm->getSelectedId());
   const double target=previous.validStepFrames(frames)?previous.bpmForFrames(frames):previous.bpm;
   previous.ntsc=clock->getSelectedItemIndex()==1;
   fillC64TempoChoices(*bpm,previous,target);
  };
 }
}
// Explicit conversion for existing projects: no clock/model/bank changes,
// and Cancel leaves the original arbitrary BPM intact.
inline void showC64TempoDialog(juce::Component& parent,const c64tracker::Config& config,std::function<void(unsigned)> done){
 auto* d=new KeyboardAlertWindow("Project BPM","Current tempo: "+juce::String(config.bpm,2)+" BPM. Select a whole number of video frames per step.",juce::MessageBoxIconType::NoIcon,&parent);
 addC64TempoSelector(*d,config,false);
 d->addButton("OK",1,juce::KeyPress(juce::KeyPress::returnKey));
 d->addButton("Cancel",0,juce::KeyPress(juce::KeyPress::escapeKey));
 d->interceptEscapeFromChildren();
 d->enterModalState(true,juce::ModalCallbackFunction::create([d,done=std::move(done)](int result){
  done(result==1?unsigned(d->getComboBoxComponent("bpm")->getSelectedId()):0u);
 }),true);
 juce::MessageManager::callAsync([safe=juce::Component::SafePointer<KeyboardAlertWindow>(d)]{if(safe&&safe->isCurrentlyModal())safe->getComboBoxComponent("bpm")->grabKeyboardFocus();});
}
// Do not reinterpret a saved composition without the author's approval.
inline void showC64GridDialog(juce::Component& parent,const c64tracker::Config& config,std::function<void(int)> done){
 auto* d=new KeyboardAlertWindow("Pattern timing","Fixed grid: every F2 cell has the same duration. A SID Table continues until finished or replaced. Legacy timing: cells follow Table duration. Changing timing changes existing arrangements; use Save As to keep the original.",juce::MessageBoxIconType::NoIcon,&parent);
 d->addComboBox("grid",{"Fixed grid","Legacy timing"},"Pattern timing");
 auto* box=d->getComboBoxComponent("grid");box->setEditableText(false);box->setSelectedId(config.fixedPatternGrid?1:2,juce::dontSendNotification);
 d->addButton("OK",1,juce::KeyPress(juce::KeyPress::returnKey));
 d->addButton("Cancel",0,juce::KeyPress(juce::KeyPress::escapeKey));
 d->interceptEscapeFromChildren();
 d->enterModalState(true,juce::ModalCallbackFunction::create([d,done=std::move(done)](int result){done(result==1?d->getComboBoxComponent("grid")->getSelectedId():0);}),true);
 juce::MessageManager::callAsync([safe=juce::Component::SafePointer<KeyboardAlertWindow>(d)]{if(safe&&safe->isCurrentlyModal())safe->getComboBoxComponent("grid")->grabKeyboardFocus();});
}

}
