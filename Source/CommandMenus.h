// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "ShortcutPreferences.h"
#include <functional>
#include <memory>
#include <vector>
namespace biscot {
class CommandMenus final : public juce::Component, private juce::MenuBarModel {
public:
 struct Item { int id; juce::String label; juce::String hint; };
 using Items=std::vector<Item>;
 juce::StringArray names;
 std::function<Items(int)> entries;
 std::function<void(int)> invoke;
 std::function<void()> dismissed;
 CommandMenus():bar(this){addAndMakeVisible(bar);bar.setWantsKeyboardFocus(false);setWantsKeyboardFocus(false);}
 ~CommandMenus() override {bar.setModel(nullptr);}
 void resized() override {bar.setBounds(getLocalBounds());}
 void open(bool fileOnly){
  juce::PopupMenu popup;
  if(fileOnly)popup=getMenuForIndex(0,{});
  else for(int i=0;i<names.size();++i)popup.addSubMenu(names[i],getMenuForIndex(i,names[i]));
  juce::Component::SafePointer<CommandMenus> safe(this);
  popup.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&bar),[safe](int id){if(!safe)return;if(id>0)safe->menuItemSelected(id,0);else juce::Timer::callAfterDelay(80,[safe]{if(safe&&safe->dismissed)safe->dismissed();});});
 }
 static Item command(int row,const shortcuts::Settings& settings){
  auto name=juce::String(shortcuts::definitions[size_t(row)].name);const auto colon=name.indexOfChar(':');if(colon>=0)name=name.substring(colon+1).trim();
  return {row+1,name,settings.hint(shortcuts::definitions[size_t(row)].id)};
 }
private:
 juce::MenuBarComponent bar;
 juce::StringArray getMenuBarNames() override {return names;}
 juce::PopupMenu getMenuForIndex(int index,const juce::String&) override {
  juce::PopupMenu menu;if(entries)for(auto item:entries(index)){juce::PopupMenu::Item entry(item.label+(item.hint.isNotEmpty()?" ("+item.hint+")":juce::String()));entry.itemID=item.id;menu.addItem(std::move(entry));}return menu;
 }
 void menuItemSelected(int id,int) override {
  // Native menu closes before changing the underlying workspace.
  juce::Component::SafePointer<CommandMenus> safe(this);
  juce::MessageManager::callAsync([safe,id]{if(safe&&safe->invoke)safe->invoke(id);});
 }
};
// A menu import is explicit; validate the entire file before replacing live bindings.
inline void shortcutFileDialog(juce::Component& owner,const shortcuts::Settings& current,bool save,std::function<bool(const shortcuts::Settings&)> apply){
 auto chooser=std::make_shared<juce::FileChooser>(save?"Save Shortcuts":"Load Shortcuts",shortcuts::Settings::file(),"*.xml",true);
 juce::Component::SafePointer<juce::Component> safe(&owner);
 const auto flags=juce::FileBrowserComponent::canSelectFiles|(save?(juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::warnAboutOverwriting):juce::FileBrowserComponent::openMode);
 chooser->launchAsync(flags,[safe,chooser,save,current,apply=std::move(apply)](const juce::FileChooser& f){
  if(!safe||f.getResult()==juce::File())return;
  bool ok=false;if(save){auto dest=f.getResult().withFileExtension("xml");if(dest==f.getResult()||!dest.exists())ok=current.save(dest);}else{bool valid=false;auto next=shortcuts::Settings::load(f.getResult(),&valid);if(valid&&apply)ok=apply(next);}
  juce::AlertWindow::showMessageBoxAsync(ok?juce::MessageBoxIconType::NoIcon:juce::MessageBoxIconType::WarningIcon,"Shortcuts",ok?(save?"Shortcuts saved":"Shortcuts loaded"):"Unable to save or load shortcuts","OK",safe.getComponent());
 });
}
inline int menuHotkey(shortcuts::Chord chord,const shortcuts::Settings& settings,int scope){
 if(settings.assigned(chord,scope)>=0)return 0;
 if(chord==shortcuts::Chord{'M',shortcuts::alt|shortcuts::shift})return 2;
 return 0;
}
inline int playerMenuCategory(std::string_view id){
 if(id.starts_with("sidCtlPlaylist")||id.starts_with("sidCtlList")||id=="sidCtlLock")return 2;
 if(id.starts_with("sidCtlSlice")||id.starts_with("sidCtlCapture")||id.starts_with("sidCtlMarker")||id.starts_with("sidCtlJumpSlice")||id.starts_with("sidCtlDeleteSlice")||id=="sidCtlSplitSlice")return 4;
 if(id.starts_with("sidCtlOpen")||id=="sidCtlExport"||id=="sidCtlLengths")return 0;
 if(id.starts_with("sidCtlInfo")||id=="sidCtlTheme"||id=="sidCtlToggle"||id=="sidCtlChipSelector"||id=="sidCtlPositionInfo")return 6;
 if(id.starts_with("sidCtlFx")||id=="sidCtlPlayerFx"||id=="sidCtlCompare"||id=="sidCtlAuto"||id=="sidCtlAutoAlias"||id=="sidCtlMixRename")return 5;
 if(id=="sidCtlReset"||id=="sidCtlFade"||id=="sidCtlLengthMode")return 1;
 return 3;
}
inline int trackerMenuCategory(std::string_view id,juce::String label){
 if(id.starts_with("trackerPage"))return 5;
 if(label.containsIgnoreCase("open")||label.containsIgnoreCase("save")||label.containsIgnoreCase("export")||label.containsIgnoreCase("library"))return 0;
 if(label.containsIgnoreCase("project")||label.containsIgnoreCase("tempo")||label.containsIgnoreCase("BPM"))return 4;
 if(label.containsIgnoreCase("play")||label.containsIgnoreCase("scrub")||label.containsIgnoreCase("rewind")||label.containsIgnoreCase("transport"))return 3;
 if(label.containsIgnoreCase("about")||label.containsIgnoreCase("monitor")||label.containsIgnoreCase("theme"))return 6;
 if(label.containsIgnoreCase("copy")||label.containsIgnoreCase("paste")||label.containsIgnoreCase("cut")||label.containsIgnoreCase("undo")||label.containsIgnoreCase("redo")||label.containsIgnoreCase("delete")||label.containsIgnoreCase("clear"))return 1;
 return 2;
}
}
