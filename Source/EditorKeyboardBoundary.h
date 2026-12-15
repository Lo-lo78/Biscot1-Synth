// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "ShortcutPreferences.h"

namespace biscot {
// This is the last JUCE component in our key dispatch chain, not a global
// keyboard hook. Children keep their shortcuts, text entry and clipboard keys.
inline bool isPlainEscape(const juce::KeyPress& key) {
 const auto modifiers=key.getModifiers();
 return key.getKeyCode()==juce::KeyPress::escapeKey &&
        !modifiers.isShiftDown() && !modifiers.isCtrlDown() &&
        !modifiers.isAltDown() && !modifiers.isCommandDown();
}
inline void handleUnhandledTab(juce::Component& boundary,const juce::KeyPress& key) {
 const auto modifiers=key.getModifiers();
 if(key.getKeyCode()!=juce::KeyPress::tabKey || modifiers.isCtrlDown() ||
    modifiers.isAltDown() || modifiers.isCommandDown())return;
 // JUCE's peer would normally do this after an unhandled Tab. Since we
 // consume that key ourselves, preserve native traversal within this editor.
 if(auto* focused=juce::Component::getCurrentlyFocusedComponent();
    focused && boundary.isParentOf(focused))
  focused->moveKeyboardFocusToSibling(!modifiers.isShiftDown());
}
inline bool finishEditorKey(juce::Component& boundary,const juce::KeyPress& key,bool handled) {
 if(handled)return true;
 // Escape is the intentional exit to the host when no internal page or
 // dialog has consumed it. DAW Undo/Redo are also reserved.
 if(isPlainEscape(key))return false;
 if(shortcuts::isHostUndoKey(key))return false;
 handleUnhandledTab(boundary,key);
 return true;
}

// AlertWindows are separate JUCE peers: the main editor cannot catch their
// unhandled keys. Every Biscot modal has result 0 for Cancel. Text fields
// handle Escape themselves (rather than relying on a host-forwarded shortcut).
class KeyboardAlertWindow : public juce::AlertWindow, private juce::KeyListener {
 int fieldOrder=0;
 bool keyPressed(const juce::KeyPress& key,juce::Component*) override {
  if(isPlainEscape(key)&&isCurrentlyModal()){exitModalState(0);return true;}return false;
 }
public:
 void interceptEscapeFromChildren(){for(int i=0;i<getNumChildComponents();++i)getChildComponent(i)->addKeyListener(this);}
 ~KeyboardAlertWindow() override{for(int i=0;i<getNumChildComponents();++i)getChildComponent(i)->removeKeyListener(this);}
 using juce::AlertWindow::AlertWindow;
 void addTextEditor(const juce::String& name,const juce::String& initial,
                    const juce::String& label={},bool password=false) {
  juce::AlertWindow::addTextEditor(name,initial,label,password);
  if(auto* field=getTextEditor(name)) {
   field->setExplicitFocusOrder(++fieldOrder);
   if(label.isNotEmpty()){field->setTitle(label);field->setDescription({});}
   field->setTabKeyUsedAsCharacter(false);
   auto safe=juce::Component::SafePointer<KeyboardAlertWindow>(this);
   field->setEscapeAndReturnKeysConsumed(true);
   field->onEscapeKey=[safe]{if(safe&&safe->isCurrentlyModal())safe->exitModalState(0);};
   // All text-entry dialogs use 1 for OK/Save. Keep their default Enter
   // behavior when consuming Escape/Return at the text control itself.
   field->onReturnKey=[safe]{if(safe&&safe->isCurrentlyModal())safe->exitModalState(1);};
  }
 }
 void addComboBox(const juce::String& name,const juce::StringArray& items,const juce::String& label={}) {
  juce::AlertWindow::addComboBox(name,items,label);if(auto* box=getComboBoxComponent(name)){box->setExplicitFocusOrder(++fieldOrder);if(label.isNotEmpty()){box->setTitle(label);box->setDescription({});}}
 }
 void addButton(const juce::String& name,int result,const juce::KeyPress& first={},const juce::KeyPress& second={}) {
  juce::AlertWindow::addButton(name,result,first,second);
  for(int i=0;i<getNumChildComponents();++i)if(auto* b=dynamic_cast<juce::TextButton*>(getChildComponent(i));b&&b->getButtonText()==name)b->setExplicitFocusOrder(++fieldOrder);
 }
 bool keyPressed(const juce::KeyPress& key) override {
  if(isPlainEscape(key)){exitModalState(0);return true;}
  if(key.getKeyCode()==juce::KeyPress::tabKey&&!key.getModifiers().isCtrlDown()&&!key.getModifiers().isAltDown()&&!key.getModifiers().isCommandDown()){handleUnhandledTab(*this,key);return true;}
  if(juce::AlertWindow::keyPressed(key))return true;
  handleUnhandledTab(*this,key);
  return true;
 }
 bool keyStateChanged(bool) override {return hasKeyboardFocus(true);}
};
}
