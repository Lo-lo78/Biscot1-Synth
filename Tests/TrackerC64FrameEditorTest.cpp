// SPDX-License-Identifier: AGPL-3.0-or-later
#include "TrackerC64Song.h"
#include "TrackerC64NativeCompiler.h"
#include "TrackerPatternText.h"
#include <iostream>
using namespace biscot;using namespace biscot::c64tracker;
static void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
static TrackerSongStep& trigger(TrackerSong& s,int row,int id,int len=1){auto& e=s.atStep(0,row);e.insert(1);e.values[1]=id;e.values[6]=len;return e;}
static void verify(const NativeResolvedInput& in){
 auto p=compileGeneralNative(in,ExportProfile::fast);
 check(p.fits()&&p.zeroPageBytes==0,"export fits/zero page");
 auto v=verifyZeroPageFreeImage(in,{p.image,loadAddress,p.init,p.play,p.bssBytes,p.freePageStart,p.freePageCount});
 if(!v.complete)throw std::runtime_error(v.error);
 std::cout<<"Fast SID "<<p.sidFileSize()<<" bytes, frames "<<in.playCalls()<<", peak "<<v.peakCycles<<", mean "<<v.meanCycles<<"\n";
}
int main(){try{
 Config c;c.fixedPatternGrid=true;c.setNativeStepFrames(6);
 auto bank=initialBank();auto& p=bank.at(0);p.length=1;
 p.cells(0,0)={{1,60},{2,1.},{2004,3},{2008,0},{2009,5},{2010,10},{2011,15},{3050,0}};
 auto& f=p.steps[0].frames;
 f[0]={{frameWave,3},{frameTest,1},{framePitch,12},{frameCurve,100},{framePulse,100}};
 f[1]={{frameTest,0}};
 f[2]={{frameGate,0}};
 f[3]={{frameWave,2},{frameGate,1},{framePulse,400}};
 f[5]={{frameGate,0}};
 int slot=-1;TrackerPattern restored(false);const auto text=serializeTrackerPattern(p,0);
 check(deserializeTrackerPattern(text,slot,restored)&&serializeTrackerPattern(restored,slot)==text,"frame text round trip");
 check(frameCountForStep(6,1)==6&&frameCountForStep(6,2)==3&&frameCountForStep(6,4)==2,"frame duration");
 TrackerSongBank songs;songs.at(0).laneLengths={2,2,2};trigger(songs.at(0),0,0);trigger(songs.at(0),1,0);c.songOrder={{0,2}};
 std::vector<std::array<uint8_t,7>> regs;NativeResolutionObserver observer;observer.voice=[&](const NativeVoiceObservation& o){if(o.op==0&&o.tick<24)regs.push_back(o.registers);};
 auto in=resolveNativeArrangement(c,{&bank,&bank},{&songs,&songs},0,nullptr,&observer);
 check(regs.size()==24,"frame grid");
 for(unsigned t=0;t<24;t+=6){
  check((regs[t][4]&0xf9)==0x89,"noise test gate frame 0");
  check((regs[t+1][4]&0xf9)==0x81,"test clears next frame");
  check((regs[t+2][4]&1)==0,"gate drops");
  check((regs[t+3][4]&0xf1)==0x41,"new wave and gate");
  check((regs[t+5][4]&1)==0,"last frame releases");
  check(unsigned(regs[t][0]|regs[t][1]<<8)==frequency(72,c),"pitch relative");
  check(unsigned(regs[t+1][2]|(regs[t+1][3]&15)<<8)>100,"curve interpolation");
  check(unsigned(regs[t+3][2]|(regs[t+3][3]&15)<<8)==400,"PWM target");
 }
 verify(in);
 // The same Table starts on an identical cold SID in F1 and F2.
 Config isolated=c;isolated.fixedPatternGrid=false;isolated.songOrder.clear();
 TrackerSong single;single.laneLengths={1,1,1};trigger(single,0,0);
 std::vector<std::array<uint8_t,7>> alone;
 observer.voice=[&](const NativeVoiceObservation& o){if(o.op==0&&o.tick<6)alone.push_back(o.registers);};
 (void)compileSong(isolated,{&bank,&bank},{&single,&single},nullptr,nullptr,true,nullptr,nullptr,nullptr,nullptr,nullptr,&observer);
 check(alone.size()==6&&std::equal(alone.begin(),alone.end(),regs.begin()),"F1 and F2 cold start registers");
 // A very long Release cannot steal the next note; later HR cannot swallow
 // the preceding explicit onset even when its lead exceeds their spacing.
 p.steps[0].frames.clear();p.cells(0,0)={{1,60},{2,.25},{2004,2},{2011,15},{3050,0}};
 auto& p2=bank.at(1);p2=p;p2.cells(0,0)={{1,67},{2,.25},{2004,2},{2011,15},{3050,0}};
 auto& p3=bank.at(2);p3=p;p3.cells(0,0)={{1,72},{2,1.},{2004,2},{2011,15},{3050,2},{3051,4}};
 c.setNativeStepFrames(2);songs.at(0).laneLengths={3,3,3};auto& legato=trigger(songs.at(0),1,1);legato.insert(9);legato.values[9]=1;trigger(songs.at(0),2,2);c.songOrder={{0,1}};
 std::vector<std::pair<unsigned,int>> starts;
 observer.voice=[&](const NativeVoiceObservation& o){if(o.op==0&&o.retrigger&&o.gate)starts.push_back({o.tick,o.note});};
 auto next=resolveNativeArrangement(c,{&bank,&bank},{&songs,&songs},0,nullptr,&observer);
 check(starts==std::vector<std::pair<unsigned,int>>{{0,60},{2,67},{4,72}},"new notes survive Release");
 unsigned edges=0;uint8_t last=0;next.eachPlayFrame([&](const Frame& fr){for(auto w:fr)if(w.reg==4){if((last&1)==0&&(w.value&1))++edges;last=w.value;}});
 check(edges>=3,"actual gate rises survive restart proximity");
 verify(next);
 // A frame Gate command protects that command, not the entire remaining
 // Table. The next Hard Restart must still get its lead (76.2 behavior).
 {Config hr;hr.fixedPatternGrid=true;hr.setNativeStepFrames(6);
  auto hb=initialBank();auto& h0=hb.at(0);h0.length=1;h0.cells(0,0)={{1,60},{2,1.},{2004,2},{3050,0}};h0.steps[0].frames[0]={{frameGate,1}};
  auto& h1=hb.at(1);h1.length=1;h1.cells(0,0)={{1,67},{2,1.},{2004,2},{3050,3},{3051,2}};
  TrackerSongBank hs;hs.at(0).laneLengths={2,2,2};trigger(hs.at(0),0,0);trigger(hs.at(0),1,1);hr.songOrder={{0,1}};
  auto lead=resolveNativeArrangement(hr,{&hb,&hb},{&hs,&hs},0);
  std::vector<uint8_t> ctrl;uint8_t current=0;lead.eachPlayFrame([&](const Frame& fr){for(auto w:fr)if(w.reg==4)current=w.value;ctrl.push_back(current);});
  check(ctrl.size()>6&&(ctrl[0]&1)!=0&&(ctrl[4]&9)==8&&(ctrl[5]&9)==8&&(ctrl[6]&9)==1,"frame Gate must not cancel the next TEST Hard Restart lead");
  verify(lead);
 }
 for(bool ntsc:{false,true}){Config t;t.ntsc=ntsc;for(unsigned n=t.minStepFrames();n<=t.maxStepFrames();++n){t.setNativeStepFrames(n);check(t.adjacentStepFrames(1)==(n==t.minStepFrames()?0:n-1),"next BPM");check(t.adjacentStepFrames(-1)==(n==t.maxStepFrames()?0:n+1),"previous BPM");}}
 std::cout<<"Frame editor, Release priority, TEST, exact native export and adjacent BPM passed\n";return 0;
}catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<"\n";return 1;}}
