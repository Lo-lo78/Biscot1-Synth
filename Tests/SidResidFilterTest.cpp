// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../Source/SidResidFilter.h"
#include "../Source/SidFilterCore.h"
#include "../Source/SidPlayerParameters.h"
#include "../Source/SidTrace.h"
#include <cmath>
#include <iostream>
#include <random>
#include <stdexcept>
using namespace biscot;
static void check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
int main() try {
 static_assert(sidChipParameter(sidFilterEngineIndex,2)==167);
 static_assert(sidBaseParameter(166)==165&&sidIsMixParameter(167));
 static_assert(sidPlayerParameters[165].initial==1&&sidStoredFilterDefault(165,true)==0);
 SidResidFilter a,b;a.prepare();b.prepare();
 std::mt19937 rng(249);
 for(bool model:{false,true}){
  double energies[6]{};
  for(unsigned e=1;e<=5;++e){
   a.reset();double energy=0.;
   for(int n=0;n<8192;++n){const double x=std::sin(n*6.283185307179586*880/48000.);const auto y=a.process(x,650,9,48000,985248,model,e,1,true,false,false);check(std::isfinite(y),"nonfinite LP");if(n>4096)energy+=y*y;}
   check(energy>.01,"LP silent");energies[e]=energy;
   const auto state=a.snapshot();b.restore(state);
   for(int n=0;n<512;++n){const double x=std::sin(n*.31);const auto p=a.process(x,850,12,48000,985248,model,e,1,true,true,true);const auto q=b.process(x,850,12,48000,985248,model,e,1,true,true,true);check(p==q,"checkpoint must restore exact filter state");}
   for(unsigned voices=0;voices<=3;++voices)for(int n=0;n<20000;++n){const double x=double(int(rng()%2401)-1200)/100.;const auto y=a.process(x,rng()%2048,rng()%16,48000,985248,model,e,voices,true,true,true);check(std::isfinite(y),"overdrive nonfinite");}
  }
  check(std::abs(energies[2]-energies[3])>.001,"curve choice has no effect");
  std::cout<<(model?"6581":"8580")<<": five curves, state restore and high-drive stress OK\n";
 }
 // Verify actual register-driven filter and trace encoding/decoding, not just wrapper math.
 auto chip=std::make_unique<SidRegisterSynth>();chip->prepare(985248.,48000.);chip->setModel(false);chip->setFilterEngine(1);
 chip->write(0,0x68);chip->write(1,0x1d);chip->write(5,0);chip->write(6,0xf0);chip->write(4,0x21);chip->write(21,3);chip->write(22,100);chip->write(23,0xa1);chip->write(24,0x1f);
 chip->clockFrame(50000,[](const auto&){});SidTrace t;t.initial=chip->snapshot();t.cycles=100;
 auto data=encodeSidTrace(t);auto decoded=decodeSidTrace(data.data(),data.size());check(decoded&&decoded->initial.residFilter==t.initial.residFilter,"BST4 round trip");
 std::vector<SidAudioFrame> x,y;chip->clockFrame(5000,[&](auto v){x.push_back(v);});chip->restoreSnapshot(decoded->initial);chip->clockFrame(5000,[&](auto v){y.push_back(v);});check(x==y,"register filter trace resume");
 return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
