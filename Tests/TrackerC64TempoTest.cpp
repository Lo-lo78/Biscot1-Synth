// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../Source/TrackerC64Song.h"
#include "../Source/TrackerC64NativeCompiler.h"
#include <iostream>
using namespace biscot;
using namespace biscot::c64tracker;
static void check(bool result,const char* why){if(!result)throw std::runtime_error(why);}
int main(){try{
 auto bank=initialBank();
 auto& p=bank.at(0);p.length=32;
 for(int row=0;row<p.length;++row)p.cells(row,0)={{1,double(60+row%12)},{2,1},{2004,2}};
 TrackerSong song;song.laneLengths={1,1,1};
 auto& entry=song.atStep(0,0);entry.insert(1);entry.values[1]=0;entry.values[6]=p.length;
 unsigned checked=0;
 for(bool ntsc:{false,true}){
  Config c;c.ntsc=ntsc;
  check(c.minStepFrames()==(ntsc?3u:2u)&&c.maxStepFrames()==(ntsc?44u:37u),"BPM choices in range");
  c.restoreTempo(120.,0);
  check(c.bpm==120.&&c.nativeStepFrames==0&&c.stepFrames()==c.frameRate()*15./120.,"legacy project tempo unchanged");
  for(unsigned n=c.minStepFrames();n<=c.maxStepFrames();++n){
   c.setNativeStepFrames(n);
   check(c.stepFrames()==double(n)&&c.bpm>=20.&&c.bpm<=400.,"integer base grid");
   check(c.nearestStepFrames(c.bpm)==n,"tempo selector roundtrip");
   Config saved;saved.ntsc=ntsc;saved.restoreTempo(std::round(c.bpm*100.)/100.,int(n));
   check(saved.bpm==c.bpm&&saved.stepFrames()==double(n),"saved frame count authoritative, no decimal rounding");
   std::vector<Frame> frames;
   auto program=compileSong(c,{&bank,&bank},{&song,&song},nullptr,&frames);
   const auto& steps=program.patternFrames[0];
   check(steps.size()==size_t(p.length),"pattern cursor coverage");
   for(unsigned i=1;i<steps.size();++i)check(steps[i]-steps[i-1]==double(n),"non-uniform compiled row duration");
   // Every note has a distinct frequency from its predecessor. Inspect
   // the actual native reference trace, not just the UI cursor.
   unsigned lo=0,hi=0;
   for(size_t tick=0;tick<frames.size();++tick){
    for(auto w:frames[tick]){if(w.reg==0)lo=w.value;if(w.reg==1)hi=w.value;}
    if(tick>=size_t(steps.front())&&tick<size_t(steps.back())+n){
     const auto row=(tick-size_t(steps.front()))/n;
     check((lo|(hi<<8))==frequency(60+int(row%12),c),"note pitch changed outside uniform frame grid");
    }
   }
   ++checked;
  }
  // The actual official Fast exporter must preserve the integer-grid
  // source frames, including the end of the tune, in 6510 execution.
  c.setNativeStepFrames(c.nearestStepFrames(120.));
  TrackerSongBank songs;songs.at(0)=song;
  const auto resolved=resolveNativeArrangement(c,{&bank,&bank},{&songs,&songs},0);
  const auto output=compileGeneralNative(resolved,ExportProfile::fast);
  check(output.fits()&&output.zeroPageBytes==0&&output.config.stepFrames()==c.stepFrames(),"Fast native tempo export");
  check(output.monitor.frameCycles.size()==resolved.playCalls(),"Fast native frame count");
  std::cout<<(ntsc?"NTSC ":"PAL ")<<c.bpm<<" BPM, "<<c.nativeStepFrames<<" frames: Fast export verified, "<<output.sid().size()<<" bytes\n";
 }
 Config pal;pal.setNativeStepFrames(pal.nearestStepFrames(120.));
 check(pal.nativeStepFrames==6&&std::abs(pal.bpm-125.311355)<0.00001,"PAL default");
 std::cout<<checked<<" PAL/NTSC native tempos: identical integer spacing for 32 compiled notes; legacy and persistence verified\n";
 return 0;
}catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<"\n";return 1;}}
