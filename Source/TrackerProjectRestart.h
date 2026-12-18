// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "PluginProcessor.h"
#include "EditorKeyboardBoundary.h"
#include <functional>
#include <memory>

namespace biscot {
// This prompt is intentional even for an already-saved project: restarting
// closes the current C64 workspace. Neither Cancel nor a failed Save may
// discard anything; a new project starts only after a successful decision.
inline void confirmNewC64TrackerProject(juce::Component& owner, BiscotProcessor& processor,
 const juce::File& preferredDirectory, std::unique_ptr<juce::FileChooser>& activeChooser,
 std::function<void()> restart,
 std::function<void(const juce::String&)> report) {
 if(activeChooser)return;
 auto safe=juce::Component::SafePointer<juce::Component>(&owner);
 auto* dialog=new KeyboardAlertWindow("New C64 project",
  "Save the current C64 project before starting a new one?",
  juce::MessageBoxIconType::QuestionIcon,&owner);
 dialog->addButton("Save",1,juce::KeyPress(juce::KeyPress::returnKey));
 dialog->addButton("Don't save",2);
 dialog->addButton("Cancel",0,juce::KeyPress(juce::KeyPress::escapeKey));
 dialog->interceptEscapeFromChildren();
 dialog->enterModalState(true,juce::ModalCallbackFunction::create(
  [safe,&processor,preferredDirectory,&activeChooser,restart,report](int result){
   if(!safe)return;
   if(result==0){report("New project cancelled");return;}
   if(result==2){restart();return;}
   if(result!=1)return;
   const auto saved=processor.c64SavedProjectFile;
   if(saved!=juce::File{}&&saved.existsAsFile()){
    if(!processor.saveC64TrackerProject(saved))report("Project save failed. New project cancelled");
    else{report("Project saved: "+saved.getFileName());restart();}
    return;
   }
   if(preferredDirectory.createDirectory().failed()){
    report("Cannot create project folder. New project cancelled");return;
   }
   auto name=juce::File::createLegalFileName(juce::String::fromUTF8(processor.trackerNativeConfig.title.c_str()));
   if(name.isEmpty())name="Project";
   const auto suggestion=preferredDirectory.getChildFile(name+".biscot-c64project");
   activeChooser=std::make_unique<juce::FileChooser>("Save C64 project",suggestion,"*.biscot-c64project");
   activeChooser->launchAsync(juce::FileBrowserComponent::saveMode|
      juce::FileBrowserComponent::canSelectFiles|
      juce::FileBrowserComponent::warnAboutOverwriting,
    [safe,&processor,&activeChooser,restart,report](const juce::FileChooser& f){
     const auto chosen=f.getResult();
     juce::MessageManager::callAsync([safe,&processor,&activeChooser,restart,report,chosen]{
      if(!safe)return;
      activeChooser.reset();
      if(chosen==juce::File{}){report("New project cancelled");return;}
      const auto target=chosen.withFileExtension(".biscot-c64project");
      if(!processor.saveC64TrackerProject(target)){
       report("Project save failed. New project cancelled");return;
      }
      report("Project saved: "+target.getFileName());restart();
     });
    });
  }),true);
}
} // namespace biscot
