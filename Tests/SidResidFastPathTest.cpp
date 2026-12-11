// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../Source/SidResidFilter.h"
#include "FilterModelConfig6581.h"
#include <bit>
#include <cstdint>
#include <iostream>
#include <random>
#include <stdexcept>
using namespace biscot;
static void check(bool b,const char* s){if(!b)throw std::runtime_error(s);}
int main() try {
 auto& cfg=*reSIDfp::FilterModelConfig6581::getInstance();
 check(cfg.biscotDefaultRange(),"default range");
 check(cfg.biscotDefaultSnakeFactor()==cfg.getNormalizedCurrentFactor<13>(cfg.getWL_snake()),"snake constant");
 for(int i=0;i<65536;++i)check(cfg.biscotDefaultVcrIds()[i]==cfg.getVcr_n_Ids_term(i),"VCR table rounding");
 for(bool old:{false,true})for(unsigned engine=1;engine<=5;++engine){
  SidResidFilter fast,ref;fast.prepare();ref.prepare();std::mt19937 rng(815);
  constexpr double clock=960000.;
  for(unsigned i=0;i<14000;++i){
   const bool stable=i%5000<3500;
   const double x=stable?.125:double(int(rng()%2401)-1200)/100.;
   const double fc=stable?512.:double(rng()%2048),res=stable?7.:double(rng()%16);
   const unsigned routed=stable?1:rng()%4,mode=stable?7:1+rng()%7;
   const unsigned clocks=i%3==0?10:20;
   const double rate=clock/clocks;
   const auto a=fast.process(x,fc,res,rate,clock,old,engine,routed,mode&1,mode&2,mode&4);
   // Restoring the numerical state clears the derived fixed-point memo.
   // Each reference clock must evaluate the circuit, even at equilibrium.
   double b=0.;for(unsigned j=0;j<clocks;++j){ref.restore(ref.snapshot());b=ref.process(x,fc,res,clock,clock,old,engine,routed,mode&1,mode&2,mode&4);}
   check(std::bit_cast<uint64_t>(a)==std::bit_cast<uint64_t>(b),"filter output differs from single-clock reference");
   check(fast.snapshot()==ref.snapshot(),"filter state differs from single-clock reference");
   if(i%1279==0){auto state=fast.snapshot();fast.restore(state);ref.restore(state);}
  }
  std::cout<<(old?"6581":"8580")<<" curve "<<engine<<": cycle-exact fixed point and snapshots OK\n";
 }
 cfg.setFilterRange(.25);check(!cfg.biscotDefaultRange(),"non-default range fallback");
 cfg.setFilterRange(.75);check(!cfg.biscotDefaultRange(),"non-default range fallback 2");
 return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
