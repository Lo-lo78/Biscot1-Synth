#pragma once
#include "PluginProcessor.h"
#include "EditorKeyboardBoundary.h"
namespace biscot {
inline void confirmTrackerReset(juce::Component& owner,BiscotProcessor& processor,const juce::String& subject,
 std::function<void()> reset,std::function<void(const juce::String&)> report){
 if(!processor.trackerNativeMode||!processor.c64ProjectHasUnsavedChanges()){reset();return;}
 auto safe=juce::Component::SafePointer<juce::Component>(&owner);
 auto* d=new KeyboardAlertWindow("Initialize "+subject,"The C64 project has unsaved changes. Save before initializing?",juce::MessageBoxIconType::WarningIcon,&owner);
 d->addButton("Save",1);d->addButton("Don't save",2);d->addButton("Cancel",0,juce::KeyPress(juce::KeyPress::escapeKey));d->interceptEscapeFromChildren();
 d->enterModalState(true,juce::ModalCallbackFunction::create([safe,&processor,reset,report](int result){
  if(!safe)return;
  if(result==2){reset();return;}
  if(result!=1){report("Initialize cancelled");return;}
  if(processor.c64SavedProjectFile!=juce::File{}){
   if(processor.saveC64TrackerProject(processor.c64SavedProjectFile))reset();else report("Project save failed. Initialize cancelled");return;
  }
  auto chooser=std::make_shared<juce::FileChooser>("Save C64 project before initializing",juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("Project.biscot-c64project"),"*.biscot-c64project");
  chooser->launchAsync(juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::canSelectFiles|juce::FileBrowserComponent::warnAboutOverwriting,[safe,&processor,reset,report,chooser](const juce::FileChooser& f){
   const auto file=f.getResult();juce::MessageManager::callAsync([safe,&processor,reset,report,chooser,file]{
    if(!safe)return;if(file==juce::File{}){report("Initialize cancelled");return;}
    if(processor.saveC64TrackerProject(file.withFileExtension(".biscot-c64project")))reset();else report("Project save failed. Initialize cancelled");
   });
  });
 }),true);
}
}
