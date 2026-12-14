// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "SidPlayerFx.h"
#include "ScreenReaderAnnouncer.h"
#include "ShortcutPreferences.h"
#include "IncrementalParameterSearch.h"
#include "ParameterKeyboardTheme.h"
namespace biscot {
// Native Grid / Value / Edit, with the same column navigation as FX Params.
class SidPlayerFxPanel final: public juce::Component {
 SidPlayerFx& fx;
 template<class Base> struct KeyControl:Base {
  SidPlayerFxPanel& owner;
  template<class... Args> KeyControl(SidPlayerFxPanel& p,Args&&... args):Base(std::forward<Args>(args)...),owner(p){}
  bool keyPressed(const juce::KeyPress& key)override{return owner.handle(key,this)||Base::keyPressed(key);}
  void focusGained(juce::Component::FocusChangeType why)override{Base::focusGained(why);owner.rememberUiFocus();}
 };
 KeyControl<juce::ComboBox> grid{*this},plugins{*this},types{*this};
 KeyControl<juce::Slider> value{*this};
 KeyControl<juce::TextEditor> edit{*this,"Edit"},pluginSearch{*this,"Search VST3"};
 KeyControl<juce::TextButton> hostClose{*this,"Close plugin (Alt+C)"},find{*this,"Find installed VST3"},browse{*this,"Browse VST3"},load{*this,"Load selected VST3"},remove{*this,"Remove FX"},bypass{*this,"Bypass FX"},close{*this,"Return to SID Player"};
 juce::Label header,status;
 juce::Array<juce::File> modules;
 juce::String filteredQuery;
 juce::OwnedArray<juce::PluginDescription> descriptions;
 std::unique_ptr<juce::FileChooser> chooser;
 int& slot;int& focusMemory;bool trackFocus=false;int selected=0;std::uint64_t lastSongGeneration=0;bool updating=false;juce::Rectangle<int> drawing;
 IncrementalParameterSearch search;
 static constexpr int visibleColumns=4;
 int rows(){return fx.rows(slot);}
 std::array<juce::Component*,12> controls(){return {&grid,&value,&edit,&find,&pluginSearch,&plugins,&browse,&types,&load,&remove,&bypass,&hostClose};}
 void speak(const juce::String& text){status.setText(text,juce::dontSendNotification);if(auto* c=juce::Component::getCurrentlyFocusedComponent();c&&(c==this||isParentOf(c)))announceToActiveScreenReader(*c,text);else announceToActiveScreenReader(grid,text);}
 juce::String label(int i){auto p=fx.info(slot,i);return p.name+" "+p.text;}
 bool valid()const{return selected>=0&&selected<fx.count(slot);}
 void updateValue(){updating=true;auto p=fx.info(slot,selected);value.setValue(p.value,juce::dontSendNotification);value.setTitle(p.name+" "+p.text);value.setName(p.name+" "+p.text);edit.setText(p.text,false);edit.setTitle("Edit "+p.name);if(valid()){grid.changeItemText(selected+1,label(selected));grid.setSelectedId(selected+1,juce::dontSendNotification);}updating=false;repaint();}
 void refresh(bool announce=true){lastSongGeneration=fx.songGeneration();updating=true;const int n=fx.count(slot);selected=n?std::clamp(fx.cursor(slot),0,n-1):0;header.setText(fx.name(slot)+" | Total latency "+juce::String(fx.latency())+" samples",juce::dontSendNotification);grid.clear(juce::dontSendNotification);for(int i=0;i<n;++i)grid.addItem(label(i),i+1);if(n==0){grid.addItem("No parameters",1);grid.setSelectedId(1,juce::dontSendNotification);}grid.setSelectedId(selected+1,juce::dontSendNotification);value.setEnabled(n>0);edit.setEnabled(n>0);updating=false;updateValue();if(announce)speak(fx.name(slot)+(n?". "+label(selected):juce::String()));}
 void select(int n){if(n<0||n>=fx.count(slot)||n==selected)return;selected=n;fx.cursor(slot,n);updateValue();speak(label(n));}
 juce::String editTopology(const std::function<juce::String()>& action){return onTopologyEdit?onTopologyEdit(action):action();}
 void changeSlot(int dir,bool move){const int next=slot+dir;if(next<0||next>=SidPlayerFx::slots)return;if(move){if(!fx.occupied(slot))return;auto error=editTopology([&]{return fx.move(slot,next);});if(error.isEmpty())slot=next;refresh();if(error.isNotEmpty())speak(error);return;}slot=next;refresh();}
 void setValue(float v){if(!valid())return;auto error=fx.set(slot,selected,v);updateValue();speak(error.isEmpty()?fx.info(slot,selected).text:error);header.setText(fx.name(slot)+" | Total latency "+juce::String(fx.latency())+" samples",juce::dontSendNotification);}
 void adjust(int direction,int multiple=1){if(!valid())return;auto p=fx.info(slot,selected);const double step=p.discrete&&p.steps>1&&p.steps<1000000?1./(p.steps-1):.001*std::pow(2.,fx.step(slot));const float next=float(std::clamp(double(p.value)+direction*multiple*step,0.,1.));if(next!=p.value)setValue(next);}
 void changeStep(int dir){const int old=fx.step(slot);fx.step(slot,old+dir);if(old!=fx.step(slot))speak("Step "+juce::String(fx.step(slot)));}
 bool manual(bool announce=true){if(!valid())return false;auto error=fx.setText(slot,selected,edit.getText());if(error.isNotEmpty()){speak(error);return false;}updateValue();if(announce){grid.grabKeyboardFocus();speak(fx.info(slot,selected).text);}return true;}
 void toggleBypass(){auto error=fx.bypass(slot);refresh();if(error.isNotEmpty())speak(error);}
 void toggleDelta(){const auto message=fx.toggleDelta(slot);refresh(false);speak(message);}
 void clearDelta(){fx.clearDelta();refresh(false);speak("All Delta Solo off");}
 void removeFx(){auto error=editTopology([&]{return fx.remove(slot);});refresh();grid.grabKeyboardFocus();if(error.isNotEmpty())speak(error);}
 void module(const juce::File& path){descriptions.clear();types.clear(juce::dontSendNotification);auto names=fx.discover(path,descriptions);for(int i=0;i<names.size();++i)types.addItem(names[i],i+1);if(names.isEmpty()){speak("No compatible VST3 audio effect found");return;}types.setSelectedId(1,juce::dontSendNotification);if(names.size()==1)loadFx();else{types.grabKeyboardFocus();speak("Select an effect, then Load selected VST3");}}
 void loadFx(){const int index=types.getSelectedId()-1;if(!juce::isPositiveAndBelow(index,descriptions.size())){const int i=plugins.getSelectedId()-1;if(juce::isPositiveAndBelow(i,modules.size()))module(modules[i]);else speak("Select or browse a VST3 first");return;}const auto error=editTopology([&]{return fx.load(slot,*descriptions[index]);});refresh();grid.grabKeyboardFocus();if(error.isNotEmpty())speak(error);}
 // IDs refer to the full module array, never to the filtered row number.
 void filterModules(){
  descriptions.clear();types.clear(juce::dontSendNotification);plugins.clear(juce::dontSendNotification);
  filteredQuery=pluginSearch.getText();
  juce::StringArray words;words.addTokens(filteredQuery.trim()," \t\r\n","");words.removeEmptyStrings();
  int first=0;
  for(int i=0;i<modules.size();++i){const auto& file=modules.getReference(i);const auto path=file.getFullPathName();bool matches=true;for(const auto& word:words)if(!path.containsIgnoreCase(word)){matches=false;break;}if(!matches)continue;
   plugins.addItem(file.getFileNameWithoutExtension(),i+1);if(first==0)first=i+1;
  }
  const int count=plugins.getNumItems();plugins.setEnabled(count>0);plugins.setSelectedId(first,juce::dontSendNotification);
  plugins.setTitle("VST3 search results, "+juce::String(count)+" modules");
  status.setText(count?juce::String(count)+" matching VST3 modules":"No matching VST3 modules",juce::dontSendNotification);
 }
 void focusResults(bool loadSingle){if(filteredQuery!=pluginSearch.getText())filterModules();const int count=plugins.getNumItems();if(count==0){speak("No matching VST3 modules");return;}if(loadSingle&&count==1){descriptions.clear();loadFx();return;}plugins.grabKeyboardFocus();speak(juce::String(count)+" VST3 modules. "+plugins.getText()+". Select one and press Enter");}
 void scan(){modules.clear();plugins.clear(juce::dontSendNotification);descriptions.clear();types.clear(juce::dontSendNotification);pluginSearch.setText(juce::String(),false);
  juce::Array<juce::File> roots;
#if defined(BISCOT_PORTABLE_PLAYER)
  roots.add(portableVstFolder());roots.add(biscotDataRoot().getChildFile("VST3"));
#endif
 #if JUCE_WINDOWS
  roots.add(juce::File(juce::SystemStats::getEnvironmentVariable("CommonProgramFiles","C:\\Program Files\\Common Files")).getChildFile("VST3"));
  const auto local=juce::SystemStats::getEnvironmentVariable("LOCALAPPDATA",{});if(local.isNotEmpty())roots.add(juce::File(local).getChildFile("Programs/Common/VST3"));
 #elif JUCE_MAC
  roots.add(juce::File("/Library/Audio/Plug-Ins/VST3"));roots.add(juce::File::getSpecialLocation(juce::File::userHomeDirectory).getChildFile("Library/Audio/Plug-Ins/VST3"));
 #else
  roots.add(juce::File("/usr/lib/vst3"));roots.add(juce::File("/usr/local/lib/vst3"));roots.add(juce::File::getSpecialLocation(juce::File::userHomeDirectory).getChildFile(".vst3"));
 #endif
  for(const auto& root:roots){if(!root.isDirectory())continue;auto found=root.findChildFiles(juce::File::findFilesAndDirectories,true,"*.vst3");for(const auto& f:found){bool nested=false;for(auto parent=f.getParentDirectory();parent!=root&&parent!=parent.getParentDirectory();parent=parent.getParentDirectory())if(parent.hasFileExtension("vst3")){nested=true;break;}if(!nested&&!modules.contains(f))modules.add(f);}}
  juce::StringArray paths;for(auto& f:modules)paths.add(f.getFullPathName());paths.sortNatural();modules.clear();for(auto& p:paths)modules.add(juce::File(p));
  filterModules();pluginSearch.grabKeyboardFocus();
  speak(modules.isEmpty()?juce::String("Search VST3. No installed VST3 found. Use Browse VST3"):"Search VST3. "+juce::String(modules.size())+" modules. Type a name, then Down or Enter");
 }
 void browseFile(){if(chooser)return;const auto initial=juce::File::getSpecialLocation(juce::File::userHomeDirectory);
  chooser=std::make_unique<juce::FileChooser>("Select a VST3 file or bundle",initial,"*.vst3",false);juce::Component::SafePointer<SidPlayerFxPanel> safe(this);
  chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles|juce::FileBrowserComponent::canSelectDirectories,[safe](const juce::FileChooser& f){if(!safe)return;const auto result=f.getResult();juce::MessageManager::callAsync([safe,result]{if(!safe)return;safe->chooser.reset();if(result==juce::File{}){safe->browse.grabKeyboardFocus();return;}if(!result.hasFileExtension("vst3")){safe->speak("Select a .vst3 file or bundle");return;}safe->module(result);});});
 }
public:
 std::function<void()> onClose,onPlay,onPause,onHostClose;
 std::function<juce::String(int)> onCopySlot,onPasteSlot;
 // Shared shortcuts retain the same current slot without changing player focus.
 bool sharedAuditionCommand(int assigned){if(assigned==shortcuts::indexOf("sidCtlFxBypass")){auto error=fx.bypass(slot);if(error.isEmpty())error=fx.name(slot);if(onSharedMessage)onSharedMessage(error);return true;}if(assigned==shortcuts::indexOf("sidCtlFxDelta")){if(onSharedMessage)onSharedMessage(fx.toggleDelta(slot));return true;}if(assigned==shortcuts::indexOf("sidCtlFxClearDelta")){fx.clearDelta();if(onSharedMessage)onSharedMessage("All Delta Solo off");return true;}return false;}
 std::function<void(const juce::String&)> onSharedMessage;
 std::function<bool(const juce::KeyPress&,bool)> onPlayerKey;
 std::function<bool()> keyboardMode;
 std::function<int(shortcuts::Chord)> fxShortcut;
 std::function<juce::String(const std::function<juce::String()>&)> onTopologyEdit;
 explicit SidPlayerFxPanel(SidPlayerFx& chain,int& savedSlot,int& savedFocus):fx(chain),slot(savedSlot),focusMemory(savedFocus){setFocusContainerType(juce::Component::FocusContainerType::keyboardFocusContainer);setWantsKeyboardFocus(true);setTitle("SID Player FX");header.setAccessible(false);status.setAccessible(false);addAndMakeVisible(header);addAndMakeVisible(status);
  int order=1;for(auto* c:controls()){addAndMakeVisible(c);c->setWantsKeyboardFocus(true);c->setExplicitFocusOrder(order++);}addAndMakeVisible(close);close.setExplicitFocusOrder(order);grid.setName("FX parameter Grid");pluginSearch.setName("Search VST3");pluginSearch.setTitle("Search VST3");pluginSearch.setMultiLine(false);pluginSearch.setReturnKeyStartsNewLine(false);pluginSearch.setTextToShowWhenEmpty("Search VST3 by name",juce::Colours::grey);plugins.setName("Installed VST3 modules");plugins.setEnabled(false);types.setName("VST3 effects in selected module");value.setName("Value");edit.setName("Edit");edit.setTabKeyUsedAsCharacter(false);value.setRange(0.,1.,0.);value.textFromValueFunction=[this](double v){return fx.format(slot,selected,float(v));};value.setSliderStyle(juce::Slider::LinearHorizontal);value.setTextBoxStyle(juce::Slider::NoTextBox,true,0,0);
  grid.onChange=[this]{if(!updating)select(grid.getSelectedId()-1);};value.onValueChange=[this]{if(!updating)setValue(float(value.getValue()));};pluginSearch.onTextChange=[this]{if(filteredQuery!=pluginSearch.getText())filterModules();};find.onClick=[this]{scan();};browse.onClick=[this]{browseFile();};load.onClick=[this]{loadFx();};remove.onClick=[this]{removeFx();};bypass.onClick=[this]{toggleBypass();};close.onClick=[this]{if(onClose)onClose();};hostClose.onClick=[this]{if(onHostClose)onHostClose();};plugins.onChange=[this]{descriptions.clear();types.clear(juce::dontSendNotification);};
 }
 void rememberUiFocus(){if(!trackFocus||!isShowing())return;auto* c=juce::Component::getCurrentlyFocusedComponent();if(!c)return;auto list=controls();for(size_t i=0;i<list.size();++i)if(c==list[i]||list[i]->isParentOf(c)){focusMemory=int(i);return;}if(c==&close||close.isParentOf(c))focusMemory=int(list.size());}
 void focusOfChildComponentChanged(FocusChangeType)override{rememberUiFocus();}
 void suspendUiTracking(){trackFocus=false;}
 bool restoreUiFocus(){if(chooser)return false;trackFocus=false;auto list=controls();auto* target=focusMemory==int(list.size())?static_cast<juce::Component*>(&close):list[size_t(std::clamp(focusMemory,0,int(list.size())-1))];if(!target->isShowing()||!target->isEnabled())target=&grid;target->grabKeyboardFocus();if(!target->hasKeyboardFocus(true))return false;trackFocus=true;rememberUiFocus();return true;}
 void prepareHostRestore(){trackFocus=false;slot=std::clamp(slot,0,SidPlayerFx::slots-1);fx.restore();refresh(false);}
 void playerMessage(const juce::String& text){speak(text);}
 void refreshSong(){if(fx.isReady()&&lastSongGeneration!=fx.songGeneration()){search.reset();refresh(false);if(edit.hasKeyboardFocus(true)){grid.grabKeyboardFocus();speak(fx.name(slot)+(valid()?". "+label(selected):juce::String()));}}}
 void activate(){if(chooser)return;prepareHostRestore();focusMemory=0;grid.grabKeyboardFocus();trackFocus=true;rememberUiFocus();auto warning=fx.unavailable();speak((keyboardMode&&keyboardMode()?juce::String("Keyboard. "):juce::String())+fx.name(slot)+(valid()?". "+label(selected):". F10 to find installed VST3")+(warning.isEmpty()?juce::String():". "+warning));}
 bool handle(const juce::KeyPress& key,juce::Component* source){
#if defined(BISCOT_PORTABLE_PLAYER)
 if(shortcuts::isHostUndoKey(key))return onPlayerKey?onPlayerKey(key,false):true;
#else
 if(shortcuts::isHostUndoKey(key))return false;
#endif
 using K=juce::KeyPress;const auto c=shortcuts::fromKey(key);const int k=c.code,m=c.mods;using namespace shortcuts;
  if(chooser)return false;
  if(source){for(auto* c:controls())if(source==c||c->isParentOf(source)){source=c;break;}}
  if(m==alt&&(k=='C'||k==K::F4Key)){if(onHostClose)onHostClose();return true;}
  if(m==0&&k==K::escapeKey){if(source==&edit){updateValue();grid.grabKeyboardFocus();}else if(source==&pluginSearch||source==&plugins||source==&types){grid.grabKeyboardFocus();}else if(onClose)onClose();return true;}
  // Delete in a text box is native text editing, never a topology edit.
  if(m==0&&k==K::deleteKey&&(source==&edit||source==&pluginSearch))return false;
  const int assigned=fxShortcut?fxShortcut(c):shortcuts::Settings{}.assigned(c,shortcuts::sidFxScope);
  const auto matches=[&](const char* id){return assigned==shortcuts::indexOf(id);};
  if(assigned>=0){
   for(int i=0;i<4;++i)if(matches(i==0?"sidCtlFxSlot1":i==1?"sidCtlFxSlot2":i==2?"sidCtlFxSlot3":"sidCtlFxSlot4")){slot=i;refresh();grid.grabKeyboardFocus();return true;}
   if(matches("sidCtlFxRowsDown")||matches("sidCtlFxRowsUp")){if(!fx.occupied(slot))return true;const int old=rows();fx.rows(slot,old+(matches("sidCtlFxRowsUp")?1:-1));if(old!=rows()){repaint();speak("Column size "+juce::String(rows()));}return true;}
   if(matches("sidCtlFxFind")){scan();return true;}
   if(matches("sidCtlFxPrev")||matches("sidCtlFxNext")){changeSlot(matches("sidCtlFxPrev")?-1:1,false);grid.grabKeyboardFocus();return true;}
   if(matches("sidCtlFxMoveUp")||matches("sidCtlFxMoveDown")||matches("sidCtlFxMoveUpAlias")||matches("sidCtlFxMoveDownAlias")){changeSlot(matches("sidCtlFxMoveUp")||matches("sidCtlFxMoveUpAlias")?-1:1,true);grid.grabKeyboardFocus();return true;}
   if(matches("sidCtlFxBypass")){toggleBypass();return true;}
   if(matches("sidCtlFxDelta")){toggleDelta();return true;}
   if(matches("sidCtlFxClearDelta")){clearDelta();return true;}
   if(matches("sidCtlFxCopy")||matches("sidCtlFxPaste")){if(source==&edit||source==&pluginSearch)return false;const bool paste=matches("sidCtlFxPaste");const auto message=paste?(onPasteSlot?onPasteSlot(slot):juce::String("No copied FX")):(onCopySlot?onCopySlot(slot):juce::String("No FX"));if(paste)refresh(false);speak(message);return true;}
   if(matches("sidCtlFxRemove")){if(source==&edit||source==&pluginSearch)return false;if(fx.occupied(slot))removeFx();return true;}
   if(matches("sidCtlFxNumeric")){if(valid()){edit.grabKeyboardFocus();edit.selectAll();}return true;}
   if(matches("sidCtlFxLargeUp")||matches("sidCtlFxLargeDown")){if(source==&grid||source==&value)adjust(matches("sidCtlFxLargeUp")?1:-1,40);return true;}
   if(source==&grid||source==&value){
    if(matches("sidCtlFxValueUp")||matches("sidCtlFxValueDown")){const int dir=matches("sidCtlFxValueUp")?1:-1;if(keyboardMode&&keyboardMode()){const auto target=parameterKeyboard::blockTarget(selected,-dir,fx.count(slot));if(target>=0)select(target);}else adjust(dir);return true;}
    if(matches("sidCtlFxFastUp")||matches("sidCtlFxFastDown")){adjust(matches("sidCtlFxFastUp")?1:-1,10);return true;}
    if(matches("sidCtlFxStepDown")||matches("sidCtlFxStepUp")){changeStep(matches("sidCtlFxStepUp")?1:-1);return true;}
    if(matches("sidCtlFxMax")||matches("sidCtlFxMin")){setValue(matches("sidCtlFxMax")?1.f:0.f);return true;}
    if(matches("sidCtlFxFirst")||matches("sidCtlFxLast")){select(matches("sidCtlFxFirst")?0:fx.count(slot)-1);return true;}
   }
   if(matches("sidCtlFxReset")&&source!=&edit&&source!=&pluginSearch){if(valid())setValue(fx.info(slot,selected).initial);return true;}
  }
  // A free Delete chord in FX must never reach playlist operations.
  if(k==K::deleteKey&&source!=&edit&&source!=&pluginSearch)return true;
  if(onPlayerKey&&(m!=0||k!=K::spaceKey||source==&grid||source==&value)&&onPlayerKey(key,source==&edit||source==&pluginSearch))return true;
  if(source==&pluginSearch&&k!=K::tabKey){if(m==0&&k==K::downKey){focusResults(false);return true;}if(m==0&&k==K::returnKey){focusResults(true);return true;}return false;}
  if(m==0&&k==K::returnKey){if(source==&plugins){descriptions.clear();loadFx();return true;}if(source==&types){loadFx();return true;}if(source==&edit){manual();return true;}if(source==&grid){if(valid())value.grabKeyboardFocus();else scan();return true;}if(source==&value){grid.grabKeyboardFocus();return true;}if(auto* b=dynamic_cast<juce::Button*>(source);b&&b->hasKeyboardFocus(true)){b->triggerClick();return true;}}
  if(k==K::tabKey&&!(m&(ctrl|alt))){if(source==&value&&!(m&shift)){edit.grabKeyboardFocus();edit.selectAll();return true;}if(source==&value){grid.grabKeyboardFocus();return true;}if(source==&edit){if(manual(false)){if(m&shift)value.grabKeyboardFocus();else grid.grabKeyboardFocus();}return true;}if(source==&pluginSearch&&filteredQuery!=pluginSearch.getText())filterModules();auto items=controls();std::vector<juce::Component*> order(items.begin(),items.end());order.erase(std::remove_if(order.begin(),order.end(),[&](auto* item){return item==&value||item==&edit;}),order.end());order.push_back(&close);int at=0;for(int i=0;i<int(order.size());++i)if(order[size_t(i)]==source||(source&&order[size_t(i)]->isParentOf(source))){at=i;break;}for(int i=1;i<=int(order.size());++i){auto* next=order[size_t((at+int(order.size())+(m&shift?-i:i))%int(order.size()))];if(next->isEnabled()){next->grabKeyboardFocus();break;}}return true;}
  if(source==&edit)return false;
  if(m==0&&k==K::spaceKey&&(source==&grid||source==&value)){if(onPlay)onPlay();return true;}if(m==ctrl&&k==K::spaceKey){if(onPause)onPause();return true;}
  if(source!=&grid&&source!=&value)return false;

  if(keyboardMode&&keyboardMode()){
   if(m==0){const int offset=shortcuts::isFunctionKey(k)?-1:parameterKeyboard::keyOffset(k);if(offset>=0){const auto target=parameterKeyboard::keyTarget(selected,offset,fx.count(slot));if(target>=0){if(target==selected)speak(label(selected));else select(target);}return true;}
    if(k==K::upKey||k==K::downKey){adjust(k==K::upKey?1:-1);return true;}
    if(k==K::leftKey||k==K::rightKey){changeStep(k==K::rightKey?1:-1);return true;}
    if(k==K::homeKey||k==K::endKey){setValue(k==K::homeKey?1.f:0.f);return true;}
    if(k==K::pageUpKey||k==K::pageDownKey){adjust(k==K::pageUpKey?1:-1,40);return true;}
   }

   if(!(m&(ctrl|alt))&&parameterKeyboard::keyOffset(k)>=0)return true;
  }
  if(m==0){if(k==K::backspaceKey)return true;
   if(source==&value){if(k==K::upKey||k==K::downKey){adjust(k==K::upKey?1:-1);return true;}if(k==K::leftKey||k==K::rightKey){changeStep(k==K::rightKey?1:-1);return true;}if(k==K::homeKey||k==K::endKey){setValue(k==K::homeKey?1.f:0.f);return true;}if(k==K::pageUpKey||k==K::pageDownKey){adjust(k==K::pageUpKey?1:-1,40);return true;}}
   else{const int rows=this->rows();const int first=selected/rows*rows,last=std::min(first+rows-1,fx.count(slot)-1);if(k==K::upKey){if(selected>first)select(selected-1);return true;}if(k==K::downKey){if(selected<last)select(selected+1);return true;}if(k==K::leftKey||k==K::rightKey){select(selected+(k==K::leftKey?-rows:rows));return true;}if(k==K::homeKey||k==K::endKey){select(k==K::homeKey?first:last);return true;}if(k==K::pageUpKey||k==K::pageDownKey){select(std::clamp(selected+(k==K::pageUpKey?-5:5),first,std::max(first,last)));return true;}}
  }
  if(!(m&(ctrl|alt))&&k>='A'&&k<='Z'){const auto found=search.next(wchar_t(k),selected,fx.count(slot),m&shift?-1:1,juce::Time::getMillisecondCounter(),[this](int n){return std::wstring(fx.info(slot,n).name.toWideCharPointer());});if(found>=0)select(found);return true;}
  return k==K::upKey||k==K::downKey||k==K::leftKey||k==K::rightKey||k==K::homeKey||k==K::endKey||k==K::pageUpKey||k==K::pageDownKey;
 }
 bool keyPressed(const juce::KeyPress& key)override{return handle(key,juce::Component::getCurrentlyFocusedComponent());}
 void resized()override{auto a=getLocalBounds().reduced(12);header.setBounds(a.removeFromTop(30));status.setBounds(a.removeFromTop(30));grid.setBounds(a.removeFromTop(32));auto v=a.removeFromTop(32);edit.setBounds(v.removeFromRight(190));value.setBounds(v);auto b=a.removeFromBottom(34);hostClose.setBounds(b.removeFromRight(b.getWidth()/4));close.setBounds(b.removeFromRight(b.getWidth()/3));bypass.setBounds(b.removeFromRight(b.getWidth()/2));remove.setBounds(b);auto c=a.removeFromBottom(34);load.setBounds(c.removeFromRight(c.getWidth()/3));types.setBounds(c);auto d=a.removeFromBottom(34);find.setBounds(d.removeFromLeft(d.getWidth()/3));browse.setBounds(d.removeFromRight(d.getWidth()/2));plugins.setBounds(d);pluginSearch.setBounds(a.removeFromBottom(32));drawing=a.reduced(4);}
 void mouseDown(const juce::MouseEvent& e)override{const int rows=this->rows();if(!drawing.contains(e.getPosition())||drawing.getWidth()<visibleColumns||drawing.getHeight()<rows)return;const int w=drawing.getWidth()/visibleColumns,h=drawing.getHeight()/rows;const int col=(e.x-drawing.getX())/w,row=(e.y-drawing.getY())/h;if(col<visibleColumns&&row<rows){select(selected/(rows*visibleColumns)*(rows*visibleColumns)+col*rows+row);grid.grabKeyboardFocus();}}
 void paint(juce::Graphics& g)override{const int rows=this->rows();g.fillAll(juce::Colour(0xff171f2b));const int start=selected/(rows*visibleColumns)*(rows*visibleColumns),n=fx.count(slot);const int w=drawing.getWidth()/visibleColumns,h=std::max(1,drawing.getHeight()/rows);for(int i=start;i<std::min(n,start+rows*visibleColumns);++i){const int j=i-start;auto r=juce::Rectangle<int>(drawing.getX()+j/rows*w,drawing.getY()+j%rows*h,w,h).reduced(2);g.setColour(juce::Colour(i==selected?0xff365d82:0xff222b38));g.fillRoundedRectangle(r.toFloat(),4.f);g.setColour(juce::Colours::white);g.drawFittedText(label(i),r.reduced(4),juce::Justification::centredLeft,1);}}
};
}
