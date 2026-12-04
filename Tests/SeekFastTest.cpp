// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../Source/SidNativeSession.h"
#include "../Source/SidSeekCache.h"
#include <chrono>
#include <fstream>
#include <iostream>
#include <iterator>
#include <random>
using namespace biscot;
int main(int argc,char** argv){
 SidRegisterSynth reference,fast;reference.prepare(985248.,44100.);fast.prepare(985248.,44100.);
 std::mt19937 gen(2026);
 for(unsigned k=0;k<20000;++k){
  const unsigned addr=gen()%25;auto value=std::uint8_t(gen());
  if(addr<21&&addr%7==4&&k%3!=0)value&=~2u;
  if(k%173==0){const double ratio=.0625+double(gen()%1600)/100.;unsigned voice=gen()%3;reference.setVoice(voice,1.,false,0.,ratio);fast.setVoice(voice,1.,false,0.,ratio);}
  reference.write(addr,value);fast.write(addr,value);
  const unsigned cycles=k%11==0?gen()%5000:gen()%350;
  reference.clockFrame(cycles,[](const auto&){});fast.clockSilent(cycles);
  if(reference.snapshot().voices!=fast.snapshot().voices||reference.snapshot().registers!=fast.snapshot().registers||reference.snapshot().digiHold!=fast.snapshot().digiHold||reference.snapshot().digiSample!=fast.snapshot().digiSample){std::cerr<<"digital mismatch "<<k<<"\n";return 1;}
  for(unsigned a:{27u,28u,29u})if(reference.read(a)!=fast.read(a))return 2;
 }
 std::cout<<"Digital state equivalence: 20000 randomized register intervals OK\n";
 if(argc!=2)return 3;
 std::ifstream in(argv[1],std::ios::binary);std::vector<std::uint8_t> data((std::istreambuf_iterator<char>(in)),{});if(data.empty())return 4;
 // A real C64 checkpoint must remain an independent executable machine,
 // with its event queue and SID chip intact after moving ownership.
 {
  constexpr double rate=44100.,target=60.37*rate;
  using Cache=SidSeekCache<SidNativeSession>;Cache cache;SidSeekKey key{1,rate,1.};cache.reset(key);
  auto advanceTo=[](SidNativeSession& session,double& pos,double end,bool warm){
   const double silentEnd=end-(warm?44100.*.04:0.);
   for(int loops=0;pos<silentEnd;++loops){double step=0.;if(loops>1000000||!session.scanSilent(silentEnd-pos,step)||step<0)return false;pos+=step;}
   if(warm){while(pos<end){double step=0.;const int n=int(std::clamp(std::floor(end-pos),1.,32.));if(!session.render(nullptr,nullptr,n,1.f,{},&step))return false;pos+=step;}pos+=session.discardPendingAudio();}return true;
  };
  const double checkpointTarget=sidCheckpointCandidate(target,rate,5,0);
  auto checkpoint=std::make_unique<SidNativeSession>(data,rate);double pos=0.;
  if(!advanceTo(*checkpoint,pos,checkpointTarget,false))return 11;
  cache.put({pos,std::move(checkpoint)},target);
  if(cache.take(pos-1.).session||!cache.hasCheckpointNear(pos,1.))return 12;
  // Control run uses the same cut boundary to compare the exact execution state.
  SidNativeSession reference(data,rate);double ref=0.;
  auto start=std::chrono::steady_clock::now();if(!advanceTo(reference,ref,checkpointTarget,false)||!advanceTo(reference,ref,target,true))return 13;
  const auto cold=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
  start=std::chrono::steady_clock::now();auto restored=cache.take(target-rate*.04);
  if(!restored.session||restored.frame!=pos||!advanceTo(*restored.session,restored.frame,target,true))return 14;
  const auto warm=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
  std::array<float,256> a{},b{};if(!reference.render(a.data(),nullptr,256,1.f)||!restored.session->render(b.data(),nullptr,256,1.f))return 15;
  for(size_t i=0;i<a.size();++i)if(std::abs(a[i]-b[i])>1e-6f)return 16;
  cache.put(std::move(restored),target);key.generation++;cache.reset(key);if(cache.take(target+rate).session)return 17;
  // Bounded rolling window: reuse the oldest independent machine once full.
  SidSeekCache<int> small;const int cap=int(SidSeekCache<int>::capacity);for(int i=1;i<=cap;++i)small.put({double(i),std::make_unique<int>(i)},double(cap));
  auto recycled=small.recycle(double(cap+1),double(cap+1));if(!recycled.session||*recycled.session!=1||recycled.frame!=1.)return 18;
  // Priority targets cover both directions with a maximum local replay of
  // 0.58 seconds, including the warm-up margin.
  const double centre=65.37*rate;
  for(int direction:{-1,1}){const auto destination=centre+direction*5.*rate;
   const auto candidate=sidPrefetchCandidate(centre,rate,5,direction<0?0:1);
   if(candidate>destination-rate*.04||destination-candidate>rate*.206)return 19;}
  SidSeekCache<int> mixed;for(int i=1;i<=cap-1;++i)mixed.put({double(i),std::make_unique<int>(i)},12.);
  mixed.put({100.,std::make_unique<int>(100)},100.);
  auto reusable=mixed.recycle(12.,12.);if(!reusable.session||reusable.frame>=12.)return 20;
  SidSeekHistory<int> history;SidSeekKey hkey{7,rate,1.};history.reset(hkey,8.*rate);
  const auto anchor=history.candidate(60.*rate,180.*rate);if(anchor<0||anchor>=180.*rate)return 21;
  history.put({anchor,std::make_unique<int>(1)});if(history.closestFrame(anchor)!=anchor||history.closestFrame(anchor-1.)!=-1.)return 22;
  if(history.candidate(60.*rate,180.*rate)==anchor)return 23;
  history.put({anchor-1000.,std::make_unique<int>(2)});if(history.closestFrame(anchor)!=anchor)return 24;
  auto distant=history.take(anchor);if(!distant.session||*distant.session!=1||history.closestFrame(anchor)!=-1.)return 25;
  history.put(std::move(distant));hkey.generation++;history.reset(hkey,8.*rate);if(history.closestFrame(180.*rate)!=-1.)return 26;
  std::cout<<"60.37 s rewind: cold "<<cold<<" s; from prepared "<<checkpointTarget/rate<<" s checkpoint "<<warm<<" s; output matches within 1e-6\n";
 }
 for(double rate:{8000.,44100.,48000.,192000.}){
  auto session=std::make_unique<SidNativeSession>(data,rate);double pos=0.;const double target=rate*10.;
  auto start=std::chrono::steady_clock::now();unsigned loops=0;
  while(pos<target-rate*.04){double advance=0.;if(!session->scanSilent(target-rate*.04-pos,advance)||++loops>1000000||advance<0)return 5;pos+=advance;}
  while(pos<target){double advance=0.;const int n=int(std::clamp(std::floor(target-pos),1.,32.));if(!session->render(nullptr,nullptr,n,1.f,{},&advance))return 6;pos+=advance;}
  pos+=session->discardPendingAudio();if(pos<target||pos>target+64)return 7;
  const double elapsed=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
  std::array<float,256> block{};if(!session->render(block.data(),nullptr,256,1.f))return 8;for(auto x:block)if(!std::isfinite(x))return 9;
  if(!session->restart())return 10;
  std::cout<<rate<<" Hz: 10 s seek in "<<elapsed<<" s ("<<10./elapsed<<"x), final error "<<(pos-target)*1000/rate<<" ms\n";
 }
}
