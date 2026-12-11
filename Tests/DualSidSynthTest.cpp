#include "../Source/DualSidSynth.h"
#undef NDEBUG
#include <cassert>
#include <cmath>
#include <iostream>
using namespace biscot;
int main(){
 static_assert(dualControls[0].initial==0);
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
 static_assert(!dualCopiesParameter(2)&&!dualCopiesParameter(3)&&!dualCopiesParameter(265)&&!dualCopiesParameter(273));
 static_assert(dualCopiesParameter(5)&&dualCopiesParameter(108)&&dualCopiesParameter(295));
 assert((dualSidPan(.25f,.75f,-100)==std::array<float,2>{1.f,0.f}));
 assert((dualSidPan(.25f,.75f,0)==std::array<float,2>{.25f,.75f}));
 assert((dualSidPan(.25f,.75f,100)==std::array<float,2>{0.f,1.f}));
 for(int p=-100;p<=100;++p){auto v=dualSidPan(.125f,-.3f,float(p));assert(std::abs(v[0]+v[1]-(.125f-.3f))<1e-6f);}
 DualSidChord chord;
 for(int i=0;i<6;++i){auto a=chord.noteOn(60+i);assert(a.slot==i&&a.stolen==-1);assert(DualSidChord::chip(a.slot)==i%2);assert(DualSidChord::channel(a.slot)==i/2+1);}
 auto a=chord.noteOn(66);assert(a.slot==0&&a.stolen==60);assert(chord.noteOff(60)==-1);
 assert(chord.noteOff(63)==3);a=chord.noteOn(72);assert(a.slot==3&&a.stolen==-1);
 chord.clear();a=chord.noteOn(60);assert(a.slot==0);a=chord.noteOn(60);assert(a.slot==1);assert(chord.noteOff(60)==1);assert(chord.noteOff(60)==0);assert(chord.noteOff(60)==-1);
 std::cout<<"OK dual SID defaults, field pan, six-slot allocation, stealing and duplicate releases\n";
}
