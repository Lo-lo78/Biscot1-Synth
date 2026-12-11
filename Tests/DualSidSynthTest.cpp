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
