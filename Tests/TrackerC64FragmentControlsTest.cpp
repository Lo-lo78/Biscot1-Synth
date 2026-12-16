#include "../Source/TrackerC64Song.h"
#include "../Source/TrackerSongParameters.h"
#include "../Source/SidFragmentControls.h"
#include <set>
#include <stdexcept>
#define CHECK(x) do { if(!(x)) throw std::runtime_error(#x); } while(false)
#include <iostream>
using namespace biscot;using namespace biscot::c64tracker;
int main(){Config c; c.bpm=120;auto bank=initialBank(); TrackerSong s;s.laneLengths={2,1,1};s.filterOwner=1;auto& step=s.atStep(0,0); CHECK(step.insert(24));step.values[24]=0;NativeFragmentBank clips;NativeFragmentVoice v;v.frames.resize(100);v.sourceClock=c.clock();v.sourceFrames=100;v.originalBpm=100;for(auto& f:v.frames){f[0]=0x00;f[1]=0x20;f[2]=0x00;f[3]=0x08;f[4]=0x41;f[5]=0x12;f[6]=0xa3;f[21]=1;f[22]=64;f[23]=0x91;f[24]=0x1f;}clips.emplace(0,v);
 auto play=[&](Config cfg){return compileSong(cfg,{&bank,&bank},{&s,&s},&clips);};
 auto checkRow=[&](double target){auto p=play(c);CHECK(p.rowFrames[0][1]==std::ceil(target-1e-8));};
 auto set=[&](int id,double n){if(!step.contains(id))CHECK(step.insert(id));step.values[id]=songClampValue(id,n);};
 checkRow(100);set(fragmentSync,1);checkRow(100./1.2);set(fragmentBpm,60);checkRow(50);set(fragmentBeats,4);checkRow(c.frameRate()*2);set(fragmentTempo,25);checkRow(c.frameRate()*2/1.25);set(fragmentVarispeed,100);checkRow(c.frameRate()*2/2.5);
 set(fragmentTempo,0);set(fragmentVarispeed,0);set(fragmentPwm,10);set(fragmentWave,2);set(fragmentCutoff,10);set(fragmentResonance,20);set(fragmentRing,2);set(songCellOffset+2008,7);set(fragmentFine,100);set(fragmentFilterMode,3);
 std::vector<Frame> frames; auto out=compileSong(c,{&bank,&bank},{&s,&s},&clips,&frames);std::array<unsigned,64> r{};for(auto w:frames.front())r[w.reg]=w.value;
 CHECK((r[0]|(r[1]<<8))==quantize(8192*std::exp2(1./12),65535));CHECK((r[2]|(r[3]<<8))==quantize(2048+409.5,4095));CHECK(r[4]==0x25);CHECK(r[5]==0x72);CHECK((r[21]|(r[22]<<3))==quantize(513+204.7,2047));CHECK((r[23]&0xf1)==0xc1);CHECK(r[24]==0x2f);
 for(auto p:fragmentCells){CHECK(songParam(p.id));CHECK(songDefaultValue(p.id)==p.initial);CHECK(songParameterAllowed(p.id));}
 // A saved subslice is evaluated using the same helper as MIDI playback.
 struct LocalClip {float transpose=0,fine=0;std::array<float,sidPlayerParameters.size()> mix{};std::array<bool,45> keyFixed{},keyAbsolute{},noiseFixed{};std::array<float,45> fixedNote{};SidFragmentLfoBank modulation{};std::array<SidFragmentEnvelopeBank,sidMaxChips> envelopes{};};
 LocalClip clip;SidFragmentSubslice region{0,2};fragmentPutLane(region,{1009,0,12,1});fragmentPutLane(region,{fragmentLfoId(0,14),0,.5f,1});
 CHECK(fragmentApplyRegionSound(clip,region,1));CHECK(std::abs(clip.transpose-6)<.01);CHECK(std::abs(clip.modulation[0].values[14]-.25)<.01);
 NativeFragmentModulationConfig modulation;modulation.lfo.values[1]=8;modulation.lfo.values[11]=12;modulation.lfo.values[14]=.4f;modulation.lfo.values[10]=.4f;
 auto& voice=clips.at(0);voice.addModulation(0,modulation);voice.addModulation(10,modulation);CHECK(voice.modulation.size()==1);CHECK(voice.modulationAt(99)==&voice.modulation[0].second);
 for(bool ntsc:{false,true}){auto cfg=c;cfg.ntsc=ntsc;std::vector<Frame> modFrames;compileSong(cfg,{&bank,&bank},{&s,&s},&clips,&modFrames);std::set<unsigned> pitch,pwm,cutoff;std::array<unsigned,64> state{};for(size_t n=0;n<std::min<size_t>(40,modFrames.size());++n){for(auto w:modFrames[n])state[w.reg]=w.value;pitch.insert(state[0]|(state[1]<<8));pwm.insert(state[2]|(state[3]<<8));cutoff.insert(state[21]|(state[22]<<3));}CHECK(pitch.size()>2);CHECK(pwm.size()>2);CHECK(cutoff.size()>2);}
 std::cout<<"Saved subslice curves and native fragment LFOs verified in PAL and NTSC\n";
 std::cout<<"Fragment tempo, beats, pitch, PWM, waveform, ADSR and filter verified\n";
}
