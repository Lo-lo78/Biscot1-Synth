// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "EditorKeyboardBoundary.h"
#include "ScreenReaderAnnouncer.h"
#include <functional>
#include <algorithm>
#include <vector>
namespace biscot {
// An embedded modal list, using the existing editor peer (also in VST3).
// No per-chip shortcuts and no hard-coded row count.
class SidChipSelector final : public juce::Component, private juce::ListBoxModel, private juce::ComponentListener {
 struct ChipList final:juce::ListBox {
  SidChipSelector& owner;
  explicit ChipList(SidChipSelector& o):juce::ListBox("SID selector"),owner(o){}
  bool keyPressed(const juce::KeyPress& k)override{
   using K=juce::KeyPress;const auto code=k.getKeyCode();
   if(k.getModifiers().getRawFlags()==0){
    if(code==K::returnKey){owner.accept();return true;}
    if(code==K::escapeKey){owner.exitModalState(0);return true;}
    if(code==K::upKey||code==K::downKey||code==K::homeKey||code==K::endKey||code==K::pageUpKey||code==K::pageDownKey){
     const int old=getSelectedRow(),next=code==K::homeKey?0:code==K::endKey?owner.count-1:std::clamp(old+(code==K::upKey?-1:code==K::downKey?1:code==K::pageUpKey?-5:5),0,owner.count-1);
     if(next!=old)selectRow(next);return true;
    }
   }
   return owner.keyPressed(k);
  }
 } list{*this};
 juce::Label heading;
 juce::TextButton cancel{"Cancel"};
 juce::Component::SafePointer<juce::Component> host;
 int count;
 std::vector<juce::String> choices;juce::String selectorTitle="SID selector";bool blockTab=false;
 int getNumRows()override{return count;}
 juce::String getNameForRow(int row)override{return choices.empty()?"SID "+juce::String(row+1)+" of "+juce::String(count):choices[size_t(row)];}
 void paintListBoxItem(int row,juce::Graphics& g,int w,int h,bool selected)override{if(selected)g.fillAll(juce::Colour(0xff365d82));g.setColour(juce::Colours::white);g.drawFittedText(getNameForRow(row),4,0,w-8,h,juce::Justification::centredLeft,1);}
 void selectedRowsChanged(int row)override{if(row>=0&&row<count){const auto text=getNameForRow(row);list.setTitle(text);if(list.hasKeyboardFocus(true))announceToActiveScreenReader(list,text);}}
 void listBoxItemDoubleClicked(int row,const juce::MouseEvent&)override{if(row>=0&&row<count){list.selectRow(row);accept();}}
 void accept(){if(list.getSelectedRow()>=0)exitModalState(list.getSelectedRow()+1);}
 void componentBeingDeleted(juce::Component&)override{exitModalState(0);}
 void componentMovedOrResized(juce::Component& c,bool,bool resized)override{if(resized)setBounds(c.getLocalBounds());}
 SidChipSelector(juce::Component& parent,int n,int current,std::vector<juce::String> labels={},juce::String title="SID selector",bool lockedTab=false):host(&parent),count(n),choices(std::move(labels)),selectorTitle(std::move(title)),blockTab(lockedTab){
  setName(selectorTitle);setTitle(selectorTitle);list.setName(selectorTitle);setFocusContainerType(juce::Component::FocusContainerType::keyboardFocusContainer);
  heading.setText(choices.empty()?juce::String("Select SID"):selectorTitle,juce::dontSendNotification);heading.setAccessible(false);
  addAndMakeVisible(heading);addAndMakeVisible(list);addAndMakeVisible(cancel);
  list.setModel(this);list.setRowHeight(26);list.setMultipleSelectionEnabled(false);list.setWantsKeyboardFocus(true);list.setExplicitFocusOrder(1);cancel.setExplicitFocusOrder(2);cancel.onClick=[this]{exitModalState(0);};list.selectRow(std::clamp(current,0,n-1));parent.addComponentListener(this);
 }
public:
 ~SidChipSelector()override{if(host)host->removeComponentListener(this);list.setModel(nullptr);}
 void paint(juce::Graphics& g)override{g.fillAll(juce::Colour(0xff222b38));}
 void resized()override{auto a=getLocalBounds().reduced(18);heading.setBounds(a.removeFromTop(34));cancel.setBounds(a.removeFromBottom(34).removeFromRight(110));a.removeFromBottom(8);list.setBounds(a);}
 bool keyPressed(const juce::KeyPress& k)override{
  if(isPlainEscape(k)){exitModalState(0);return true;}
  if(k.getKeyCode()==juce::KeyPress::tabKey&&!k.getModifiers().isCtrlDown()&&!k.getModifiers().isAltDown()){if(blockTab){list.grabKeyboardFocus();return true;}if(cancel.hasKeyboardFocus(true))list.grabKeyboardFocus();else cancel.grabKeyboardFocus();return true;}
  return true;
 }
 bool dispatchKey(const juce::KeyPress& k){if(cancel.hasKeyboardFocus(true)){if(k.getModifiers().getRawFlags()==0&&(k.getKeyCode()==juce::KeyPress::returnKey||k.getKeyCode()==juce::KeyPress::spaceKey)){exitModalState(0);return true;}return keyPressed(k);}return list.keyPressed(k);}
 static SidChipSelector* openChoices(juce::Component& parent,std::vector<juce::String> labels,juce::String title,int selected,std::function<void(int)> completed){
  if(labels.empty())return nullptr;const int n=int(labels.size());
  auto* dialog=new SidChipSelector(parent,n,selected,std::move(labels),std::move(title),true);parent.addAndMakeVisible(dialog);dialog->setBounds(parent.getLocalBounds());dialog->toFront(false);
  dialog->enterModalState(true,juce::ModalCallbackFunction::create([completed=std::move(completed)](int result){completed(result-1);}),true);dialog->list.grabKeyboardFocus();
  juce::MessageManager::callAsync([safe=juce::Component::SafePointer<SidChipSelector>(dialog)]{if(safe&&safe->isCurrentlyModal()&&safe->list.hasKeyboardFocus(true))announceToActiveScreenReader(safe->list,safe->selectorTitle+". "+safe->getNameForRow(safe->list.getSelectedRow()),true);});return dialog;
 }
 static SidChipSelector* open(juce::Component& parent,int count,int selected,std::function<void(int)> completed){
  if(count<1)return nullptr;
  auto* dialog=new SidChipSelector(parent,count,selected);parent.addAndMakeVisible(dialog);dialog->setBounds(parent.getLocalBounds());dialog->toFront(false);
  dialog->enterModalState(true,juce::ModalCallbackFunction::create([completed=std::move(completed)](int result){completed(result-1);}),true);
  dialog->list.grabKeyboardFocus();
  juce::Timer::callAfterDelay(150,[safe=juce::Component::SafePointer<SidChipSelector>(dialog)]{if(safe&&safe->isCurrentlyModal()&&safe->list.hasKeyboardFocus(true))announceToActiveScreenReader(safe->list,"SID selector. "+safe->getNameForRow(safe->list.getSelectedRow()),true);});
  return dialog;
 }
};
}
