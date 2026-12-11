#include "../Source/SidLiveParamAccess.h"
#include <bit>
#include <cstdlib>
#include <iostream>
using namespace biscot;
static void check(bool b,const char* why){if(!b){std::cerr<<why<<'\n';std::exit(1);}}
static bool exact(float a,float b){return std::bit_cast<uint32_t>(a)==std::bit_cast<uint32_t>(b);}
int main(){
 std::array<std::atomic<float>,313> first{},second{};
 std::array<std::atomic<float>*,313> a{},b{};
 for(const auto& d:catalog){if(isDigiLocalParameter(d.index))continue;
  a[d.index]=&first[d.index]; b[d.index]=dualCopiesParameter(d.index)?&second[d.index]:a[d.index];
 }
 // Distinct chip banks, live updates every sample, all relevant IDs, and
 // the legacy dual MIDI/routing substitutions before ordinary reads.
 for(int frame=0;frame<256;++frame){
  for(const auto& d:catalog){if(isDigiLocalParameter(d.index))continue;
   first[d.index].store(float(frame+d.index)*.03125f,std::memory_order_relaxed);
   second[d.index].store(-float(frame+d.index)*.0625f,std::memory_order_relaxed);
  }
  first[3].store(float(frame%3));first[230].store(float((frame/3)%2));
  const int mode=(frame/7)%3;const bool master=(frame/11)%2;
  for(int id=2;id<=312;++id){if(isDigiLocalParameter(id))continue;
   const auto legacy=[&](auto& bank,bool dual){
    if(dual&&id==3)return float(mode);
    if(dual&&(id==2||(id>=265&&id<=268)))return 0.f;
    return bank[id]?bank[id]->load(std::memory_order_relaxed):0.f;
   };
   check(exact(readLiveSynthParam<SynthParamPath::single>(a,id,mode),legacy(a,false)),"single read differs");
   check(exact(readLiveSynthParam<SynthParamPath::dual>(a,id,mode),legacy(a,true)),"dual SID1 differs");
   check(exact(readLiveSynthParam<SynthParamPath::dual>(b,id,mode),legacy(b,true)),"dual SID2 differs");
  }
  const bool singleShare=liveSynthChordMaster<SynthParamPath::single>(a,mode,master);
  const bool dualShare=liveSynthChordMaster<SynthParamPath::dual>(b,mode,master);
  check(singleShare==chordMasterEnabled(frame%3,first[230].load()>.5f),"single chord sharing differs");
  check(dualShare==dualChordSharing(mode,master),"dual chord sharing differs");
  for(int base:{16,31,34,37,40,43,46,249})for(int op=0;op<3;++op){
   const int singleIndex=base+(singleShare?0:op),dualIndex=base+(dualShare?0:op);
   check(exact(readLiveSynthParam<SynthParamPath::single>(a,singleIndex,mode),a[singleIndex]->load()),"single shared parameter differs");
   check(exact(readLiveSynthParam<SynthParamPath::dual>(b,dualIndex,mode),b[dualIndex]->load()),"dual shared parameter differs");
  }
 }
 a[16]=nullptr;check(readLiveSynthParam<SynthParamPath::single>(a,16,0)==0.f,"null fallback");
 std::cout<<"Live Single/Dual SID parameter reads, sample updates, independent banks and Chord sharing passed\n";
}
