// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#if defined(BISCOT_NATIVE_SID_PLAYER)
#include "PluginProcessor.h"
#include "ScreenReaderAnnouncer.h"
#include "ShortcutPreferences.h"
#include "IncrementalParameterSearch.h"
namespace biscot {
class SidPlayerPanel final : public juce::Component {
 BiscotProcessor& proc;
 // Same native Grid / Value / Edit controls as the main BiscotEditor. Override
 // the child key handlers before ComboBox/Slider can consume navigation keys.
 struct Grid final : juce::ComboBox {
  SidPlayerPanel& owner;
  explicit Grid(SidPlayerPanel& p):owner(p){}
  bool keyPressed(const juce::KeyPress& k) override {return owner.handleKey(k,this);}
 } grid{*this}, songs{*this};
 struct Value final : juce::Slider {
  SidPlayerPanel& owner;
  explicit Value(SidPlayerPanel& p):owner(p){}
  bool keyPressed(const juce::KeyPress& k) override {return owner.handleKey(k,this);}
 } value{*this};
 struct Edit final : juce::TextEditor {
  SidPlayerPanel& owner;
  explicit Edit(SidPlayerPanel& p):juce::TextEditor("Edit"),owner(p){}
  bool keyPressed(const juce::KeyPress& k) override {return owner.handleKey(k,this)||juce::TextEditor::keyPressed(k);}
  void focusGained(FocusChangeType c) override {juce::TextEditor::focusGained(c);selectAll();}
 } edit{*this};
 struct Button final : juce::TextButton {
  SidPlayerPanel& owner;
  Button(SidPlayerPanel& p,const juce::String& name):juce::TextButton(name),owner(p){}
  bool keyPressed(const juce::KeyPress& k) override {return owner.handleKey(k,this)||juce::TextButton::keyPressed(k);}
 };
 Button openButton{*this,"Open SID"},playButton{*this,"Play / Stop"},pauseButton{*this,"Pause"},stopButton{*this,"Stop"},unloadButton{*this,"Unload SID"},closeButton{*this,"Close SID player"};
 juce::File file;
 std::unique_ptr<juce::FileChooser> chooser;
 juce::Label heading,status,hints;
 int page=1,selected=0,stepIndex=0,autoState=-1;
 bool updating=false;
 std::array<int,8> lastSelected{};
 std::array<std::vector<size_t>,8> groups;
 std::array<int,5> steps{{1,2,5,10,20}};
 IncrementalParameterSearch search;
 juce::Rectangle<int> drawingArea;
 static constexpr int rowsPerColumn=8;
 static constexpr const char* names[]{"File and transport","Voice 1","Voice 2","Voice 3","Digi","Filter","Effects","Master"};
 static juce::String formatted(size_t i,int n){
  const juce::String id=sidPlayerParameters[i].id;
  if(id.endsWith("Mute")||id.endsWith("Solo")||id=="sidTrigger"||id=="sidDigiBoost"||id=="sidBypass"||id=="sidDelaySync"||id=="sidDelayPingPong")return n?"On":"Off";
  if(id.endsWith("Wave")){static constexpr const char* w[]{"Original SID","Triangle","Saw","Triangle + Saw","Pulse","Triangle + Pulse","Saw + Pulse","Triangle + Saw + Pulse","Noise","Noise + Triangle","Noise + Saw","Noise + Triangle + Saw","Noise + Pulse","Noise + Triangle + Pulse","Noise + Saw + Pulse","All"};return w[std::clamp(n,0,15)];}
  if(id=="sidModel"){static constexpr const char* m[]{"Original SID","6581","8580"};return m[std::clamp(n,0,2)];}
  if(id=="sidFilterMode"){static constexpr const char* m[]{"Original SID","None","Low Pass","Band Pass","Low + Band","High Pass","Low + High","Band + High","Low + Band + High"};return m[std::clamp(n,0,8)];}
  if(id=="sidFilterRoute"){static constexpr const char* m[]{"Original SID","None","Voice 1","Voice 2","Voices 1 + 2","Voice 3","Voices 1 + 3","Voices 2 + 3","All voices"};return m[std::clamp(n,0,8)];}
  if(id=="sidDelayDivision"){static constexpr const char* m[]{"1/1","1/2","1/4","1/8","1/16","1/32"};return m[std::clamp(n,0,5)];}
  if(id.endsWith("Pan"))return n==0?juce::String("Center"):juce::String(std::abs(n))+(n<0?" Left":" Right");
  if(id.endsWith("Oct"))return juce::String(n)+" octaves";
  if(id.endsWith("Pitch"))return juce::String(n)+" semitones";
  if(id.endsWith("Fine"))return juce::String(n)+" cents";
  if(id=="sidDelayTime")return juce::String(n)+" ms";
  return juce::String(n)+" %";
 }
 void report(const juce::String& text){status.setText(text,juce::dontSendNotification);status.setTitle(text);if(isShowing())announceToActiveScreenReader(status,text);}
 void syncSongs(){
  const auto path=proc.state.state.getProperty("nativeSidPath").toString();file=path.isNotEmpty()?juce::File(path):juce::File();
  songs.clear(juce::dontSendNotification);
  if(proc.sidActive.load())for(unsigned i=1;i<=proc.sidSongs.load();++i)songs.addItem("Subsong "+juce::String(i),int(i));
  songs.setSelectedId(proc.sidActive.load()?int(proc.sidSong.load()):0,juce::dontSendNotification);
  songs.setEnabled(proc.sidActive.load());
 }
 void choose(){
  if(chooser)return;
  chooser=std::make_unique<juce::FileChooser>("Open Commodore 64 SID",file.existsAsFile()?file.getParentDirectory():juce::File::getSpecialLocation(juce::File::userDocumentsDirectory),"*.sid");
  chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,[safe=juce::Component::SafePointer<SidPlayerPanel>(this)](const juce::FileChooser& fc){
   if(!safe)return;auto selected=fc.getResult();if(selected.existsAsFile()){
    const auto error=safe->proc.loadNativeSid(selected);if(error.isNotEmpty())safe->report(error);else{safe->syncSongs();safe->report(selected.getFileName()+" loaded");}}
   juce::MessageManager::callAsync([safe]{if(safe){safe->chooser.reset();if(safe->isShowing())safe->openButton.grabKeyboardFocus();}});
  });
 }
 const auto& entries() const {return groups[size_t(page-1)];}
 size_t index()const{return entries()[size_t(selected)];}
 auto* parameter()const{return proc.state.getParameter(sidPlayerParameters[index()].id);}
 juce::String labelFor(int row)const{auto i=entries()[size_t(row)];return juce::String(sidPlayerParameters[i].name)+", "+formatted(i,int(proc.sidValue(i)))+((row==selected&&autoState==1)?", Auto":"");}
 void refreshLabels(){
  if(updating)return;
  updating=true;
  for(int row=0;row<int(entries().size());++row){auto text=labelFor(row);if(grid.getItemText(row)!=text)grid.changeItemText(row+1,text);}
  grid.setSelectedId(selected+1,juce::dontSendNotification);
  auto n=juce::String(sidPlayerParameters[index()].name)+(autoState==1?", Auto":"");
  if(value.getName()!="Value. "+n)value.setName("Value. "+n);
  if(edit.getName()!="Edit. "+n)edit.setName("Edit. "+n);
  value.setValue(proc.sidValue(index()),juce::dontSendNotification);
  if(!edit.hasKeyboardFocus(true))edit.setText(juce::String(int(proc.sidValue(index()))),false);
  updating=false;repaint(drawingArea);
 }
 void selectedFromGrid(){
  if(updating)return;
  auto n=grid.getSelectedId()-1;if(n<0||n>=int(entries().size()))return;
  selected=n;lastSelected[size_t(page-1)]=n;autoState=proc.getReaperEnvelopeActive(parameter());
  const auto& d=sidPlayerParameters[index()];
  updating=true;value.textFromValueFunction=[i=index()](double v){return formatted(i,juce::roundToInt(v));};value.setRange(d.min,d.max,d.step);value.setValue(proc.sidValue(index()),juce::dontSendNotification);
  edit.setText(juce::String(int(proc.sidValue(index()))),false);updating=false;refreshLabels();
 }
 void populate(){
  updating=true;grid.clear(juce::dontSendNotification);
  selected=std::clamp(lastSelected[size_t(page-1)],0,int(entries().size())-1);autoState=proc.getReaperEnvelopeActive(parameter());
  for(int r=0;r<int(entries().size());++r)grid.addItem(labelFor(r),r+1);
  grid.setSelectedId(selected+1,juce::dontSendNotification);updating=false;selectedFromGrid();
  heading.setText("SID Player - "+juce::String(names[page-1])+" ("+juce::String(page)+"/8)",juce::dontSendNotification);
 }
 void select(int n){
  n=std::clamp(n,0,int(entries().size())-1);if(n==selected)return; // silent edge
  grid.setSelectedId(n+1,juce::dontSendNotification);selectedFromGrid();announceToActiveScreenReader(grid,labelFor(selected));
 }
 void moveGrid(int row,int col){
  const int c=selected/rowsPerColumn+col,total=int(entries().size());if(c<0||c*rowsPerColumn>=total)return;
  select(std::clamp(selected+row+col*rowsPerColumn,c*rowsPerColumn,std::min(total-1,(c+1)*rowsPerColumn-1)));
 }
 void selectPage(int n){
  if(n<1||n>8||n==page)return; // no wrap or speech at section edges
  page=n;search.reset();populate();grid.grabKeyboardFocus();announceToActiveScreenReader(grid,juce::String(names[page-1])+". "+labelFor(selected));
 }
 void setValue(int n,bool speak=true){
  auto i=index();const auto& d=sidPlayerParameters[i];n=std::clamp(n,int(d.min),int(d.max));if(n==int(proc.sidValue(i)))return;
  proc.setSidValue(i,float(n));edit.setText(juce::String(n),false);refreshLabels();if(speak)announceToActiveScreenReader(grid,labelFor(selected));
 }
 void adjust(int dir,int scale=1){setValue(int(proc.sidValue(index()))+dir*scale*(sidPlayerChoices(sidPlayerParameters[index()])?1:steps[size_t(stepIndex)]));}
 void changeStep(int dir){const int n=std::clamp(stepIndex+dir,0,int(steps.size())-1);if(n==stepIndex)return;stepIndex=n;announceToActiveScreenReader(grid,"Step "+juce::String(steps[size_t(n)]));}
 bool commitEdit(bool speak){
  const auto text=edit.getText().trim();const auto digits=(text.startsWith("-")||text.startsWith("+"))?text.substring(1):text;
  if(digits.isEmpty()||!digits.containsOnly("0123456789")){announceToActiveScreenReader(edit,"Enter an integer");return false;}
  setValue(text.getIntValue(),speak);edit.setText(juce::String(int(proc.sidValue(index()))),false);return true;
 }
 void enterEdit(){edit.setText(juce::String(int(proc.sidValue(index()))),false);edit.grabKeyboardFocus();edit.selectAll();}
 std::vector<juce::Component*> focusOrder(){std::vector<juce::Component*> items{&grid,&value,&edit,&openButton};if(songs.isEnabled())items.push_back(&songs);items.insert(items.end(),{&playButton,&pauseButton,&stopButton,&unloadButton,&closeButton});return items;}
 void moveFocus(juce::Component* source,int delta){auto items=focusOrder();auto it=std::find(items.begin(),items.end(),source);const int n=int(items.size());const int pos=it==items.end()?0:(int(it-items.begin())+delta+n)%n;items[size_t(pos)]->grabKeyboardFocus();}
 void playStop(){if(!proc.sidActive.load()){report("Open a SID first");return;}if(proc.sidPlaying.load()){proc.stopNativeSid();report("Stopped");}else{proc.setNativeSidPlaying(true);report("Play");}}
 void pause(){if(!proc.sidActive.load())return;proc.setNativeSidPlaying(false);report("Paused");}
 void stop(){if(!proc.sidActive.load())return;proc.stopNativeSid();report("Stopped");}
 void changeSong(int dir){if(!songs.isEnabled())return;const int old=songs.getSelectedId(),n=std::clamp(old+dir,1,int(proc.sidSongs.load()));if(n!=old)songs.setSelectedId(n,juce::sendNotificationSync);}
 void toggleAutomation(juce::Component& source){
  auto* p=parameter();if(!p)return;
  if(proc.toggleReaperEnvelopeActive(p)){autoState=proc.getReaperEnvelopeActive(p);refreshLabels();announceToActiveScreenReader(source,labelFor(selected));}
  else {announceToActiveScreenReader(source,"Automation unavailable");p->beginChangeGesture();p->setValueNotifyingHost(p->getValue());p->endChangeGesture();}
 }
public:
 std::function<void()> onClose;
 std::function<bool(const juce::KeyPress&)> isAutomationShortcut;
 bool handleKey(const juce::KeyPress& k,juce::Component* source){
  using K=juce::KeyPress;const auto chord=shortcuts::fromKey(k);const int code=chord.code,m=chord.mods;
  const bool ctrl=(m&shortcuts::ctrl)!=0,alt=(m&shortcuts::alt)!=0,shift=(m&shortcuts::shift)!=0;
  if(!source||source==this)source=juce::Component::getCurrentlyFocusedComponent();
  if(source&&source!=&edit&&edit.isParentOf(source))source=&edit;
  if(source&&source!=&value&&value.isParentOf(source))source=&value;
  const bool param=source==&grid||source==&value||source==&edit;
  if((code=='A'&&(m==(shortcuts::ctrl|shortcuts::alt)||m==(shortcuts::ctrl|shortcuts::shift)))||(isAutomationShortcut&&isAutomationShortcut(k))){if(param)toggleAutomation(*source);return true;}
  if(code==K::escapeKey){if(source==&edit)edit.setText(juce::String(int(proc.sidValue(index()))),false);if(onClose)onClose();return true;}
  if(code=='O'&&m==shortcuts::ctrl){if(source!=&edit||commitEdit(false))choose();return true;}
  if(code=='G'&&m==shortcuts::ctrl){if(source==&edit&&!commitEdit(false))return true;if(songs.isEnabled())songs.grabKeyboardFocus();return true;}
  if(code==K::spaceKey&&(m==0||m==shortcuts::ctrl||m==shortcuts::alt)){if(m==shortcuts::ctrl)pause();else if(m==shortcuts::alt)stop();else playStop();return true;}
  if(code>=K::F1Key&&code<=K::F8Key&&m==0){const int n=code-K::F1Key+1;if(n==page){if(source!=&grid&&(source!=&edit||commitEdit(false)))grid.grabKeyboardFocus();return true;}if(source!=&edit||commitEdit(false))selectPage(n);return true;}
  if((code==K::tabKey&&ctrl&&!alt)||(alt&&shift&&!ctrl&&(code==K::leftKey||code==K::rightKey))){const int n=page+(code==K::leftKey||(code==K::tabKey&&shift)?-1:1);if(n>=1&&n<=8&&(source!=&edit||commitEdit(false)))selectPage(n);return true;}
  if(code==K::tabKey&&(m==0||m==shortcuts::shift)){if(source!=&edit||commitEdit(false))moveFocus(source,shift?-1:1);return true;}
  if(code=='L'&&m==shortcuts::alt){if(source!=&edit||commitEdit(false))grid.grabKeyboardFocus();return true;}
  if(code=='E'&&m==shortcuts::alt){if(source!=&edit)enterEdit();return true;}
  if(source==&edit){if(code==K::returnKey){if(commitEdit(true))grid.grabKeyboardFocus();return true;}if(code==K::upKey||code==K::downKey)return true;return false;}
  if(source==&songs){if(code==K::upKey||code==K::downKey||code==K::leftKey||code==K::rightKey){if(m==0)changeSong(code==K::upKey||code==K::leftKey?-1:1);return true;}if(code==K::returnKey&&m==0){songs.showPopup();return true;}}
  if(param){
   if(alt&&!ctrl){if(code==K::upKey||code==K::downKey){adjust(code==K::upKey?1:-1,shift?10:1);return true;}if(!shift){if(code==K::leftKey||code==K::rightKey){changeStep(code==K::rightKey?1:-1);return true;}if(code==K::homeKey||code==K::endKey){setValue(int(code==K::homeKey?sidPlayerParameters[index()].max:sidPlayerParameters[index()].min));return true;}if(code==K::pageUpKey||code==K::pageDownKey){adjust(code==K::pageUpKey?1:-1,40);return true;}}}
   if(ctrl&&!alt&&!shift&&(code==K::homeKey||code==K::endKey)){select(code==K::homeKey?0:int(entries().size())-1);return true;}
   if(m==0){
    if(code==K::backspaceKey){setValue(int(sidPlayerParameters[index()].initial));return true;}
    if(code==K::returnKey){if(source==&grid)value.grabKeyboardFocus();else grid.grabKeyboardFocus();return true;}
    if(source==&value){if(code==K::upKey||code==K::downKey){adjust(code==K::upKey?1:-1);return true;}if(code==K::leftKey||code==K::rightKey){changeStep(code==K::rightKey?1:-1);return true;}if(code==K::pageUpKey||code==K::pageDownKey){adjust(code==K::pageUpKey?1:-1,40);return true;}if(code==K::homeKey||code==K::endKey){setValue(int(code==K::homeKey?sidPlayerParameters[index()].max:sidPlayerParameters[index()].min));return true;}}
    else{if(code==K::upKey){moveGrid(-1,0);return true;}if(code==K::downKey){moveGrid(1,0);return true;}if(code==K::leftKey){moveGrid(0,-1);return true;}if(code==K::rightKey){moveGrid(0,1);return true;}const int start=selected/rowsPerColumn*rowsPerColumn,end=std::min(start+rowsPerColumn-1,int(entries().size())-1);if(code==K::homeKey||code==K::endKey){select(code==K::homeKey?start:end);return true;}if(code==K::pageUpKey||code==K::pageDownKey){select(std::clamp(selected+(code==K::pageUpKey?-5:5),start,end));return true;}}
   }
   if(!ctrl&&!alt&&(code>='A'&&code<='Z')){auto found=search.next(wchar_t(code),selected,int(entries().size()),shift?-1:1,juce::Time::getMillisecondCounter(),[this](int n){return std::wstring(juce::String(sidPlayerParameters[entries()[size_t(n)]].name).toWideCharPointer());});if(found>=0)select(found);return true;}else search.reset();
  }
  // Every navigation key, including modified arrows, is consumed at boundaries.
  return code==K::upKey||code==K::downKey||code==K::leftKey||code==K::rightKey||code==K::tabKey||code==K::homeKey||code==K::endKey||code==K::pageUpKey||code==K::pageDownKey;
 }
 explicit SidPlayerPanel(BiscotProcessor& p):proc(p){
  setFocusContainerType(juce::Component::FocusContainerType::keyboardFocusContainer);setWantsKeyboardFocus(true);
  heading.setAccessible(false);hints.setAccessible(false);status.setWantsKeyboardFocus(false);addAndMakeVisible(heading);addAndMakeVisible(status);addAndMakeVisible(hints);
  hints.setText("F1-F8 / Ctrl+Tab: sections | Alt+Up/Down: value | Ctrl+O: Open | Ctrl+G: Subsong | Space: Play/Stop | Ctrl+Space: Pause | Alt+Space: Stop",juce::dontSendNotification);
  int order=1;auto add=[&](juce::Component& c,const juce::String& name){addAndMakeVisible(c);c.setName(name);c.setExplicitFocusOrder(order++);c.setWantsKeyboardFocus(true);};
  add(grid,"Grid");grid.setTitle({});grid.setDescription({});grid.setEditableText(false);grid.setJustificationType(juce::Justification::centredLeft);grid.onChange=[this]{selectedFromGrid();};
  add(value,"Value");value.setSliderStyle(juce::Slider::LinearHorizontal);value.setTextBoxStyle(juce::Slider::TextBoxRight,true,130,25);value.onValueChange=[this]{if(!updating)setValue(int(value.getValue()),false);};
  add(edit,"Edit");edit.setMultiLine(false);edit.setInputRestrictions(8,"0123456789-+");
  add(openButton,"Open SID");add(songs,"Subsong");add(playButton,"Play / Stop");add(pauseButton,"Pause");add(stopButton,"Stop");add(unloadButton,"Unload SID");add(closeButton,"Close SID player");
  openButton.onClick=[this]{choose();};
  songs.onChange=[this]{if(!proc.sidActive.load()||songs.getSelectedId()<1)return;const auto error=proc.selectNativeSidSong(unsigned(songs.getSelectedId()));if(error.isNotEmpty()){syncSongs();report(error);}else report("Subsong "+juce::String(proc.sidSong.load())+" loaded");};
  playButton.onClick=[this]{playStop();};pauseButton.onClick=[this]{pause();};stopButton.onClick=[this]{stop();};
  unloadButton.onClick=[this]{proc.closeNativeSid();syncSongs();report("SID unloaded. Synth mode");};closeButton.onClick=[this]{if(onClose)onClose();};
  for(size_t i=0;i<sidPlayerParameters.size();++i)groups[size_t(sidPlayerParameters[i].page-1)].push_back(i);
  populate();syncSongs();
 }
 bool keyPressed(const juce::KeyPress& k)override{return handleKey(k,juce::Component::getCurrentlyFocusedComponent());}
 void activate(){setVisible(true);syncSongs();populate();grid.grabKeyboardFocus();report(proc.sidActive.load()?file.getFileName()+". Subsong "+juce::String(proc.sidSong.load()):"Open a SID file");}
 void refresh(){if(!isShowing())return;autoState=proc.getReaperEnvelopeActive(parameter());refreshLabels();}
 void resized()override{
  auto a=getLocalBounds().reduced(12);heading.setBounds(a.removeFromTop(30));status.setBounds(a.removeFromTop(28));
  auto transport=a.removeFromTop(34);
  std::array<juce::Component*,7> buttons{&openButton,&songs,&playButton,&pauseButton,&stopButton,&unloadButton,&closeButton};for(int i=0;i<7;++i)buttons[size_t(i)]->setBounds(transport.removeFromLeft(transport.getWidth()/(7-i)).reduced(2));
  hints.setBounds(a.removeFromBottom(30));auto controls=a.removeFromBottom(48);edit.setBounds(controls.removeFromRight(160));controls.removeFromRight(10);value.setBounds(controls);a.removeFromBottom(14);grid.setBounds(a.removeFromTop(32));a.removeFromTop(10);drawingArea=a;
 }
 void paint(juce::Graphics& g)override{
  const int columns=(int(entries().size())+rowsPerColumn-1)/rowsPerColumn;if(columns<=0||drawingArea.isEmpty())return;const int gap=8,w=(drawingArea.getWidth()-(columns-1)*gap)/columns,h=juce::jmax(24,juce::jmin(40,drawingArea.getHeight()/rowsPerColumn-4));
  for(int i=0;i<int(entries().size());++i){auto r=juce::Rectangle<int>(drawingArea.getX()+(i/rowsPerColumn)*(w+gap),drawingArea.getY()+(i%rowsPerColumn)*(h+4),w,h);g.setColour(juce::Colour(i==selected?0xff365d82:0xff222b38));g.fillRoundedRectangle(r.toFloat(),4.f);g.setColour(juce::Colour(0xffe5edf6));g.setFont(juce::Font(13.f));g.drawFittedText(labelFor(i),r.reduced(6,2),juce::Justification::centredLeft,1);}
 }
 void mouseDown(const juce::MouseEvent& e)override{const int columns=(int(entries().size())+rowsPerColumn-1)/rowsPerColumn;if(columns<=0||!drawingArea.contains(e.getPosition()))return;const int gap=8,w=(drawingArea.getWidth()-(columns-1)*gap)/columns,h=juce::jmax(24,juce::jmin(40,drawingArea.getHeight()/rowsPerColumn-4));const int col=(e.x-drawingArea.getX())/(w+gap),row=(e.y-drawingArea.getY())/(h+4),n=col*rowsPerColumn+row;if(row<rowsPerColumn&&n<int(entries().size())){select(n);grid.grabKeyboardFocus();}}
};
}
#endif
