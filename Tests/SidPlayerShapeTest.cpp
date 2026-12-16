#include "../Source/SidTrace.h"
#include "../Source/SidPlayerParameters.h"
#include "../Source/SidSliceAutomation.h"
#include "../Source/TrackerC64Catalog.h"
#include "../Source/SidFragmentControls.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <iostream>
#include <set>
namespace biscot {
struct SidPlayerOscillatorTestAccess {
 static unsigned mask(const SidRegisterSynth& s,unsigned i){return s.audioWaveMask(i);}
 static double width(const SidRegisterSynth& s,unsigned i){return s.audioPulseWidth(i);}
 static double pan(const SidRegisterSynth& s,unsigned i){return s.voicePan(i);}
 static double ref(const SidRegisterSynth& s,unsigned i){return s.oscillatorReference(i);}
 static double fast(const SidRegisterSynth& s,unsigned i){return s.oscillator(i);}
};
}
using namespace biscot;
using A=SidPlayerOscillatorTestAccess;
int main(){
 std::set<std::string_view> ids;for(const auto& d:sidPlayerParameters)assert(ids.insert(d.id).second);
 for(unsigned c=0;c<sidMaxChips;++c)for(size_t b=sidShapeFirst;b<sidShapeFirst+sidShapeStride;++b){auto i=sidChipParameter(b,c);assert(sidBaseParameter(i)==b&&sidSliceEligible(i)&&!sidIsNoisePitch(i)&&!sidIsFilterEngine(i));assert(sidAuditionValue(i,sidPlayerParameters[i].min,true)==sidPlayerParameters[i].initial);assert(sidPlayerParameters[i].initial==sidPlayerParameters[b].initial);}
 assert(sidSliceDiscrete(sidShapeIndex(0,1)));assert(!sidSliceDiscrete(sidShapeIndex(0,2)));assert(sidSliceDiscrete(sidShapeIndex(0,3)));
 // Every physical chip and operator has fifteen unique selectors, with
 // stable old IDs, discrete slice automation and neutral Original audition.
 for(unsigned c=0;c<sidMaxChips;++c)for(unsigned op=0;op<3;++op){
  std::set<size_t> seen;
  std::array<float,sidPlayerParameters.size()> mix{};
  for(unsigned m=1;m<16;++m){const auto b=sidWaveReplaceIndex(op,m),i=sidChipParameter(b,c);
   assert(seen.insert(i).second&&sidBaseParameter(i)==b&&sidSliceEligible(i)&&sidSliceDiscrete(i));
   assert(!sidIsNoisePitch(i)&&!sidIsFilterEngine(i)&&sidPlayerParameters[i].page==int(op+2));
   assert(sidPlayerParameters[i].initial==0&&sidAuditionValue(i,15,true)==0);
   assert(sidPlayerParameters[i].max==15);mix[i]=float(16-m);
  }
  const auto mapped=sidVoiceWaveReplacements(op,[&](size_t b){return mix[sidChipParameter(b,c)];});
  for(unsigned m=1;m<16;++m)assert(mapped[m]==16-m);
 }
 // TEST32.30: all 720 selectors use signed raw values and discrete automation.
 unsigned noneControls=0;
 for(size_t i=0;i<sidPlayerParameters.size();++i){const auto& d=sidPlayerParameters[i];if(!sidIsWaveChoice(d))continue;
  ++noneControls;assert(d.min==-1&&d.max==15&&d.initial==0&&d.step==1);
  assert(std::string_view(sidPlayerChoices(d)).starts_with("None|Original SID|Triangle|"));
  assert(sidSliceDiscrete(i)&&sidAuditionValue(i,-1,true)==0&&sidAuditionValue(i,-1,false)==-1);
  std::vector<SidSliceLane> lanes;sidPutSliceLane(lanes,{i,-1,15,3});
  assert(lanes.size()==1&&lanes[0].curve==0&&sidSliceLaneValue(lanes[0],.999)==-1&&sidSliceLaneValue(lanes[0],1.)==15);
 }
 assert(noneControls==720&&std::string_view(sidWaveChoiceName(-1))=="None"&&std::string_view(sidWaveChoiceName(0))=="Original SID"&&std::string_view(sidWaveChoiceName(15))=="All");
 for(unsigned c=0;c<sidMaxChips;++c)for(unsigned op=0;op<3;++op){
  std::array<float,sidPlayerParameters.size()> mix{};
  for(unsigned mask=1;mask<16;++mask){mix.fill(0);mix[sidChipParameter(sidWaveReplaceIndex(op,mask),c)]=-1;
   const auto map=sidVoiceWaveReplacements(op,[&](size_t b){return mix[sidChipParameter(b,c)];});
   for(unsigned m=0;m<16;++m)assert(sidReplaceWave(m,map)==(m==mask?16:m));
  }
 }
 assert(sidWaveReplaceIndex(0,1)==sidShapeIndex(0,3));
 assert(sidWaveReplaceIndex(0,2)==sidShapeIndex(0,4));
 assert(sidWaveReplaceIndex(0,4)==sidShapeIndex(0,5));
 assert(sidWaveReplaceIndex(0,8)==sidShapeIndex(0,6));
 SidWaveReplacementMap replacements{};replacements[1]=4;replacements[2]=8;replacements[8]=1;
 for(unsigned m=0;m<16;++m){assert(sidReplaceWave(m,replacements)==(replacements[m]?replacements[m]:m));assert(sidReplaceWave(m,{})==m);}
 // Exhaust all 15 x 15 replacements plus Original; all other source masks unchanged.
 for(unsigned source=1;source<16;++source)for(unsigned target=0;target<16;++target){
  SidWaveReplacementMap map{};map[source]=target;
  for(unsigned m=0;m<16;++m)assert(sidReplaceWave(m,map)==(m==source&&target?target:m));
 }
 assert(sidScaleRegister(200.,1023.5,1.)==200.);assert(sidScaleRegister(200.,1023.5,0.)==1023.5);assert(sidScaleRegister(200.,1023.5,-1.)==1847.);
 auto ptr=std::make_unique<SidRegisterSynth>();auto& s=*ptr;s.prepare(985248.,48000.);
 const auto tune=[&](unsigned op,unsigned f){s.write(op*7,f&255);s.write(op*7+1,f>>8);};
 tune(0,1000);s.write(2,0);s.write(3,4);s.write(4,0x21);s.setVoiceShape(0,0.,1.,0,replacements);
 assert(A::mask(s,0)==8&&A::width(s,0)==.5);assert(A::mask(s,1)==0);
 const double start=A::pan(s,0);tune(0,16000);assert(A::pan(s,0)==start);
 s.setVoiceShape(0,-1.,1.,1,replacements);assert(A::width(s,0)==.75&&A::pan(s,0)>start);
 s.setVoiceShape(0,2.,1.,2,replacements);assert(A::width(s,0)==0.);const auto held=A::pan(s,0);s.write(4,0x20);tune(0,500);assert(A::pan(s,0)==held);
 const auto snap=s.snapshot();assert(snap.gatePitch[0]==1000&&snap.heldPitch[0]==16000);
 SidTrace trace;trace.cycles=100;trace.initial=snap;auto bytes=encodeSidTrace(trace);auto loaded=decodeSidTrace(bytes.data(),bytes.size());assert(loaded&&loaded->initial.hasPanPitchState&&loaded->initial.gatePitch==snap.gatePitch&&loaded->initial.heldPitch==snap.heldPitch&&encodeSidTrace(*loaded)==bytes);
 s.reset();s.restoreSnapshot(loaded->initial);assert(A::pan(s,0)==held);
 // Both earlier trace variants remain readable without new latch fields.
 trace.initial.hasPanPitchState=false;for(auto position:{SidChipPosition::legacy,SidChipPosition::right}){trace.authorPosition=position;auto old=encodeSidTrace(trace);auto v=decodeSidTrace(old.data(),old.size());assert(v&&v->authorPosition==position&&!v->initial.hasPanPitchState&&encodeSidTrace(*v)==old);}
 s.setVoiceShape(0,1.,-1.,2,replacements);assert(A::pan(s,0)==-held);
 s.setVoice(0,1.,false,0.,1.,2);assert(A::mask(s,0)==2);s.setVoice(0,1.,false);s.write(4,0x49);assert(A::mask(s,0)==4);
 tune(2,14000);s.write(16,123);s.write(17,4);s.write(18,0x41);s.clockSilent(1000);auto original=s.read(27);SidWaveReplacementMap op3{};op3[1]=8;op3[2]=1;op3[4]=2;op3[8]=4;s.setVoiceShape(2,-2.,1.,1,op3);assert(s.read(27)==original&&A::mask(s,2)==2);
 s.setVoiceShape(2,1.,0.,0,{});assert(A::mask(s,2)==4&&A::fast(s,2)==A::ref(s,2));
 // Verify actual oscillator mask selection and the non-chaining semantics.
 replacements[5]=2;s.setVoiceShape(0,1.,0.,0,replacements);
 for(unsigned m=0;m<16;++m){s.write(4,std::uint8_t((m<<4)|1));assert(A::mask(s,0)==sidReplaceWave(m,replacements));assert(A::fast(s,0)==A::ref(s,0));}
 s.write(4,0x51);assert(A::mask(s,0)==2); // Triangle+Pulse -> Saw, NOT Noise.
 s.write(4,0x61);assert(A::mask(s,0)==6); // Saw+Pulse still Original.
 replacements[5]=0;s.setVoiceShape(0,1.,0.,0,replacements);s.write(4,0x51);assert(A::mask(s,0)==5);
 s.setVoiceShape(0,1.,0.,0,{});assert(A::mask(s,0)==5);
 SidWaveReplacementMap silence{};silence[5]=16;s.setVoiceShape(0,1.,0.,0,silence);
 assert(A::mask(s,0)==16&&A::fast(s,0)==0&&A::ref(s,0)==0);
 s.write(4,0x21);assert(A::mask(s,0)==2);s.clockSilent(1000);assert(A::fast(s,0)==A::ref(s,0));
 s.write(4,0x49);assert(A::mask(s,0)==4);
 // The new waveform levels must be independent of original chip registers.
 for(unsigned c=0;c<sidMaxChips;++c)for(unsigned op=0;op<3;++op)for(unsigned f=0;f<sidVolumeMasks.size();++f){
  const auto base=sidWaveVolumeIndex(op,f),idx=sidChipParameter(base,c);
  assert(sidBaseParameter(idx)==base&&sidSliceEligible(idx)&&!sidSliceDiscrete(idx));
  assert(sidPlayerParameters[idx].min==-60&&sidPlayerParameters[idx].max==0&&sidPlayerParameters[idx].initial==0);
  assert(sidAuditionValue(idx,-20,true)==0);
  auto gains=sidPlayerWaveVolumes(op,[&](size_t j){return j==base?-20.:0.;});
  for(unsigned mask=0;mask<8;++mask)assert(std::abs(gains[mask]-(mask==sidVolumeMasks[f]?.1:1.))<1e-12);
 }
 // Extended waveform values survive Player and Fragment automation and remain
 // excluded from the separate native hardware catalog (8 = Off).
 for(unsigned op=0;op<3;++op)for(unsigned mask=1;mask<16;++mask){
  const auto base=sidWaveReplaceIndex(op,mask);
  assert(fragmentBaseMix(base));
  for(unsigned c=0;c<sidMaxChips;++c){
   const auto idx=sidChipParameter(base,c);
   FragmentLaneSpec spec{};
   assert(fragmentLaneSpec(fragmentMixBase+int(idx),spec)&&spec.low==-1&&spec.high==15&&spec.discrete);
  }
 }
 assert(findTrackerParam(2004)->max==14&&c64tracker::parameter(2004)->max==8);
 assert(c64tracker::songCell(c64tracker::songCellOffset+2004)->max==8);
 for(int id=3060;id<=3066;++id)assert(findTrackerParam(id)&&!c64tracker::parameter(id));
 s.setVoice(0,1.,false);s.setVoiceShape(0,1.,0.,0,{});s.write(4,0x21);s.clockSilent(1000);
 const double before=A::fast(s,0);auto gains=unityWaveVolumeGains;gains[2]=.1;s.setWaveVolumes(0,gains);
 assert(std::abs(before)>1e-6&&std::abs(A::fast(s,0)-before*.1)<1e-12&&A::fast(s,0)==A::ref(s,0));
 s.setWaveVolumes(0,unityWaveVolumeGains);assert(A::fast(s,0)==before);
 std::cout<<"315 independent waveform controls; native tracker exclusion and oscillator gain passed\n";
 std::cout<<"720 signed waveform controls, discrete slice endpoints and exact selective None: OK\n";
 std::cout<<"OK: 495 append-only combined controls, 3840 exact source/target comparisons, oscillator masks, PWM depth, pan modes, raw OSC3 and trace state\n";
}
