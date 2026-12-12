// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "EditorKeyboardBoundary.h"
#include "ScreenReaderAnnouncer.h"
#include <functional>

namespace biscot {
// Modeless work, modal interaction: never close this dialog while a worker is
// still downloading/extracting. Escape requests cancellation, not navigation.
class PlayerOperationDialog final : public KeyboardAlertWindow {
 double fraction=-1.;
 std::function<void()> cancelAction;
 bool cancelling=false;
 juce::TextButton* cancelButton=nullptr;
public:
 PlayerOperationDialog(const juce::String& title,const juce::String& message,juce::Component* owner,std::function<void()> cancel)
  :KeyboardAlertWindow(title,message,juce::MessageBoxIconType::NoIcon,owner),cancelAction(std::move(cancel)){
  addProgressBarComponent(fraction);
  addButton("Cancel",0);
  for(int i=0;i<getNumChildComponents();++i)if(auto* b=dynamic_cast<juce::TextButton*>(getChildComponent(i));b&&b->getButtonText()=="Cancel"){
   cancelButton=b;b->onClick=[this]{requestCancel();};break;
  }
 }
 void requestCancel(){if(cancelling)return;cancelling=true;if(cancelButton)cancelButton->setEnabled(false);setMessage("Cancelling. Please wait for cleanup.");fraction=-1.;announceToActiveScreenReader(*this,"Cancelling");if(cancelAction)cancelAction();}
 void updateProgress(int percent,const juce::String& message,bool speak){if(cancelling)return;fraction=percent>=0&&percent<=100?double(percent)/100.:-1.;setMessage(message);if(speak)announceToActiveScreenReader(*this,message);}
 bool keyPressed(const juce::KeyPress& key)override{if(isPlainEscape(key)){requestCancel();return true;}return KeyboardAlertWindow::keyPressed(key);}
 void userTriedToCloseWindow()override{requestCancel();}
};
}
