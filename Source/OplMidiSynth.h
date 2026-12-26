// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "BiscotOpl2.h"
namespace biscot {
enum OplGroupMode {oplPoly,oplUnison,oplLayer};
inline constexpr std::array<std::array<unsigned,9>,5> oplLayouts{{
 {{9,0,0,0,0,0,0,0,0}},{{5,4,0,0,0,0,0,0,0}},{{3,3,3,0,0,0,0,0,0}},
 {{2,2,2,2,1,0,0,0,0}},{{1,1,1,1,1,1,1,1,1}}
}};
class OplMidiSynth {
 BiscotOpl2 engine;
 OplControls patch=oplOriginalControls();
 struct Voice {int note=-1;unsigned velocity=0;uint64_t age=0;bool held=false;};
 std::array<Voice,9> voices{};
 struct Group {std::array<uint8_t,128> held{},vel{};std::array<uint64_t,128> order{};bool sustain=false;double bend=0;};
 std::array<Group,9> groups{};
 std::array<unsigned,9> sizes=oplLayouts[0],modes{};
 uint64_t stamp=0;
 bool dirty=true,enabled=false;
 unsigned offset(unsigned g)const{unsigned n=0;for(unsigned i=0;i<g;++i)n+=sizes[i];return n;}
 void off(unsigned v){engine.note(v,0,0,false);voices[v].held=false;voices[v].note=-1;dirty=true;}
 void on(unsigned v,unsigned g,int n,unsigned vel,bool retrigger=true){if(retrigger)engine.note(v,0,0,false);voices[v]={n,vel,++stamp,true};engine.note(v,n,groups[g].bend,true);dirty=true;}
 void mono(unsigned g,bool retrigger){
  auto& p=groups[g];int n=-1;uint64_t newest=0;
  for(unsigned k=0;k<128;++k)if(p.held[k]&&p.order[k]>=newest){newest=p.order[k];n=int(k);}
  const unsigned first=offset(g);for(unsigned v=first;v<first+sizes[g];++v){
   if(n<0){if(!p.sustain)off(v);}
   else if(voices[v].note!=n||retrigger)on(v,g,n,p.vel[unsigned(n)]);
  }
 }
 void refresh(){
  auto c=patch;
  for(unsigned g=0;g<9;++g){const auto first=offset(g);for(unsigned v=first;v<first+sizes[g];++v){
   if(modes[g]!=oplLayer&&v!=first)for(unsigned f=oplAlgorithm;f<oplVoiceStride;++f)c[oplVoice(v,f)]=patch[oplVoice(first,f)];
   // Velocity is applied to amplitude; note releases retain their last velocity.
   if(voices[v].velocity)c[oplVoice(v,oplGain)]*=float(voices[v].velocity)/127.f;
  }}
  engine.setControls(c);dirty=false;
 }
public:
 void prepare(double rate){engine.prepare(rate);engine.initSynth();voices={};groups={};stamp=0;dirty=true;enabled=false;}
 void panic(){for(unsigned v=0;v<9;++v)off(v);groups={};}
 void configure(bool on,const OplControls& p,unsigned layout,const std::array<unsigned,9>& mode,const std::array<unsigned,9>& custom){
  auto next=oplLayouts[std::min(layout,4u)];
  if(layout>=5){unsigned left=9;for(unsigned g=0;g<9;++g){next[g]=std::min(custom[g],left);left-=next[g];}}
  if(enabled!=on||next!=sizes||modes!=mode){engine.initSynth();voices={};groups={};stamp=0;enabled=on;sizes=next;modes=mode;dirty=true;}
  if(p!=patch){patch=p;dirty=true;}if(dirty)refresh();
 }
 void suspend(){engine.initSynth();voices={};groups={};stamp=0;enabled=false;dirty=true;}
 bool isEnabled()const{return enabled;}
 bool channel(unsigned ch)const{return enabled&&ch>=7&&ch<=15;}
 unsigned voicesForChannel(unsigned ch)const{return ch>=7&&ch<=15?sizes[ch-7]:0;}
 int noteAt(unsigned v)const{return v<9?voices[v].note:-1;}
 void midi(unsigned ch,unsigned status,unsigned a,unsigned b){
  if(!channel(ch)||a>127||b>127)return;
  const unsigned g=ch-7,first=offset(g),end=first+sizes[g];if(first==end)return;
  auto& p=groups[g];
  if(status==0x90&&b){p.held[a]=uint8_t(std::min(255,int(p.held[a])+1));p.vel[a]=uint8_t(b);p.order[a]=++stamp;
   if(modes[g]!=oplPoly){mono(g,true);return;}
   unsigned v=first;for(unsigned k=first;k<end;++k){if(voices[k].note<0){v=k;break;}if(voices[k].age<voices[v].age)v=k;}on(v,g,int(a),b);return;
  }
  if(status==0x80||status==0x90){if(p.held[a])--p.held[a];if(p.held[a])return;
   if(modes[g]!=oplPoly){mono(g,false);return;}
   if(!p.sustain)for(unsigned v=first;v<end;++v)if(voices[v].note==int(a))off(v);return;
  }
  if(status==0xb0&&a==64){p.sustain=b>=64;if(!p.sustain){if(modes[g]!=oplPoly)mono(g,false);else for(unsigned v=first;v<end;++v)if(voices[v].note>=0&&!p.held[unsigned(voices[v].note)])off(v);}return;}
  if(status==0xb0&&(a==120||a==123||a==121)){if(a==121){p.sustain=false;p.bend=0.;for(unsigned v=first;v<end;++v)if(voices[v].note>=0){if(!p.held[unsigned(voices[v].note)])off(v);else engine.note(v,voices[v].note,0.,true);}}else{for(unsigned v=first;v<end;++v)off(v);p={};}return;}
  if(status==0xe0){p.bend=(double(a+128*b)-8192.)/8192.*2.;for(unsigned v=first;v<end;++v)if(voices[v].note>=0)engine.note(v,voices[v].note,p.bend,true);}
 }
 std::array<float,2> sample(){if(!enabled)return {};if(dirty)refresh();return engine.sample();}
};
}
