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
// Coherent small-signal measurement, with settling time, independent of state format.
static double response(unsigned e,double sr,double reg,double res,double hz,bool lp,bool model=false){
 SidFilterCore f;const int n=std::max(2048,int(16*sr/hz));double a=0,b=0;
 for(int i=0;i<2*n;++i){const double phase=2*SidFilterCore::pi*hz*i/sr;
  const double y=f.process(.04*std::sin(phase),reg,res,sr,model,lp,!lp,false,1.,1.,1.,0.,e==sidBiscotWarm8580);
  if(i>=n){a+=y*std::sin(phase);b+=y*std::cos(phase);}}
 return std::hypot(a,b)/(.02*n);
}
int main() try {
 static_assert(sidChipParameter(sidFilterEngineIndex,2)==167);
 static_assert(sidBaseParameter(166)==165&&sidIsMixParameter(167));
 static_assert(sidPlayerParameters[165].initial==1&&sidStoredFilterDefault(165,true)==0);
 static_assert(sidPlayerParameters[165].max==6&&sidPlayerParameters[166].max==6&&sidPlayerParameters[167].max==6);
 static_assert(!sidUsesResidFilter(0)&&sidUsesResidFilter(1)&&sidUsesResidFilter(5)&&!sidUsesResidFilter(6));
 // The measured reSIDfp Default BP centres are ~7 Hz per register.
 // Check both Biscot engines over rates, including at the upper end of the range.
 for(double sr:{44100.,48000.,88200.,96000.,192000.})for(unsigned engine:{0u,sidBiscotWarm8580}){
  for(double reg:{128.,512.,1024.,2047.}){
   const double target=reg*7.,on=response(engine,sr,reg,15,target,false);
   check(on>response(engine,sr,reg,15,target*.8,false)&&on>response(engine,sr,reg,15,target*1.2,false),"calibrated BP centre");
  }
  const double low=response(engine,sr,512,15,100,true),hi=response(engine,sr,512,15,8000,true);
  check(low>1.15&&hi<low,"warm LF body and LP attenuation");
  if(engine==sidBiscotWarm8580){
   const double higher=response(engine,sr,512,15,16000,true);
   check(20*std::log10(hi/higher)>10.,"Warm LP must not leak a BP tail");
   check(hi<response(0,sr,512,15,8000,true),"Warm LP closes more than original");
   SidFilterCore stress;for(int n=0;n<20000;++n){const double x=3.*std::sin(n*.31);const auto y=stress.process(x,(n*61)%2048,n%16,sr,false,true,true,true,4.,4.,4.,1.,true);check(std::isfinite(y)&&std::abs(y)<1000.,"Warm rapid-modulation stability");}
   for(int mode=1;mode<=7;++mode){SidFilterCore mute;for(int n=0;n<256;++n)check(mute.process(.3,512,15,sr,false,mode&1,mode&2,mode&4,0.,0.,0.,0.,true)==0.,"Warm independent gain mute");}
  }
 }
 std::cout<<"Biscot 8580: calibrated centres, LP closure, warm low end and rapid modulation at five sample rates OK\n";
 // Darker reference centres measured using the bundled analog model.
 check(SidFilterCore::cutoff6581(0)>150.&&SidFilterCore::cutoff6581(0)<300.,"6581 retains a nonzero floor");
 check(SidFilterCore::cutoff6581(512)<1000.&&SidFilterCore::cutoff6581(1024)<6500.,"6581 darker midrange");
 check(SidFilterCore::cutoff6581(2047)>15000.&&SidFilterCore::cutoff6581(2047)<18000.,"6581 full open reference");
 for(double sr:{44100.,48000.,96000.,192000.})for(double reg:{0.,128.,256.,512.,1024.,1536.,2047.}){
  const double target=std::min(SidFilterCore::cutoff6581(reg),sr*.42);
  const double centre=response(0,sr,reg,15,target,false,true);
  check(centre>response(0,sr,reg,15,target*.7,false,true),"6581 BP centre below target");
  if(target*1.25<sr*.48)check(centre>response(0,sr,reg,15,target*1.25,false,true),"6581 BP centre above target");
  check(response(0,sr,reg,15,target,false,true)==response(sidBiscotWarm8580,sr,reg,15,target,false,true),"Warm selection retains Dirtier topology on 6581");
 }
 std::cout<<"Biscot 6581: nonzero minimum and calibrated BP centres at four rates OK\n";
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
 auto data=encodeSidTrace(t);auto decoded=decodeSidTrace(data.data(),data.size());check(decoded&&decoded->initial.residFilter==t.initial.residFilter,"BST6 reSIDfp round trip");
 std::vector<SidAudioFrame> x,y;chip->clockFrame(5000,[&](auto v){x.push_back(v);});chip->restoreSnapshot(decoded->initial);chip->clockFrame(5000,[&](auto v){y.push_back(v);});check(x==y,"register filter trace resume");
 // Warm state is serialized explicitly and must survive an exact seek/loop.
 for(double sr:{44100.,48000.,96000.,192000.}){
  chip->prepare(985248.,sr);chip->setModel(false);chip->setFilterEngine(sidBiscotWarm8580);
  chip->write(0,0x68);chip->write(1,0x1d);chip->write(5,0);chip->write(6,0xf0);chip->write(4,0x21);chip->write(21,3);chip->write(22,100);chip->write(23,0xa1);chip->write(24,0x1f);
  chip->clockFrame(50000,[](const auto&){});t.initial=chip->snapshot();t.cycles=100;
  auto encoded=encodeSidTrace(t);auto restored=decodeSidTrace(encoded.data(),encoded.size());check(restored&&restored->initial.filterEngine==6&&restored->initial.filter==t.initial.filter,"Warm engine and state in trace");
  x.clear();y.clear();chip->clockFrame(5000,[&](auto v){x.push_back(v);});chip->restoreSnapshot(restored->initial);chip->clockFrame(5000,[&](auto v){y.push_back(v);});check(x==y,"Warm exact checkpoint continuation");
  chip->setFilterEngine(0);chip->restoreSnapshot(restored->initial);check(chip->snapshot().filter==std::array<double,8>{},"Never restore TPT history into Euler engine");
 }
 std::cout<<"Warm trace/checkpoint restore and cross-engine safety OK\n";
 return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
