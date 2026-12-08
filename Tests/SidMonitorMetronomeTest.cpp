// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../Source/SidMonitorMetronome.h"
#include <iostream>
#include <vector>
using namespace biscot;
int main(){
 SidMetronomeSettings s; if(!s.valid()||SidMetronomeSettings::unpack(s.pack()).pack()!=s.pack())return 1;
 SidMetronomeSettings limits{32,16,8,1000,200,4000,4000,100};if(!limits.valid()||SidMetronomeSettings::unpack(limits.pack()).pack()!=limits.pack())return 2;
 auto bad=s;bad.unit=3;if(bad.valid())return 3;bad=s;bad.volume=1001;if(bad.valid())return 14;
 for(double sr:{44100.,48000.,96000.}){
  SidMonitorMetronome m;std::vector<int> ticks;
  for(int i=0;i<int(sr*2.1);++i){bool tick=false;const auto click=m.next(sr,120.,s,&tick);if(!std::isfinite(click)||std::abs(click)>.5f)return 4;if(tick)ticks.push_back(i);}
  if(ticks.size()!=5)return 5;for(int j=0;j<5;++j)if(std::abs(ticks[j]-j*sr*.5)>1.)return 6;
  m.reset();ticks.clear();auto six=s;six.beats=6;six.unit=8;six.subdivisions=2;
  for(int i=0;i<int(sr*.8);++i){bool tick=false;m.next(sr,120.,six,&tick);if(tick)ticks.push_back(i);}
  if(ticks.size()!=7)return 7;for(int j=0;j<7;++j)if(std::abs(ticks[j]-j*sr*.125)>1.)return 8;
  // Tempo change at quarter of a second: half a beat elapsed at 120 BPM.
  m.reset();ticks.clear();for(int i=0;i<int(sr*1.1);++i){bool tick=false;m.next(sr,i<sr*.25?120.:60.,s,&tick);if(tick)ticks.push_back(i);}
  if(ticks.size()!=2||std::abs(ticks[1]-sr*.75)>1.)return 9;
  auto loud=s;loud.volume=1000;SidMonitorMetronome normal,boosted;float peak=0.f;for(int i=0;i<int(sr*.025);++i){const float a=normal.next(sr,120.,s),b=boosted.next(sr,120.,loud);if(std::abs(b-a*10.f)>1.e-5f)return 15;peak=std::max(peak,std::abs(b));}if(peak<1.f)return 16;
  auto mute=s;mute.volume=0;m.reset();for(int i=0;i<int(sr);++i)if(m.next(sr,120.,mute)!=0.f)return 10;
  m.reset();for(int i=0;i<int(sr);++i)if(m.next(sr,0.,s)!=0.f)return 11;
  // With accent disabled, downbeat and ordinary beat are identical.
  auto flat=s;flat.accent=0;m.reset();std::vector<float> first;const int n=int(sr*.5),len=int(sr*.025);
  for(int i=0;i<n;++i){const float x=m.next(sr,120.,flat);if(i<len)first.push_back(x);}
  // Floating point phase may cause one sample of quantization at a beat boundary.
  bool tick=false;float x=0;for(int i=0;i<2&&!tick;++i)x=m.next(sr,120.,flat,&tick);if(!tick||x!=first[0])return 12;
  for(int i=1;i<len;++i)if(m.next(sr,120.,flat)!=first[i])return 13;
 }
 std::cout<<"OK: metronome timing, host tempo changes, subdivisions, mute and accent at 44.1/48/96 kHz\n";
}
