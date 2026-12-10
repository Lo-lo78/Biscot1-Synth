// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../Source/SidNativeSession.h"
#include "../Source/SidSeekCache.h"
#include "../Source/SidSeekParallel.h"
#include "../Source/SidSnapshotIndex.h"
#include <chrono>
#include <fstream>
#include <iostream>
#include <iterator>
#include <random>
#include <memory>
#include <exception>
using namespace biscot;
// A native session contains a 512 KiB pending-audio buffer. Keep sessions on
// the heap, especially when comparing two of them on the 1 MiB Windows stack.
int main(int argc,char** argv) try {
 std::cout << "SeekFastTest: starting digital state equivalence\n" << std::flush;
 const auto fail=[](int code,const char* description){std::cerr<<"SeekFastTest failure "<<code<<": "<<description<<"\n";return code;};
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
  for(unsigned a:{27u,28u,29u})if(reference.read(a)!=fast.read(a))return fail(2,"SID register read mismatch");
 }
 std::cout<<"Digital state equivalence: 20000 randomized register intervals OK\n";
 // Persistent hard sync with simultaneous reset chains, TEST bits and
 // transposition: compare the full digital state with cycle-by-cycle DSP.
 {
  SidRegisterSynth exact,jump;exact.prepare(985248.,44100.);jump.prepare(985248.,44100.);
  for(unsigned k=0;k<2000;++k){
   for(unsigned v=0;v<3;++v){const auto b=v*7;const auto f=gen()%65536;const auto ctrl=std::uint8_t(0x23|(k%9==0&&v==1?8:0));
    for(auto* chip:{&exact,&jump}){chip->write(b,std::uint8_t(f));chip->write(b+1,std::uint8_t(f>>8));chip->write(b+4,ctrl);}
   }
   const auto n=unsigned(32+gen()%10000);exact.clockFrame(n,[](const auto&){});jump.clockSilent(n);
   const auto a=exact.snapshot(),b=jump.snapshot();if(a.voices!=b.voices||a.registers!=b.registers||a.digiHold!=b.digiHold||a.digiSample!=b.digiSample){std::cerr<<"Hard sync mismatch "<<k<<"\n";return 27;}
  }
  std::cout<<"Hard sync: 2000 long randomized intervals match cycle-by-cycle state\n";
 }
 if(argc!=2)return fail(3,"expected SID fixture argument");
 std::ifstream in(argv[1],std::ios::binary);std::vector<std::uint8_t> data((std::istreambuf_iterator<char>(in)),{});if(data.empty())return fail(4,"missing or empty SID fixture");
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
  if(!advanceTo(*checkpoint,pos,checkpointTarget,false))return fail(11,"checkpoint creation failed");
  cache.put({pos,std::move(checkpoint)},target);
  if(cache.take(pos-1.).session||!cache.hasCheckpointNear(pos,1.))return fail(12,"checkpoint lookup failed");
  // Control run uses the same cut boundary to compare the exact execution state.
  auto reference=std::make_unique<SidNativeSession>(data,rate);double ref=0.;
  auto start=std::chrono::steady_clock::now();if(!advanceTo(*reference,ref,checkpointTarget,false)||!advanceTo(*reference,ref,target,true))return fail(13,"cold reference advance failed");
  const auto cold=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
  start=std::chrono::steady_clock::now();auto restored=cache.take(target-rate*.04);
  if(!restored.session||restored.frame!=pos||!advanceTo(*restored.session,restored.frame,target,true))return fail(14,"checkpoint restore or advance failed");
  const auto warm=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
  std::array<float,256> a{},b{};if(!reference->render(a.data(),nullptr,256,1.f)||!restored.session->render(b.data(),nullptr,256,1.f))return fail(15,"checkpoint comparison rendering failed");
  for(size_t i=0;i<a.size();++i)if(std::abs(a[i]-b[i])>1e-6f)return fail(16,"checkpoint audio mismatch");
  cache.put(std::move(restored),target);key.generation++;cache.reset(key);if(cache.take(target+rate).session)return fail(17,"stale generation survived reset");
  // Bounded rolling window: reuse the oldest independent machine once full.
  SidSeekCache<int> small;const int cap=int(SidSeekCache<int>::capacity);for(int i=1;i<=cap;++i)small.put({double(i),std::make_unique<int>(i)},double(cap));
  auto recycled=small.recycle(double(cap+1),double(cap+1));if(!recycled.session||*recycled.session!=1||recycled.frame!=1.)return fail(18,"rolling cache recycle failed");
  // Priority targets cover both directions with a maximum local replay of
  // 0.58 seconds, including the warm-up margin.
  const double centre=65.37*rate;
  for(int direction:{-1,1}){const auto destination=centre+direction*5.*rate;
   const auto candidate=sidPrefetchCandidate(centre,rate,5,direction<0?0:1);
   if(candidate>destination-rate*.04||destination-candidate>rate*.206)return fail(19,"prefetch target outside tolerance");}
  for(int n=2;n<=12;++n){const double c=200.37*rate,d=c-n*5.*rate;const auto point=sidPrefetchCandidate(c,rate,5,n+1);if(point>d-rate*.04||d-point>rate*.206)return fail(38,"reverse ladder misses destination");}
  SidSeekCache<int> redundant;redundant.put({10.,std::make_unique<int>(10)},40.);redundant.put({11.,std::make_unique<int>(11)},40.);redundant.put({20.,std::make_unique<int>(20)},40.);
  auto reuse=redundant.recycleRedundant(39.,40.,1.);if(!reuse.session||reuse.frame!=11.||redundant.closestFrame(11.)!=10.||redundant.closestFrame(20.)!=20.)return fail(39,"redundant checkpoint reuse lost history");
  SidSeekCache<int> mixed;for(int i=1;i<=cap-1;++i)mixed.put({double(i),std::make_unique<int>(i)},12.);
  mixed.put({100.,std::make_unique<int>(100)},100.);
  auto reusable=mixed.recycle(12.,12.);if(!reusable.session||reusable.frame>=12.)return fail(20,"mixed cache recycle failed");
  SidSeekHistory<int> history;SidSeekKey hkey{7,rate,1.};history.reset(hkey,8.*rate);
  const auto anchor=history.candidate(60.*rate,180.*rate);if(anchor<0||anchor>=180.*rate)return fail(21,"history candidate invalid");
  history.put({anchor,std::make_unique<int>(1)});if(history.closestFrame(anchor)!=anchor||history.closestFrame(anchor-1.)!=-1.)return fail(22,"history lookup failed");
  if(history.candidate(60.*rate,180.*rate)==anchor)return fail(23,"duplicate history candidate");
  history.put({anchor-1000.,std::make_unique<int>(2)});if(history.closestFrame(anchor)!=anchor)return fail(24,"history closest point failed");
  auto distant=history.take(anchor);if(!distant.session||*distant.session!=1||history.closestFrame(anchor)!=-1.)return fail(25,"history take failed");
  history.put(std::move(distant));hkey.generation++;history.reset(hkey,8.*rate);if(history.closestFrame(180.*rate)!=-1.)return fail(26,"stale history survived reset");
  std::cout<<"60.37 s rewind: cold "<<cold<<" s; from prepared "<<checkpointTarget/rate<<" s checkpoint "<<warm<<" s; output matches within 1e-6\n";
 }
 // New immutable page-shared C64 archive: cross-machine restore and reuse.
 {
  constexpr double rate=44100.;SidSeekKey key{42,rate,1.};SidSnapshotIndex<SidNativeSession> index;index.reset(key,180.*rate);
  auto scanner=std::make_unique<SidNativeSession>(data,rate,1);auto target=std::make_unique<SidNativeSession>(data,rate,1);
  auto advance=[](SidNativeSession& session,double& pos,double end){while(pos<end){double step=0.;if(!session.scanSilent(end-pos,step)||step<0.)return false;pos+=step;}return true;};
  double pos=0.;SidNativeSession::SeekState startState;if(!scanner->saveSeekState(startState)||!index.put(0.,std::move(startState)))return fail(60,"index init");
  const auto begin=std::chrono::steady_clock::now();
  for(int i=1;i<=300;++i){if(!advance(*scanner,pos,i*.2*rate))return fail(61,"index scan");SidNativeSession::SeekState state;if(!scanner->saveSeekState(state)||!index.put(pos,std::move(state)))return fail(62,"index snapshot");}
  const auto indexed=std::chrono::duration<double>(std::chrono::steady_clock::now()-begin).count();
  std::array<float,256> actual{};
  // Independently execute the prefix for each destination, using the same
  // event boundaries as the archive. Compare actual audio, not just clocks.
  const std::array<int,8> destinations{300,25,115,5,225,60,300,300};
  std::array<std::array<float,256>,8> expected{};
  std::array<double,8> frames{};
  for(size_t j=0;j<destinations.size();++j){
   auto reference=std::make_unique<SidNativeSession>(data,rate,1);double at=0.;
   for(int i=1;i<=destinations[j];++i)if(!advance(*reference,at,i*.2*rate))return fail(63,"reference scan");
   frames[j]=at;if(!reference->render(expected[j].data(),nullptr,256,1.f))return fail(64,"reference render");
  }
  const auto restoreBegin=std::chrono::steady_clock::now();double restored=0.;
  for(size_t j=0;j<destinations.size();++j){
   if(!index.restore(*target,frames[j],-1.,restored)||restored!=frames[j])return fail(65,"repeated restore");
   if(!target->render(actual.data(),nullptr,256,1.f))return fail(66,"restored render");
   if(actual!=expected[j])return fail(67,"immutable snapshot continuation mismatch");
  }
  const auto restoreTime=std::chrono::duration<double>(std::chrono::steady_clock::now()-restoreBegin).count();
  std::cout<<"Native index: "<<index.size()<<" immutable anchors for 60 s in "<<indexed<<" s; 8 restores + 256 audio frames each in "<<restoreTime<<" s; exact continuation OK\n";
  ++key.generation;index.reset(key,180.*rate);if(index.size()||index.closestFrame(pos)!=-1.)return fail(68,"stale index");
 }
 // Both audition histories must remain independently reusable, including
 // after the exact same file/subsong is reloaded under a new generation.
 {
  constexpr double rate=44100.;SidSeekKey original{80,rate,1.},modified=original;modified.pitch[0]=1.5;modified.noisePitch[1]=7.;modified.tempo=1.2;
  using Index=SidSnapshotIndex<SidNativeSession>;Index a,b;const double end=8.*rate;
  auto configure=[](SidNativeSession& session,const SidSeekKey& k){for(unsigned c=0;c<session.chipCount();++c){session.selectChip(c);session.setNoise(1.,k.noisePitch[c*3],k.noisePitch[c*3+1],k.noisePitch[c*3+2]);for(unsigned v=0;v<3;++v)session.setVoice(v,1.,false,0.,k.pitch[c*3+v]);}session.selectChip(0);session.setPlaybackRate(1.,k.tempo);};
  auto advance=[](SidNativeSession& session,double& pos,double target){while(pos<target){double step=0.;if(!session.scanSilent(target-pos,step)||step<0.)return false;pos+=step;}return true;};
  std::array<std::array<float,256>,2> expected{};std::array<double,2> frames{};
  for(int mode=0;mode<2;++mode){auto& index=mode?b:a;const auto& k=mode?modified:original;index.reset(k,end);auto scanner=std::make_unique<SidNativeSession>(data,rate,1);configure(*scanner,k);double pos=0.;
   for(int i=0;i<=40;++i){if(!advance(*scanner,pos,i*.2*rate))return fail(80,"audition index scan");SidNativeSession::SeekState state;if(!scanner->saveSeekState(state)||!index.put(pos,std::move(state)))return fail(81,"audition index save");}
   auto reference=std::make_unique<SidNativeSession>(data,rate,1);configure(*reference,k);double at=0.;for(int i=1;i<=40;++i)if(!advance(*reference,at,i*.2*rate))return fail(82,"audition reference scan");frames[mode]=at;if(!reference->render(expected[mode].data(),nullptr,256,1.f))return fail(83,"audition reference render");
  }
  auto target=std::make_unique<SidNativeSession>(data,rate,1);std::array<float,256> actual{};
  for(int i=0;i<12;++i){const int mode=i%2;const auto& key=mode?modified:original;double at=0.;if(!a.matches(key)||!a.restore(*target,frames[mode],-1.,at)||at!=frames[mode])return fail(84,"audition bank restore");configure(*target,key);if(!target->render(actual.data(),nullptr,256,1.f)||actual!=expected[mode])return fail(85,"audition bank continuation");std::swap(a,b);}
  Index parked;std::swap(a,parked);original.generation++;parked.rebindGeneration(original.generation);double at=0.;if(!parked.matches(original)||!parked.restore(*target,frames[0],-1.,at))return fail(86,"remembered SID rebind");configure(*target,original);if(!target->render(actual.data(),nullptr,256,1.f)||actual!=expected[0])return fail(87,"remembered SID continuation");
  std::cout<<"Original/Compare: 12 independent bank switches and remembered-source rebind match reference audio\n";
 }
 // Real secondary-lane lifecycle and exclusive process-wide lease.
 if(std::thread::hardware_concurrency()>=4){
  std::atomic<bool> playing{false},exit{false};std::atomic<std::int64_t> request{0};
  SidSeekParallel<SidNativeSession> lane,other;SidSeekKey k{19,44100.,1.};
  if(!lane.start(k,44100.*10.,data,1,playing,request,exit))return fail(28,"parallel lane start failed");
  if(other.start(k,44100.,data,1,playing,request,exit))return fail(29,"exclusive lane lease failed");
  request.store(-1);
  {auto live=std::make_unique<SidNativeSession>(data,44100.,1);auto reference=std::make_unique<SidNativeSession>(data,44100.,1);std::array<float,512> a{},b{};
   if(!live->render(a.data(),nullptr,512,1.f)||!reference->render(b.data(),nullptr,512,1.f)||a!=b)return fail(35,"live playback differs during parallel scan");
  }
  SidSeekCache<SidNativeSession>::Point result;
  const auto timeout=std::chrono::steady_clock::now()+std::chrono::seconds(10);
  while(!lane.collect(k,result)){if(std::chrono::steady_clock::now()>timeout)return fail(30,"parallel lane completion timeout");std::this_thread::sleep_for(std::chrono::milliseconds(2));}
  if(!result.session||result.frame<44100.*10.||sidExtraScanBusy.load())return fail(31,"parallel lane checkpoint or lease invalid");
  request.store(0);if(!other.start(k,44100.,data,1,playing,request,exit))return fail(32,"second parallel lane start failed");
  ++k.generation;other.cancelIfDifferent(k);SidSeekCache<SidNativeSession>::Point obsolete;
  while(!other.collect(k,obsolete)){if(std::chrono::steady_clock::now()>timeout)return fail(33,"parallel cancellation timeout");std::this_thread::sleep_for(std::chrono::milliseconds(2));}
  if(obsolete.session||sidExtraScanBusy.load())return fail(34,"stale parallel lane or lease");
  std::cout<<"Parallel checkpoint lane: completed, exclusive lease, cancelled stale generation\n";
 }
 for(double rate:{8000.,44100.,48000.,192000.}){
  auto session=std::make_unique<SidNativeSession>(data,rate);double pos=0.;const double target=rate*10.;
  auto start=std::chrono::steady_clock::now();unsigned loops=0;
  while(pos<target-rate*.04){double advance=0.;if(!session->scanSilent(target-rate*.04-pos,advance)||++loops>1000000||advance<0)return fail(5,"silent scan failed");pos+=advance;}
  while(pos<target){double advance=0.;const int n=int(std::clamp(std::floor(target-pos),1.,32.));if(!session->render(nullptr,nullptr,n,1.f,{},&advance))return fail(6,"warm-up rendering failed");pos+=advance;}
  pos+=session->discardPendingAudio();if(pos<target||pos>target+64)return fail(7,"seek position outside tolerance");
  const double elapsed=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
  std::array<float,256> block{};if(!session->render(block.data(),nullptr,256,1.f))return fail(8,"post-seek rendering failed");for(auto x:block)if(!std::isfinite(x))return fail(9,"nonfinite audio");
  if(!session->restart())return fail(10,"session restart failed");
  std::cout<<rate<<" Hz: 10 s seek in "<<elapsed<<" s ("<<10./elapsed<<"x), final error "<<(pos-target)*1000/rate<<" ms\n";
 }
} catch(const std::exception& e){
 std::cerr<<"SeekFastTest exception: "<<e.what()<<"\n";return 36;
} catch(...){
 std::cerr<<"SeekFastTest: unknown exception\n";return 37;
}
