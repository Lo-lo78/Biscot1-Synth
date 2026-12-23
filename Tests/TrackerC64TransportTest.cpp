// SPDX-License-Identifier: AGPL-3.0-or-later
#include "TrackerC64NativeCompiler.h"
#include "TrackerC64Song.h"
#include "TrackerC64SongSeek.h"
#include <iostream>
#include <chrono>
using namespace biscot;using namespace biscot::c64tracker;
static void check(bool b,const char* s){if(!b)throw std::runtime_error(s);}
int main(){try{
 for(bool dual:{false,true})for(bool ntsc:{false,true})for(bool model:{false,true}){
  NativeResolvedInput in;in.config.dual=dual;in.config.ntsc=ntsc;in.config.model8580=model;in.config.second8580=!model;in.config.loop=true;
  for(unsigned t=0;t<160;++t){
   Frame f;
   for(unsigned c=0;c<(dual?2u:1u);++c){
    const auto b=c*32;
    auto wr=[&](unsigned r,unsigned v){f.push_back({uint8_t(b+r),uint8_t(v)});};
    if(t==0){wr(24,0x1f);wr(23,0xa7);for(unsigned op=0;op<3;++op){wr(op*7+5,0x01);wr(op*7+6,0xf5);wr(op*7+4,op==0?0x81:op==1?0x47:0x13);}}
    if(t%31==1)wr(4,0x89);if(t%31==2)wr(4,0x81);
    if(t%19==0)wr(11,0x46);if(t%19==1)wr(11,0x47);
    for(unsigned op=0;op<3;++op){auto freq=frequency(48+op*7+c*12,in.config)+t*7;wr(op*7,freq);wr(op*7+1,freq>>8);wr(op*7+2,t*11);wr(op*7+3,8+(t>>5));}
    wr(21,t&7);wr(22,40+t);
   }in.frames.push_back(std::move(f));
  }
  auto p=compileGeneralNative(in,ExportProfile::fast);
  Session source(p,44100.);Session::SeekState zero;check(source.saveSeekState(zero),"zero checkpoint");
  {Session z(p,44100.);check(z.restoreSeekState(zero),"zero restore");std::array<float,256> a{},b{},x{},y{};check(source.render(a.data(),b.data(),a.size())&&z.render(x.data(),y.data(),x.size()),"zero render");check(a==x&&b==y,"exact zero audio");check(source.restoreSeekState(zero),"replay from zero");}
  check(source.render(nullptr,nullptr,12345),"advance");
  Session::SeekState state;check(source.saveSeekState(state),"save");
  std::array<float,8192> a{},b{},x{},y{};check(source.render(a.data(),b.data(),a.size()),"reference");
  Session restored(p,44100.);check(restored.restoreSeekState(state),"restore fresh");check(restored.render(x.data(),y.data(),x.size()),"fresh render");
  check(a==x&&b==y,"exact audio fresh");
  check(restored.currentFrame.load()==source.currentFrame.load()&&restored.samplePosition.load()==source.samplePosition.load(),"observer position");
  check(restored.restoreSeekState(state),"restore backwards");check(restored.render(x.data(),y.data(),x.size()),"repeat render");check(a==x&&b==y,"exact audio backwards/reuse");
  Session::SeekState later;check(source.render(nullptr,nullptr,110091),"silent seek");check(source.saveSeekState(later),"save later");
  check(source.render(a.data(),b.data(),a.size()),"late reference");check(restored.restoreSeekState(later),"restore late");check(restored.render(x.data(),y.data(),x.size()),"late render");check(a==x&&b==y,"exact late/loop audio");
  // Archive an independent scanner, destroy it, then restore into another
  // machine. No checkpoint may depend on the lifetime of its original SID.
  SeekIndex archive;{Session scanner(p,44100.);check(scanner.render(nullptr,nullptr,44100),"index scan");Session::SeekState pt;check(scanner.saveSeekState(pt),"index save");archive.put(std::move(pt));check(scanner.render(a.data(),b.data(),a.size()),"index reference");}
  auto checkpoint=archive.closest(45000);check(checkpoint&&checkpoint->position==44100&&!archive.closest(44099),"index nearest preceding");
  check(restored.restoreSeekState(*checkpoint),"restore after scanner destruction");check(restored.render(x.data(),y.data(),x.size()),"index render");check(a==x&&b==y,"archive audio after scanner destruction");
  std::cout<<(dual?"Dual ":"Single ")<<(ntsc?"NTSC ":"PAL ")<<(model?"8580":"6581")<<": bit-identical forward/backward/repeated checkpoint\n";
 }
 Config cfg;cfg.fixedPatternGrid=true;cfg.setNativeStepFrames(6);
 auto bank=initialBank();auto& tab=bank.at(0);tab.length=1;
 tab.cells(0,0)={{1,60},{2,1.},{2004,2},{2008,0},{2009,0},{2010,0},{2011,15},{3050,0}};
 tab.steps[0].frames[3]={{framePitch,12}};
 TrackerSongBank songs;
 for(int k=0;k<2;++k){auto& s=songs.at(k);s.laneLengths={3,3,3};auto& e=s.atStep(0,0);e.insert(1);e.values[1]=0;e.values[6]=1;}
 cfg.songOrder={{0,2},{1,1,0,8},{0,1},{1,1}};cfg.songOrder[2].end=true;
 auto in=resolveNativeArrangement(cfg,{&bank,&bank},{&songs,&songs},0);
 check(in.orderFrames.size()==4&&in.orderFrames[0]==0&&in.orderFrames[1]==36&&in.orderFrames[2]==45&&in.orderFrames[3]<0,"F3 order row offsets");
 auto legacy=compileArrangement(cfg,{&bank,&bank},{&songs,&songs},0);
 check(legacy.orderFrames==in.orderFrames,"legacy order metadata");
 auto fast=compileGeneralNative(in,ExportProfile::fast);check(fast.orderFrames==in.orderFrames,"fast order metadata");
 cfg.songOrder={{0,1},{1,1},{0,1}};cfg.songOrder[1].loopTarget=0;cfg.songOrder[1].loopCount=2;
 auto loop=resolveNativeArrangement(cfg,{&bank,&bank},{&songs,&songs},0);
 check(loop.orderFrames==std::vector<double>{0,18,72},"finite loop first occurrence offsets");
 cfg.songOrder[1].loopCount=0;loop=resolveNativeArrangement(cfg,{&bank,&bank},{&songs,&songs},0);
 check(loop.orderFrames==std::vector<double>{0,18,-1},"infinite loop unreachable order row");
 cfg.songOrder={{0,1},{1,1}};cfg.songOrder[0].end=true;
 auto one=resolveNativeArrangement(cfg,{&bank,&bank},{&songs,&songs},0);
 check(one.orderFrames.size()==2&&one.orderFrames[0]==0&&one.orderFrames[1]<0,"single occurrence shortcut");
 // A real F3 arrangement: 40 distinct order positions, repeated patterns
 // and CIA multispeed. The same background scan serves all later seeks.
 {
  constexpr double rate=44100.;
  Config longCfg=cfg;longCfg.songOrder.clear();longCfg.loop=true;
  longCfg.configureProjectMode(Config::ProjectMode::musicCia,2);
  for(int row=0;row<40;++row)longCfg.songOrder.push_back({row%2,2});
  auto longProgram=compileArrangement(longCfg,{&bank,&bank},{&songs,&songs},0);
  check(longProgram.fits()&&longProgram.orderFrames.size()==40,"long arrangement");
  std::atomic<int> compilations{0};std::stop_source waiting;
  SongSeekArchive archive(rate,-1,[&](std::stop_token){++compilations;return longProgram;});
  archive.selectedRow.store(39);
  check(archive.waitForProgram(waiting.get_token()),"archive compile");
  check(archive.waitForOrigin(waiting.get_token()),"archive origin");
  const auto origin=archive.index.origin.load();
  const auto late=songRowSample(longProgram,39,-1,rate,origin).value();
  auto now=std::chrono::steady_clock::now;
  const auto begin=now();
  archive.waitForTarget(late,waiting.get_token());
  check(!archive.failed.load()&&archive.scannedThrough.load()>=late,"archive late goal");
  const auto prep=std::chrono::duration<double,std::milli>(now()-begin).count();
  for(int row=0;row<40;++row){const auto target=songRowSample(longProgram,row,-1,rate,origin).value();check(archive.index.closestPosition(target)==target,"exact pinned row");}
  Session reference(longProgram,rate),restored(longProgram,rate);
  auto advance=[&](Session& s,uint64_t target){while(s.samplePosition.load()<target){const int n=int(std::min<uint64_t>(target-s.samplePosition.load(),1024));check(s.render(nullptr,nullptr,n),"silent prefix");}};
  std::array<std::array<float,256>,40> refL{},refR{};
  const auto coldStart=now();
  for(int row=0;row<40;++row){const auto target=songRowSample(longProgram,row,-1,rate,origin).value();advance(reference,target);check(reference.render(refL[row].data(),refR[row].data(),256),"row reference");}
  const auto coldMs=std::chrono::duration<double,std::milli>(now()-coldStart).count();
  double maxHotMs=0.;
  for(int row:{39,2,30,0,39,13,39}){
   auto t=now();const auto target=songRowSample(longProgram,row,-1,rate,origin).value();auto state=archive.index.closest(target);
   check(state&&state->position==target&&restored.restoreSeekState(*state),"hot row restore");
   std::array<float,256> l{},r{};check(restored.render(l.data(),r.data(),256),"hot row render");
   maxHotMs=std::max(maxHotMs,std::chrono::duration<double,std::milli>(now()-t).count());
   check(l==refL[row]&&r==refR[row],"hot row bit identical");
  }
  check(compilations.load()==1,"one compile");
  check(archive.renderedSamples.load()<=reference.durationSamples()+origin,"one sequential scan");
  check(songSeekSample(longProgram,{-1,double(late)/rate},-1,rate,origin)==late,"absolute sample precision");
  check(songSeekSample(longProgram,{39,0.,-double(late+1)/rate},-1,rate,origin)==0,"relative seek clamp");
  std::cout<<"CIA 2x, 40 F3 rows, "<<double(late)/rate<<" s: background "<<prep<<" ms, continuous prefix "<<coldMs<<" ms, max hot restore + 256 samples "<<maxHotMs<<" ms. Exact stereo samples.\n";
 }
 // A row after an unreachable End remains independently auditionable.
 {
  Config suffixCfg=cfg; suffixCfg.songOrder={{0,1},{1,1},{0,1}};suffixCfg.songOrder[0].end=true;
  auto audition=auditionOrderConfig(suffixCfg,1);
  auto suffix=compileArrangement(audition,{&bank,&bank},{&songs,&songs},0);
  remapAuditionOrderFrames(suffix.orderFrames,3,1);
  SongSeekArchive archive(44100.,1,[&](std::stop_token){return suffix;});
  std::stop_source wait;check(archive.waitForProgram(wait.get_token())&&archive.waitForOrigin(wait.get_token()),"suffix preparation");
  auto origin=archive.index.origin.load();auto row2=songRowSample(suffix,2,1,44100.,origin).value();
  archive.waitForTarget(row2,wait.get_token());check(!archive.failed.load()&&archive.index.closestPosition(0)==0&&archive.index.closestPosition(row2)==row2,"suffix checkpoint");
  check(!songRowSample(suffix,0,1,44100.,origin)&&songRowSample(suffix,1,1,44100.,origin)==0,"suffix map");
 }
 cfg.fixedPatternGrid=false;cfg.songOrder.clear();TrackerSong s;s.laneLengths={1,1,1};auto& e=s.atStep(0,0);e.insert(1);e.values[1]=0;e.values[6]=1;
 auto p=compileSong(cfg,{&bank,&bank},{&s,&s});
 for(unsigned frame:{0u,3u,5u}){
  Session micro(p,44100.,false,true);check(micro.prepareFrameAudition(frame),"frame prepare");
  std::array<float,2048> a{},b{};check(micro.renderMonitor(a.data(),b.data(),a.size()),"frame audition");
  const auto max=unsigned(std::llround(44100./cfg.frameRate()));check(micro.monitorFinished.load(),"frame completes");
  for(unsigned i=max;i<a.size();++i)check(a[i]==0&&b[i]==0,"frame bounded");
  double energy=0;for(float x:a)energy+=x*x;check(energy>0.00001,"frame energy");
 }
 std::cout<<"F3 repeat/speed/end offsets; bounded frame micro audition passed\n";
 return 0;
}catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<"\n";return 1;}}
