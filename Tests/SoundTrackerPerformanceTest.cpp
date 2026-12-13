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
 std::cout<<"OK: Tracker MIDI keys, retrigger/legato, sustain, repeat timing, loop, immutable bank and original Pattern parameter IDs\n";
}
