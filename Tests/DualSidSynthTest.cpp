#include "../Source/DualSidSynth.h"
#include "../Source/SidMidiNoteState.h"
#undef NDEBUG
#include <cassert>
#include <cmath>
#include <iostream>
using namespace biscot;
int main(){
 static_assert(dualControls[0].initial==0);
 static_assert(dualSharedMode(-1)==0&&dualSharedMode(0)==0&&dualSharedMode(1)==1&&dualSharedMode(2)==2&&dualSharedMode(3)==2);
 // The first drift draw differs from the first note, even after Full Reset.
 auto draw=[](uint32_t x){x^=x<<13;x^=x>>17;x^=x<<5;return x&0xffffffu;};
 for(int op=0;op<3;++op){
  const auto a=liveSynthVoiceSeed(op,false),b=liveSynthVoiceSeed(op,true);
  assert(a==(0x12345678u^(uint32_t(op)*0x9e3779b9u)));
  assert(a!=0&&b!=0&&draw(a)!=draw(b));
 }

 static_assert(dualControls[2].initial==1&&dualControls[3].initial==1);
 static_assert(dualControls[6].initial==-100&&dualControls[7].initial==100);
 static_assert(dualControls[8].initial==1&&dualControls[9].initial==1);
 static_assert(dualLocalControl(dualChordMaster1)&&dualLocalControl(dualChordMaster2));
 static_assert(!dualChordSharing(0,true)&&dualChordSharing(1,true)&&dualChordSharing(2,true));
 static_assert(!dualChordSharing(1,false)&&!dualChordSharing(2,false));
 static_assert(!synthChordNormalization(0,false)&&synthChordNormalization(1,false)&&!synthChordNormalization(2,false));
 static_assert(synthChordNormalization(1,true)&&synthChordNormalization(2,true));
 // A factory patch has Op1 at unity and Op2/3 muted; both chips now
 // use Op1's level by default in Chord 6, without altering saved levels.
 for(int chip=0;chip<2;++chip)for(int op=0;op<3;++op){
  const bool master=dualControls[8+chip].initial>.5f;
  const auto index=16+(dualChordSharing(2,master)?0:op);
  assert(catalog[size_t(index-2)].initial==1.f);
 }
 assert(catalog[17-2].initial==0.f&&catalog[18-2].initial==0.f);
 // Same Chord mode, separate note stacks: three notes on each chip.
 std::array<SidMidiNoteState,2> engines{};
 for(int note=0;note<3;++note)for(auto& engine:engines){
  const auto event=engine.noteOn(dualSharedMode(1),1,60+note,false);
  for(int op=0;op<3;++op)assert(event.trigger[size_t(op)]==(op==note));
 }
 for(auto& engine:engines)for(int op=0;op<3;++op)assert(engine.voices[size_t(op)].top()==60+op);

 static_assert(!dualCopiesParameter(2)&&!dualCopiesParameter(3)&&!dualCopiesParameter(265)&&!dualCopiesParameter(273));
 static_assert(dualCopiesParameter(5)&&dualCopiesParameter(108)&&dualCopiesParameter(295));
 for(int i=313;i<=318;++i){assert(dualCopiesParameter(i)&&dualSecondParameter(dualSecondBase+i));assert(catalog[size_t(i-2)].initial==0.f);}
 assert((dualSidPan(.25f,.75f,-100)==std::array<float,2>{1.f,0.f}));
 assert((dualSidPan(.25f,.75f,0)==std::array<float,2>{.25f,.75f}));
 assert((dualSidPan(.25f,.75f,100)==std::array<float,2>{0.f,1.f}));
 for(int p=-100;p<=100;++p){auto v=dualSidPan(.125f,-.3f,float(p));assert(std::abs(v[0]+v[1]-(.125f-.3f))<1e-6f);}
 // The same mode-specific parameter IDs select the grid rows and the DSP inputs.
 for(int mode=0;mode<=2;++mode)for(int chip=0;chip<2;++chip){
  const auto id=dualPanParameter(mode,chip);
  assert(dualPanControl(id)&&dualLocalControl(id));
  const auto initial=dualControls[size_t(id-dualConfig)].initial;
  assert(initial==(mode==2?0.f:(chip==0?-100.f:100.f)));
  if(mode==2){const auto stereo=dualSidPan(.25f,.25f,initial);assert(stereo[0]==stereo[1]);}
 }
 static_assert(dualPanControl(dualPan1)&&dualPanControl(dualPan2)&&dualPanControl(dualChordPan1)&&dualPanControl(dualChordPan2)&&!dualPanControl(dualMode1));
 static_assert(dualPanSteps==std::array<double,5>{1.,2.,5.,10.,20.});
 for(int i=0;i<5;++i){assert(nextDualPanStep(i,1)==std::min(i+1,4));assert(nextDualPanStep(i,-1)==std::max(i-1,0));}
 DualSidChord chord;
 for(int i=0;i<6;++i){auto a=chord.noteOn(60+i);assert(a.slot==i&&a.stolen==-1);assert(DualSidChord::chip(a.slot)==i%2);assert(DualSidChord::channel(a.slot)==i/2+1);}
 auto a=chord.noteOn(66);assert(a.slot==0&&a.stolen==60);assert(chord.noteOff(60)==-1);
 assert(chord.noteOff(63)==3);a=chord.noteOn(72);assert(a.slot==3&&a.stolen==-1);
 chord.clear();a=chord.noteOn(60);assert(a.slot==0);a=chord.noteOn(60);assert(a.slot==1);assert(chord.noteOff(60)==1);assert(chord.noteOff(60)==0);assert(chord.noteOff(60)==-1);
 std::cout<<"OK dual SID defaults, field pan, six-slot allocation, stealing and duplicate releases\n";
}
