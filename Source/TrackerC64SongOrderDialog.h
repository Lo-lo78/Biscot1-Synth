// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "EditorKeyboardBoundary.h"
#include "PluginProcessor.h"
namespace biscot {
// Native C64 third level shared by both products. Text is deliberately
// editable with standard screen-reader navigation and clipboard operations.
// Every explicit entry is a reference to an F2 Pattern, not a copied bank.
inline void showC64SongOrderDialog(juce::Component& parent,BiscotProcessor& processor,
 std::function<void(const juce::String&)> done){
 if(!processor.trackerNativeConfig.fixedPatternGrid){done("Select Fixed grid in Pattern timing first");return;}
 auto order=processor.trackerNativeConfig.songOrder;
 int loop=processor.trackerNativeConfig.songOrderLoop;
 if(order.empty()){
  try{const auto plan=c64tracker::planArrangement(processor.trackerNativeSongs[0],processor.trackerEditSongs().activeSong);
   for(size_t i=0;i<plan.songs.size();++i)order.push_back({plan.songs[i],plan.repeats[i]});loop=plan.loopSection;
  }catch(const std::exception&){order={{processor.trackerEditSongs().activeSong,1}};loop=-1;}
 }
 auto* d=new KeyboardAlertWindow("F3 Song","Order: enter F2 Pattern numbers separated by commas. For repeats use 0x4, 1, 0x2. Patterns are numbered 0 to 99. Loop position is 1-based; 0 means Song End, no loop. Empty order uses the existing Next Pattern links. Alt+P toggles Pattern / Song playback.",juce::MessageBoxIconType::NoIcon,&parent);
 d->addTextEditor("order",juce::String::fromUTF8(c64tracker::songOrderText(order).c_str()),"Song order");
 d->addTextEditor("loop",juce::String(loop+1),"Loop position");
 d->addButton("Apply",1,juce::KeyPress(juce::KeyPress::returnKey));
 d->addButton("Apply and play song",2);
 d->addButton("Cancel",0,juce::KeyPress(juce::KeyPress::escapeKey));
 d->interceptEscapeFromChildren();
 d->enterModalState(true,juce::ModalCallbackFunction::create([safe=juce::Component::SafePointer<juce::Component>(&parent),&processor,d,done=std::move(done)](int result){
  if(!safe)return;
  if(!result){done(juce::String{});return;}
  std::vector<c64tracker::SongOrderEntry> next;
  if(!c64tracker::parseSongOrder(d->getTextEditorContents("order").toStdString(),next)){done("Invalid Song order. No changes made.");return;}
  auto loopText=d->getTextEditorContents("loop").trim().toStdString();unsigned loopPosition=0;
  auto parsed=std::from_chars(loopText.data(),loopText.data()+loopText.size(),loopPosition);
  if(parsed.ec!=std::errc{}||parsed.ptr!=loopText.data()+loopText.size()||loopPosition>next.size()){done("Invalid loop position. No changes made.");return;}
  try{processor.setNativeTrackerSongOrder(std::move(next),int(loopPosition)-1);
   if(result==2){const auto message=processor.startNativeTracker(false,0,0,-1,true);done(message.isEmpty()?juce::String("Song playing"):message);}
   else done("Song order updated");
  }catch(const std::exception& e){done(juce::String(e.what()));}
 }),true);
 juce::MessageManager::callAsync([safe=juce::Component::SafePointer<KeyboardAlertWindow>(d)]{if(safe&&safe->isCurrentlyModal())safe->getTextEditor("order")->grabKeyboardFocus();});
}
}
