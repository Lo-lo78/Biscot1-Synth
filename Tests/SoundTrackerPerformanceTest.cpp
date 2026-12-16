#include "../Source/SoundTrackerPerformance.h"
#include "../Source/DualSidSynth.h"
#undef NDEBUG
#include <cassert>
#include <iostream>
#include <vector>
using namespace biscot;
int main(){
 using Action=SoundTrackerKeys::Action;
 SoundTrackerKeys keys;
 assert(keys.noteOn(60,false,false)==Action::start);
 assert(keys.noteOn(64,false,true)==Action::retune&&keys.root==64);
 assert(keys.noteOff(64)==Action::retune&&keys.root==60);
 assert(keys.noteOn(67,true,true)==Action::start&&keys.root==67);
 assert(keys.noteOff(60)==Action::none&&keys.root==67);
 assert(keys.noteOn(67,false,true)==Action::retune);
 assert(keys.noteOff(67)==Action::none&&keys.root==67);
 assert(keys.sustain(true)==Action::none);
 assert(keys.noteOff(67)==Action::none&&keys.root==67);
 assert(keys.sustain(false)==Action::stop&&keys.root==-1);
 assert(keys.noteOff(67)==Action::none);
 assert(keys.noteOn(60,false,false)==Action::start);
 assert(keys.noteOn(62,false,false)==Action::start); // new trigger after completed one-shot
 keys.clear();assert(keys.root==-1&&keys.held.empty()&&!keys.pedal);
 assert(soundTrackerTranspose(65,60,-12)==-7);
 // No old choice/normalized range or old host ID is altered.
 static_assert(catalog[1].high==2&&dualControls[4].high==2);
 static_assert(dualLocalControl(soundTrackerPattern)&&dualLocalControl(soundTrackerDualMode));
 static_assert(dualControls[size_t(soundTrackerSingleMode-dualConfig)].initial==0);
 static_assert(dualControls[size_t(soundTrackerDualMode-dualConfig)].initial==0);
 TrackerPatternBank bank;bank.patterns.clear();
 TrackerPattern p(false);p.length=2;p.repeat=2;p.repeatSpeeds={1.,2.};p.repeatTransposes={0,7};
 p.cells(0,0)={{1,60},{2,1.},{2004,3},{2007,0}};p.cells(1,0)={{1,62},{2,1.}};
 p.cells(0,1)={{1108,1200}};p.cells(0,2)={{1133,2}};
 bank.patterns.emplace(17,p);
 auto compiled=compileSoundTrackerBank(bank);assert(!compiled.slots[0]&&compiled.slots[17]);
 const auto& pattern=*compiled.slots[17];assert(pattern.hasNotes&&pattern.rows[0].note==60);
 assert(pattern.rows[0].automation.size()==4); // explicit zero is owned too
 // The exact same synth indices are compiled for the editor and MIDI mode.
 const auto direct=compileTrackerPattern(p);
 for(size_t row=0;row<direct.rows.size();++row){
  assert(direct.rows[row].automation.size()==pattern.rows[row].automation.size());
  for(size_t a=0;a<direct.rows[row].automation.size();++a)
   assert(direct.rows[row].automation[a].synthIndex==pattern.rows[row].automation[a].synthIndex);
 }
 std::vector<int> ids;for(const auto& a:pattern.rows[0].automation)ids.push_back(a.synthIndex);
 for(int id:{22,31,108,133})assert(std::find(ids.begin(),ids.end(),id)!=ids.end());
 static_assert(!dualLocalControl(3015)&&!dualLocalControl(3020)&&!dualLocalControl(3021));
 // Repeats retain their OWN speed and transposition on the last row.
 SoundTrackerClock clock;clock.start(pattern);
 std::vector<int> times,steps,transposes;int finished=-1;
 for(int sample=0;sample<2000;++sample){auto ev=clock.tick(pattern,1000,120,false);
  if(ev.startStep>=0){times.push_back(sample);steps.push_back(ev.startStep);transposes.push_back(clock.transpose(pattern));}
  if(ev.finished){finished=sample;break;}}
 assert((times==std::vector<int>{0,125,250,313}));
 assert((steps==std::vector<int>{0,1,0,1}));assert((transposes==std::vector<int>{0,0,7,7}));assert(finished==375);
 // Whole Pattern loop, including repeat transposition, with no accumulated sample rounding.
 clock.start(pattern);times.clear();for(int sample=0;sample<3751;++sample){auto ev=clock.tick(pattern,1000,120,true);assert(!ev.finished);
  if(ev.startStep==0&&clock.transpose(pattern)==0)times.push_back(sample);}
 assert(times.size()==11);for(size_t i=0;i<times.size();++i)assert(times[i]==int(i)*375);
 clock.start(pattern);times.clear();for(int sample=0;sample<16000;++sample){auto ev=clock.tick(pattern,1000,127,true);if(ev.startStep==0&&clock.transpose(pattern)==0)times.push_back(sample);}
 const double length=3.*1000.*60./(127.*4.);for(size_t i=0;i<times.size();++i)assert(std::abs(times[i]-std::ceil(double(i)*length-1.e-8))<=1);
 // A modulation-only Pattern is distinguishable from a note Pattern.
 TrackerPattern modulation(false);modulation.length=2;modulation.cells(0,0)={{2007,15}};assert(!compileTrackerPattern(modulation).hasNotes);
 // The two chips share compiled patterns, not their clocks or MIDI keys.
 static_assert(dualPerformanceModes(2,0,false,false)==std::array<int,2>{2,2});
 static_assert(dualPerformanceModes(1,0,true,false)==std::array<int,2>{3,0});
 static_assert(dualPerformanceModes(1,0,false,true)==std::array<int,2>{1,3});
 static_assert(dualPerformanceModes(2,0,true,true)==std::array<int,2>{3,3});
 static_assert(soundTrackerChipId(soundTrackerLoop,true)==soundTrackerLoop2);
 static_assert(soundTrackerChipId(soundTrackerPattern,false)==soundTrackerPattern);
 SoundTrackerKeys firstKeys,secondKeys;
 SoundTrackerClock firstClock,secondClock;
 assert(firstKeys.noteOn(36,true,false)==Action::start);
 firstClock.start(pattern);
 assert(secondKeys.root==-1&&!secondClock.transport.running);
 assert(secondKeys.noteOn(48,true,false)==Action::start);
 secondClock.start(pattern);
 for(int i=0;i<376;++i){firstClock.tick(pattern,1000,120,true);secondClock.tick(pattern,1000,60,false);}
 assert(firstClock.transport.running&&secondClock.transport.running);
 assert(firstKeys.noteOff(36)==Action::stop);firstClock.stop();
 assert(secondKeys.root==48&&secondClock.transport.running);
 for(int i=376;i<751;++i)secondClock.tick(pattern,1000,60,false);
 assert(!secondClock.transport.running);
 assert(secondKeys.noteOff(48)==Action::stop);
 // Same owner resolution as Song: a single claimant wins, conflicts use
 // the preferred lane, and a non-claiming preference falls back to a claimant.
 assert((soundTrackerResourceOwners({1|2,1|4,8},{2,3,1,1})==std::array<int,4>{1,0,1,2}));
 assert((soundTrackerResourceOwners({1,1,1},{3,2,3,1})==std::array<int,4>{2,1,2,0}));
 assert((soundTrackerResourceOwners({0,0,0},{3,2,1,3})==std::array<int,4>{2,1,0,2}));
 assert((soundTrackerResourceOwners({1|2,1|2,0},{3,2,1,1})==std::array<int,4>{0,1,0,0}));
 for(int chip=0;chip<2;++chip)for(int resource=0;resource<4;++resource){
  const int id=soundTrackerOwnerId(chip!=0,resource);
  assert(dualLocalControl(id)&&soundTrackerOwnerControl(id));
  assert(soundTrackerCorrespondingChip(id,chip==0)==soundTrackerOwnerId(chip==0,resource));
  assert(dualControls[size_t(id-dualConfig)].low==0&&dualControls[size_t(id-dualConfig)].high==2&&dualControls[size_t(id-dualConfig)].initial==0);
 }
 assert((compiled.resourceFlags[17]&3)==3);
 static_assert(trackerSongSharedResource(108)==0&&trackerSongSharedResource(255)==0);
 static_assert(trackerSongSharedResource(114)==-1&&trackerSongSharedResource(133)==-1);
 static_assert(trackerSongSharedResource(132)==1&&trackerSongSharedResource(155)==2&&trackerSongSharedResource(178)==3);
 static_assert(trackerSongSharedResource(231)==1&&trackerSongSharedResource(243)==2&&trackerSongSharedResource(248)==3);
 // Six independent lane addresses, unchanged legacy Op1 ranges and a
 // canonical chip switch target for every Pattern control.
 std::vector<int> laneIds;
 for(int chip=0;chip<2;++chip)for(int op=0;op<3;++op){
  const int enable=soundTrackerEnableId(chip!=0,op);
  assert(dualLocalControl(enable)&&soundTrackerControlOp(enable)==op);
  assert(soundTrackerCorrespondingChip(enable,chip==0)==soundTrackerEnableId(chip==0,op));
  laneIds.push_back(enable);
  for(int base:soundTrackerIds){const int id=soundTrackerOpId(base,chip!=0,op);
   assert(dualLocalControl(id)&&soundTrackerControlOp(id)==op);
   assert(soundTrackerCorrespondingChip(id,chip==0)==soundTrackerOpId(base,chip==0,op));
   assert(soundTrackerPatternId(id)==(base==soundTrackerPattern));
   laneIds.push_back(id);
  }
 }
 std::sort(laneIds.begin(),laneIds.end());assert(std::adjacent_find(laneIds.begin(),laneIds.end())==laneIds.end());
 for(int op=0;op<3;++op)assert(soundTrackerOperatorParameter(346,op)==346+op);
 for(const auto& param:trackerCatalog){if(param.synthIndex<=0)continue;for(int op=0;op<3;++op){
  const int id=soundTrackerOperatorParameter(param.synthIndex,op);assert(id>=2&&id<=369);
  if(op==0)assert(id==param.synthIndex);
 }}
 static_assert(soundTrackerOperatorParameter(22,2)==24);
 static_assert(soundTrackerOperatorParameter(313,2)==315);
 static_assert(soundTrackerOperatorParameter(316,1)==317);
 static_assert(soundTrackerOperatorParameter(227,1)==228);
 static_assert(soundTrackerOperatorParameter(133,2)==135);
 static_assert(soundTrackerOperatorParameter(108,2)==108);
 std::array<SoundTrackerLane,6> lanes{};
 for(int n=0;n<6;++n){lanes[n].snapshot=compiled.slots[17];lanes[n].clock.start(pattern);lanes[n].keys.noteOn(36+n,true,false);}
 std::array<int,6> counts{};
 for(int sample=0;sample<1000;++sample){
  if(sample==200){lanes[1].keys.noteOff(37);lanes[1].clock.stop();}
  for(int n=0;n<6;++n)if(lanes[n].clock.transport.running){auto ev=lanes[n].clock.tick(pattern,1000,60+20*n,true);if(ev.startStep>=0)++counts[n];}
 }
 assert(!lanes[1].clock.transport.running&&lanes[1].keys.root==-1);
 for(int n:{0,2,3,4,5})assert(lanes[n].clock.transport.running&&lanes[n].keys.root==36+n);
 assert(counts[5]>counts[0]&&counts[2]>counts[1]);
 // Lazy transport control access must match eager reads with tempo/loop
 // automation changing every sample, including noninteger step durations.
 SoundTrackerClock eager,lazy;int reads=0,stepsRead=0;
 eager.start(pattern);lazy.start(pattern);
 for(int i=0;i<80000;++i){
  if(!eager.transport.running){eager.start(pattern);lazy.start(pattern);}
  const double bpm=60.+double(i%211)*.75;
  const bool loop=(i/537)%5!=0;
  const auto a=eager.tick(pattern,4410.,bpm,loop);
  const auto b=lazy.tickWithControls(pattern,4410.,[&]{++reads;return bpm;},[&]{++stepsRead;return loop;});
  const auto& x=eager.transport;const auto& y=lazy.transport;
  assert(a.startStep==b.startStep&&a.gateOff==b.gateOff&&a.finished==b.finished);
  assert(x.running==y.running&&x.currentStep==y.currentStep&&x.nextStep==y.nextStep&&x.repeatIndex==y.repeatIndex&&x.stepLength==y.stepLength&&x.stepRemaining==y.stepRemaining&&x.gateRemaining==y.gateRemaining);
  assert(eager.transpose(pattern)==lazy.transpose(pattern));
  if(a.startStep>=0){eager.transport.gateFor(x.stepLength*.7,false);lazy.transport.gateFor(y.stepLength*.7,false);}
 }
 assert(reads==stepsRead&&reads<80000/10);
 std::cout<<"Tracker transport: 80000 identical samples, "<<reads<<" tempo reads\n";
 std::cout<<"OK: Tracker MIDI keys, retrigger/legato, sustain, repeat timing, loop, immutable bank and original Pattern parameter IDs\n";
}
