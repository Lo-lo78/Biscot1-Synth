// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
namespace biscot {
inline constexpr int digiFirstNote=48, digiSlots=80, digiSampleRate=22050, digiMaxFrames=2*digiSampleRate;
using DigiPCM=std::vector<std::int16_t>;
struct DigiSample {
 std::shared_ptr<const DigiPCM> pcm;
 std::string name;
 // Per-note settings, not proxy host automation parameters.
 std::array<float,11> edit{{100,0,0,0,0,0,0,0,100,0,0}}; // gain,mute,solo,pan,tune,fine,bus,start,end,reverse,gate
};
using DigiBank=std::array<DigiSample,digiSlots>;
inline bool digiSameSample(const DigiPCM& a,const DigiPCM& b){
 if(a==b)return true;
 if(a.empty()||b.empty()||std::abs(double(a.size())/b.size()-1.)>.015)return false;
 double xx=0,yy=0,xy=0;
 for(int i=0;i<256;++i){double x=a[std::size_t(i)*a.size()/256],y=b[std::size_t(i)*b.size()/256];xx+=x*x;yy+=y*y;xy+=x*y;}
 return xx>0&&yy>0&&xy/std::sqrt(xx*yy)>.998;
}
inline int appendDigiSample(DigiBank& bank,DigiPCM pcm,const std::string& name){
 if(pcm.empty())return -1;
 for(const auto& s:bank)if(s.pcm&&digiSameSample(*s.pcm,pcm))return -1;
 for(int i=0;i<digiSlots;++i)if(!bank[i].pcm){bank[i].pcm=std::make_shared<const DigiPCM>(std::move(pcm));bank[i].name=name;return i+digiFirstNote;}
 return -1;
}
// Capture the original low nibble of $D418, at its actual C64 cycle timestamps.
// A burst is a heuristic: SID files contain executable code, not sample assets.
// Reject frame-rate volume envelopes and stationary writes. Bound all memory.
class SidDigiCapture {
 struct Event {std::uint64_t t;unsigned v;};
 std::vector<Event> events;
 double clock=985248.;
 std::vector<DigiPCM> found;
 void finishBurst(){
  if(events.size()<24){events.clear();return;}
  const auto t0=events.front().t,last=events.back().t;
  if(last<=t0 || double(events.size()-1)*clock/(last-t0)<450.){events.clear();return;}
  unsigned lo=15,hi=0,changes=0;for(size_t i=0;i<events.size();++i){lo=std::min(lo,events[i].v);hi=std::max(hi,events[i].v);if(i&&events[i].v!=events[i-1].v)++changes;}
  if(hi-lo<3||changes<16){events.clear();return;}
  const int count=std::clamp(int(std::ceil((last-t0)*digiSampleRate/clock))+1,1,digiMaxFrames);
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
  if(peak>0.5){for(int i=0;i<count;++i){const double fade=std::min({1.,double(i)/16.,double(count-1-i)/16.});pcm[size_t(i)]=std::int16_t(std::lround(std::clamp((raw[size_t(i)]-mean)/15.*fade,-1.,1.)*32767.));}
   bool duplicate=false;for(const auto& x:found)if(digiSameSample(x,pcm)){duplicate=true;break;}if(!duplicate&&found.size()<digiSlots)found.push_back(std::move(pcm));}
  events.clear();
 }
public:
 explicit SidDigiCapture(double c):clock(std::clamp(c,800000.,1200000.)){events.reserve(65536);}
 void write(std::uint64_t t,unsigned value){
  if(found.size()>=digiSlots)return;
  if(!events.empty()&&(t<events.back().t || t-events.back().t>clock*.012 || t-events.front().t>=clock*2. || events.size()>=65536))finishBurst();
  if(!events.empty()&&t==events.back().t){events.back().v=value&15;return;}
  events.push_back({t,value&15});
 }
 void advance(std::uint64_t t){if(!events.empty()&&t>=events.back().t&&t-events.back().t>clock*.012)finishBurst();}
 // A burst cut off by the scan limit is incomplete; do not make a new sample.
 std::vector<DigiPCM> take(){events.clear();return std::move(found);}
};
class DigiSampler {
 struct Voice {double pos=0;float velocity=0;bool active=false;int channel=0;};
 std::array<Voice,digiSlots> voices{};
public:
 void reset(){voices={};}
 bool active()const{for(const auto& v:voices)if(v.active)return true;return false;}
 void noteOn(const DigiBank& bank,int note,int channel,float velocity){if(note<digiFirstNote||note>127)return;const auto i=size_t(note-digiFirstNote);const auto& s=bank[i];if(!s.pcm)return;const auto n=s.pcm->size();if(n<2)return;const auto start=std::min(s.edit[7],s.edit[8])/100.,end=std::max(s.edit[7],s.edit[8])/100.;voices[i]={double(n-1)*(s.edit[9]>0.5f?end:start),velocity,true,channel};}
 void noteOff(const DigiBank& bank,int note,int channel){if(note>=digiFirstNote&&note<=127){auto i=size_t(note-digiFirstNote);if(voices[i].channel==channel&&bank[i].edit[10]>.5f)voices[i].active=false;}}
 void allOff(int ch){for(auto& v:voices)if(v.channel==ch)v.active=false;}
 void tick(const DigiBank& bank,double sr,float master,std::array<float,12>& out,bool anySolo){
  for(size_t i=0;i<voices.size();++i){auto& v=voices[i];if(!v.active)continue;const auto& s=bank[i];if(!s.pcm||s.pcm->size()<2){v.active=false;continue;}const auto& p=*s.pcm;const double end=double(p.size()-1)*std::max(s.edit[7],s.edit[8])/100.,start=double(p.size()-1)*std::min(s.edit[7],s.edit[8])/100.;
   if(v.pos<start||v.pos>end){v.active=false;continue;}
   const auto at=static_cast<size_t>(v.pos);const auto next=std::min(at+1,p.size()-1);const float f=float(v.pos-at);
   const float gain=s.edit[0]*.01f*master*v.velocity;const float x=(p[at]+(p[next]-p[at])*f)/32768.f*gain;
   const float pan=std::clamp(s.edit[3]*.01f,-1.f,1.f);const auto bus=size_t(std::clamp(int(s.edit[6]),0,5))*2;
   if(s.edit[1]<.5f&&(!anySolo||s.edit[2]>.5f)){out[bus]+=x*std::sqrt((1-pan)*.5f);out[bus+1]+=x*std::sqrt((1+pan)*.5f);}
   const double ratio=std::pow(2.,(s.edit[4]+s.edit[5]/100.)/12.);v.pos+=(s.edit[9]>.5f?-1.:1.)*ratio*digiSampleRate/sr;
  }
 }
};
}
