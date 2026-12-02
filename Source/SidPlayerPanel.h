// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#if defined(BISCOT_NATIVE_SID_PLAYER)
#include "PluginProcessor.h"
#include "ScreenReaderAnnouncer.h"
namespace biscot {
// Native JUCE controls with explicit titles; no custom inaccessible grid.
class SidPlayerPanel final : public juce::Component, private juce::KeyListener {
 BiscotProcessor& proc;
 juce::File file;
 std::unique_ptr<juce::FileChooser> chooser;
 juce::Label heading,status;
 juce::TextButton openButton{"Open SID"},playButton{"Play"},pauseButton{"Pause"},stopButton{"Stop"},closeButton{"Close SID player"};
 juce::ComboBox songs;
 std::array<juce::Slider,4> levels;
 std::array<juce::Label,4> levelLabels;
 std::array<juce::ToggleButton,3> mutes;
 void report(const juce::String& text){status.setText(text,juce::dontSendNotification);status.setTitle(text);if(isShowing())announceToActiveScreenReader(status,text);}
 bool load(const juce::File& f,unsigned song){
  auto error=proc.loadNativeSid(f,song);
  if(error.isNotEmpty()){report(error);return false;}
  file=f;songs.clear(juce::dontSendNotification);
  for(unsigned i=1;i<=proc.sidSongs.load();++i)songs.addItem("Subsong "+juce::String(i),int(i));
  songs.setSelectedId(int(proc.sidSong.load()),juce::dontSendNotification);
  report(file.getFileName()+". Subsong "+juce::String(proc.sidSong.load())+" loaded");return true;
 }
 void choose(){
  if(chooser)return;
  chooser=std::make_unique<juce::FileChooser>("Open Commodore 64 SID",file.existsAsFile()?file.getParentDirectory():juce::File::getSpecialLocation(juce::File::userDocumentsDirectory),"*.sid");
  chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,[safe=juce::Component::SafePointer<SidPlayerPanel>(this)](const juce::FileChooser& fc){
   if(!safe)return;auto selected=fc.getResult();if(selected.existsAsFile())safe->load(selected,0);
   juce::MessageManager::callAsync([safe]{if(safe){safe->chooser.reset();safe->openButton.grabKeyboardFocus();}});
  });
 }
 bool keyPressed(const juce::KeyPress& k,juce::Component*)override{
  if(k.getKeyCode()==juce::KeyPress::escapeKey){if(onClose)onClose();return true;}return false;
 }
public:
 std::function<void()> onClose;
 explicit SidPlayerPanel(BiscotProcessor& p):proc(p){
  heading.setText("SID Player - Biscot1 Synth",juce::dontSendNotification);heading.setTitle("SID Player - Biscot1 Synth");
  addAndMakeVisible(heading);addAndMakeVisible(status);addKeyListener(this);
  int order=1;
  auto add=[&](juce::Component& c,const juce::String& name){addAndMakeVisible(c);c.setTitle(name);c.setName(name);c.setExplicitFocusOrder(order++);c.setWantsKeyboardFocus(true);c.addKeyListener(this);};
  add(openButton,"Open SID");add(songs,"Subsong");add(playButton,"Play");add(pauseButton,"Pause");add(stopButton,"Stop");
  openButton.onClick=[this]{choose();};
  songs.onChange=[this]{if(file.existsAsFile()&&songs.getSelectedId()>0)load(file,unsigned(songs.getSelectedId()));};
  playButton.onClick=[this]{if(proc.sidError.load()){report("Playback error. Stop or reopen the SID");return;}if(!proc.sidActive.load()&&(!file.existsAsFile()||!load(file,unsigned(std::max(0,songs.getSelectedId()))))){report("Open a SID first");return;}proc.setNativeSidPlaying(true);report("Playing "+file.getFileName());};
  pauseButton.onClick=[this]{proc.setNativeSidPlaying(false);report("Paused");};
  stopButton.onClick=[this]{if(file.existsAsFile()&&load(file,unsigned(std::max(0,songs.getSelectedId()))))report("Stopped");};
  for(unsigned i=0;i<4;++i){auto& slider=levels[i];const auto name=i==0?juce::String("Master volume"):"Voice "+juce::String(i)+" volume";
   levelLabels[i].setText(name,juce::dontSendNotification);addAndMakeVisible(levelLabels[i]);
   add(slider,name);slider.setSliderStyle(juce::Slider::LinearHorizontal);slider.setTextBoxStyle(juce::Slider::TextBoxRight,true,72,24);slider.setRange(0,100,1);slider.setTextValueSuffix(" %");slider.setValue(100,juce::dontSendNotification);
   slider.onValueChange=[this,i]{auto value=float(levels[i].getValue()/100.);if(i==0)proc.sidMaster.store(value);else proc.sidGain[i-1].store(value);};
   if(i){auto& mute=mutes[i-1];auto nameMute="Voice "+juce::String(i)+" mute";mute.setButtonText(nameMute);add(mute,nameMute);mute.onClick=[this,i]{proc.sidMute[i-1].store(mutes[i-1].getToggleState());};}
  }
  add(closeButton,"Close SID player");closeButton.onClick=[this]{if(onClose)onClose();};
  report("Open a SID file");
 }
 void activate(){setVisible(true);levels[0].setValue(proc.sidMaster.load()*100,juce::dontSendNotification);for(unsigned i=0;i<3;++i){levels[i+1].setValue(proc.sidGain[i].load()*100,juce::dontSendNotification);mutes[i].setToggleState(proc.sidMute[i].load(),juce::dontSendNotification);}openButton.grabKeyboardFocus();}
 void resized()override{
  auto a=getLocalBounds().reduced(18);heading.setBounds(a.removeFromTop(34));status.setBounds(a.removeFromTop(35));
  auto top=a.removeFromTop(36);openButton.setBounds(top.removeFromLeft(150));top.removeFromLeft(10);songs.setBounds(top.removeFromLeft(150));top.removeFromLeft(10);playButton.setBounds(top.removeFromLeft(90));pauseButton.setBounds(top.removeFromLeft(90));stopButton.setBounds(top.removeFromLeft(90));
  a.removeFromTop(14);
  for(unsigned i=0;i<4;++i){auto row=a.removeFromTop(48);levelLabels[i].setBounds(row.removeFromLeft(150));levels[i].setBounds(row.removeFromLeft(std::max(0,row.getWidth()-190)));if(i)mutes[i-1].setBounds(row);}
  closeButton.setBounds(a.removeFromBottom(40).removeFromLeft(180));
 }
};
}
#endif
