// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include "SidAmpEnvelope.h"
namespace biscot {
inline constexpr int digiFirstNote=0, digiSlots=65536, digiSampleRate=22050, digiMaxFrames=10*digiSampleRate, digiMaxBurstFrames=2*digiSampleRate;
using DigiPCM=std::vector<std::int16_t>;
struct DigiSample {
 std::shared_ptr<const DigiPCM> pcm;
 std::string name;
 // Per-note settings, not proxy host automation parameters.
 std::array<float,19> edit{{100,0,0,0,0,0,0,0,100,0,0,0,0,0,100,0.1f,0,0,100}};
 int root=60,low=-1,high=-1; // Unmapped library entry until explicitly assigned. // gain,mute,solo,pan,tune,fine,bus,start,end,reverse,gate
};
using DigiBank=std::vector<DigiSample>;
inline constexpr size_t digiMaxBankBytes=64u*1024u*1024u;
inline int digiMappedSample(const DigiBank& bank,int note){
 if(note<0||note>127)return -1;
 for(int i=0;i<int(bank.size());++i)if(bank[i].pcm&&bank[i].low>=0&&note>=bank[i].low&&note<=bank[i].high)return i;
 return -1;
}
inline bool digiMap(DigiBank& bank,int slot,int root,int low,int high){
 if(slot<0||slot>=int(bank.size())||!bank[slot].pcm||low<0||high>127||root<0||root>127||low>high)return false;
 bank[slot].root=root;bank[slot].low=low;bank[slot].high=high;return true;
}
inline bool digiSameSample(const DigiPCM& a,const DigiPCM& b){
 if(a==b)return true;
 if(a.empty()||b.empty()||std::abs(double(a.size())/b.size()-1.)>.035)return false;
 // Compare a resampled, DC-removed signature with small alignment tolerance.
 // Exact equality above still catches short samples. Do not equate inverted waveforms.
 for(int shift=-2;shift<=2;++shift){double xx=0,yy=0,xy=0,sx=0,sy=0;int n=0;
  for(int i=2;i<254;++i){double x=a[std::size_t(i)*a.size()/256],y=b[std::size_t(i+shift)*b.size()/256];xx+=x*x;yy+=y*y;xy+=x*y;sx+=x;sy+=y;++n;}
  xx-=sx*sx/n;yy-=sy*sy/n;xy-=sx*sy/n;
  if(xx>0&&yy>0&&xy/std::sqrt(xx*yy)>.998)return true;
 }
 return false;
}
inline int appendDigiSample(DigiBank& bank,DigiPCM pcm,const std::string& name,bool exactOnly=false){
 if(pcm.empty())return -1;
 for(const auto& s:bank)if(s.pcm&&(exactOnly?*s.pcm==pcm:digiSameSample(*s.pcm,pcm)))return -1;
 size_t bytes=pcm.size()*sizeof(std::int16_t);for(const auto& s:bank)if(s.pcm)bytes+=s.pcm->size()*sizeof(std::int16_t);
 if(bytes>digiMaxBankBytes)return -2;
 for(int i=0;i<int(bank.size());++i)if(!bank[i].pcm){bank[i].pcm=std::make_shared<const DigiPCM>(std::move(pcm));bank[i].name=name;return i;}
 if(bank.size()<digiSlots){DigiSample s;s.pcm=std::make_shared<const DigiPCM>(std::move(pcm));s.name=name;bank.push_back(std::move(s));return int(bank.size())-1;}
 return -2;
}
// Capture the original low nibble of $D418, at its actual C64 cycle timestamps.
// A burst is a heuristic: SID files contain executable code, not sample assets.
// Reject frame-rate volume envelopes and stationary writes. Bound all memory.
class SidDigiCapture {
 struct Event {std::uint64_t t;unsigned v;};
 std::vector<Event> events;
 double clock=985248.;
 unsigned maximum=15;
 std::vector<DigiPCM> found;
 size_t foundBytes=0;
 void finishBurst(){
  if(events.size()<24){events.clear();return;}
  const auto t0=events.front().t,last=events.back().t;
  if(last<=t0 || double(events.size()-1)*clock/(last-t0)<450.){events.clear();return;}
  unsigned lo=maximum,hi=0,changes=0;for(size_t i=0;i<events.size();++i){lo=std::min(lo,events[i].v);hi=std::max(hi,events[i].v);if(i&&events[i].v!=events[i-1].v)++changes;}
  if(hi-lo<(maximum==15?3u:8u)||changes<16){events.clear();return;}
  const int count=std::clamp(int(std::ceil((last-t0)*digiSampleRate/clock))+1,1,digiMaxBurstFrames);
  if(count<100){events.clear();return;}
  DigiPCM pcm(static_cast<size_t>(count));size_t e=0;double mean=0.;std::vector<double> raw(static_cast<size_t>(count));
  // Integrate the held DAC over each output sample rather than sampling a single write.
  const double cyclesPerSample=clock/digiSampleRate;
  for(int i=0;i<count;++i){double a=i*cyclesPerSample,b=a+cyclesPerSample,sum=0.;
   while(e+1<events.size()&&double(events[e+1].t-t0)<=a)++e;
   while(e+1<events.size()&&double(events[e+1].t-t0)<b){const double edge=double(events[e+1].t-t0);sum+=(edge-a)*events[e].v;a=edge;++e;}
   sum+=(b-a)*events[e].v;raw[size_t(i)]=sum/cyclesPerSample;mean+=raw[size_t(i)];
  }
  mean/=count;double peak=0;for(double v:raw)peak=std::max(peak,std::abs(v-mean));
  // Remove constant DAC bias; do not normalize individual samples' loudness.
  if(peak>0.5){for(int i=0;i<count;++i){const double fade=std::min({1.,double(i)/16.,double(count-1-i)/16.});pcm[size_t(i)]=std::int16_t(std::lround(std::clamp((raw[size_t(i)]-mean)/double(maximum)*fade,-1.,1.)*32767.));}
   bool duplicate=false;for(const auto& x:found)if(digiSameSample(x,pcm)){duplicate=true;break;}if(!duplicate&&found.size()<digiSlots&&foundBytes+pcm.size()*2<=digiMaxBankBytes){foundBytes+=pcm.size()*2;found.push_back(std::move(pcm));}}
  events.clear();
 }
public:
 explicit SidDigiCapture(double c,unsigned maxValue=15):clock(std::clamp(c,800000.,1200000.)),maximum(std::clamp(maxValue,15u,255u)){events.reserve(65536);}
 void write(std::uint64_t t,unsigned value){
  if(found.size()>=digiSlots)return;
  if(!events.empty()&&(t<events.back().t || t-events.back().t>clock*.012 || t-events.front().t>=clock*2. || events.size()>=65536))finishBurst();
  if(!events.empty()&&t==events.back().t){events.back().v=(maximum==15?value&15:std::min(value,maximum));return;}
  events.push_back({t,(maximum==15?value&15:std::min(value,maximum))});
 }
 void advance(std::uint64_t t){if(!events.empty()&&t>=events.back().t&&t-events.back().t>clock*.012)finishBurst();}
 // A burst cut off by the scan limit is incomplete; do not make a new sample.
 std::vector<DigiPCM> take(){events.clear();return std::move(found);}
};
class DigiSampler {
 struct Voice {double pos=0;float velocity=0;bool active=false,held=false,preview=false;int channel=0,slot=-1,note=0;SidAmpEnvelope env;};
 std::array<Voice,129> voices{};
public:
 void reset(){voices={};}
 bool active()const{for(const auto& v:voices)if(v.active)return true;return false;}
 void noteOn(const DigiBank& bank,int note,int channel,float velocity){
  const int slot=digiMappedSample(bank,note);if(slot<0)return;startVoice(bank,slot,note,channel,velocity,voices[size_t(note)],false);
 }
 void preview(const DigiBank& bank,int slot){if(slot>=0&&slot<int(bank.size())&&bank[slot].pcm)startVoice(bank,slot,bank[slot].root,0,1.f,voices.back(),true);}
 void startVoice(const DigiBank& bank,int slot,int note,int channel,float velocity,Voice& v,bool preview){const auto& s=bank[slot];const auto n=s.pcm->size();if(n<2)return;
  const double start=std::min(s.edit[7],s.edit[8])/100.,end=std::max(s.edit[7],s.edit[8])/100.;
  v={};v.preview=preview;v.note=note;v.pos=double(n-1)*(s.edit[9]>.5f?end:start);v.velocity=velocity;v.active=v.held=true;v.channel=channel;v.slot=slot;v.env.noteOn(true);
 }
 void noteOff(const DigiBank& bank,int note,int channel){if(note<0||note>127)return;auto& v=voices[size_t(note)];if(v.active&&v.channel==channel){if(v.slot<0||size_t(v.slot)>=bank.size()){v.active=false;return;}const auto& s=bank[size_t(v.slot)];if(s.edit[10]>.5f||s.edit[16]>.5f)v.held=false;}}
 void allOff(int ch){for(auto& v:voices)if(v.channel==ch)v.active=false;}
 void tick(const DigiBank& bank,double sr,float master,std::array<float,14>& out,bool anySolo){
  for(size_t i=0;i<voices.size();++i){auto& v=voices[i];if(!v.active)continue;if(v.slot<0||size_t(v.slot)>=bank.size()){v.active=false;continue;}const auto& s=bank[size_t(v.slot)];if(!s.pcm||s.pcm->size()<2){v.active=false;continue;}const auto& p=*s.pcm;const double end=double(p.size()-1)*std::max(s.edit[7],s.edit[8])/100.,start=double(p.size()-1)*std::min(s.edit[7],s.edit[8])/100.;
   const bool reverse=s.edit[9]>.5f;const double ls=std::clamp(double(p.size()-1)*std::min(s.edit[17],s.edit[18])/100.,start,end),le=std::clamp(double(p.size()-1)*std::max(s.edit[17],s.edit[18])/100.,start,end);
   if(v.held&&!v.preview&&s.edit[16]>.5f&&le-ls>=1.){if(!reverse&&v.pos>le)v.pos=ls+std::fmod(v.pos-le,le-ls);else if(reverse&&v.pos<ls)v.pos=le-std::fmod(ls-v.pos,le-ls);}
   if(v.pos<start||v.pos>end){v.active=false;continue;}
   if(!v.held)v.env.noteOff(s.edit[15],sr);
   // Zero release is immediate. Loop exits on Note Off; tail plays toward End (or Start in reverse).
   if(!v.held&&s.edit[15]<=0.f){v.active=false;continue;}
   const float env=v.env.tick(s.edit[11],s.edit[12],s.edit[13],s.edit[14]*.01f,s.edit[15],sr);
   if(v.env.stage==0){v.active=false;continue;}
   const auto at=static_cast<size_t>(v.pos);const auto next=std::min(at+1,p.size()-1);const float f=float(v.pos-at);
   const float gain=s.edit[0]*.01f*master*v.velocity*env;const float x=(p[at]+(p[next]-p[at])*f)/32768.f*gain;
   const float pan=std::clamp(s.edit[3]*.01f,-1.f,1.f);const auto bus=v.preview?size_t(0):size_t(std::clamp(int(s.edit[6]),0,6))*2;
   if(v.preview||(s.edit[1]<.5f&&(!anySolo||s.edit[2]>.5f))){out[bus]+=x*std::sqrt((1-pan)*.5f);out[bus+1]+=x*std::sqrt((1+pan)*.5f);}
   const double ratio=std::pow(2.,(double(v.note)-s.root+s.edit[4]+s.edit[5]/100.)/12.);v.pos+=(reverse?-1.:1.)*ratio*digiSampleRate/sr;
  }
 }
};
}
