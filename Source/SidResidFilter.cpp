// SPDX-License-Identifier: AGPL-3.0-or-later
#include "SidResidFilter.h"
#include "Integrator6581.h"
#include "Integrator8580.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace biscot {
namespace {
using namespace reSIDfp;
// Share immutable measured op-amp tables and cutoff DACs across all chips,
// channels, fragments and seek machines. No coefficient allocation in render.
struct Tables {
 FilterModelConfig6581& old=*FilterModelConfig6581::getInstance();
 FilterModelConfig8580& modern=*FilterModelConfig8580::getInstance();
 std::array<std::unique_ptr<unsigned short[]>,6> dac;
 std::array<unsigned short,6> gate{};
 std::array<unsigned short,2048> cutoff8580{};
 double scale[2]{},voiceDC[2]{};int zero[2]{};
 Tables(){
  for(unsigned i=1;i<6;++i){dac[i].reset(old.getDAC(sidFilterCurvePositions[i]));
   gate[i]=modern.biscotNormalizedVoltage(modern.getVref()*(1.8-sidFilterCurvePositions[i]*.6)-modern.getVth());}
  for(unsigned i=0;i<2048;++i)cutoff8580[i]=modern.getNormalizedCurrentFactor<17>(.00615*(i?double(i):.5));
  for(unsigned i=0;i<2;++i){auto& m=config(i!=0);voiceDC[i]=m.biscotNormalizedVoice(0.);scale[i]=m.biscotNormalizedVoice(.5)-m.biscotNormalizedVoice(-.5);zero[i]=m.getOpampRev(32768);}
 }
 FilterModelConfig& config(bool model) noexcept {return model?static_cast<FilterModelConfig&>(old):static_cast<FilterModelConfig&>(modern);}
};
Tables& tables(){static Tables value;return value;}
constexpr int summerOffsets[]{0,2<<16,5<<16,9<<16,14<<16};
}
struct SidResidFilter::Impl {
 Tables& t=tables();
 Integrator6581 hOld{t.old},bOld{t.old};
 Integrator8580 hNew{t.modern},bNew{t.modern};
 unsigned engine=0;bool old=false;int fc=-1,hp=0,bp=0,lp=0;double phase=0.;
 // Derived, non-persistent memo: the entire circuit is at a proven fixed
 // point for this exact input, routing and resonance (cutoff/model/curve
 // changes invalidate it). No tolerance, no silent-amplitude heuristic.
 bool fixed=false;int fixedInput=0;unsigned fixedCount=0,fixedRes=0;
 void reset() noexcept {engine=0;fc=-1;hp=bp=lp=0;phase=0.;fixed=false;}
 void init(bool model,unsigned e) noexcept {
  old=model;engine=e;fc=-1;phase=0.;fixed=false;hp=bp=lp=t.zero[old];
  if(old){hOld.biscotRestore(hp,0);bOld.biscotRestore(hp,0);}
  else{hNew.biscotRestore(hp,0);bNew.biscotRestore(hp,0);}
 }
 void cutoff(int v) noexcept {
  if(fc==v)return;fc=v;fixed=false;
  if(old){hOld.setVw(t.dac[engine][v]);bOld.setVw(t.dac[engine][v]);}
  else{hNew.biscotSetCoefficients(t.gate[engine],t.cutoff8580[v]);bNew.biscotSetCoefficients(t.gate[engine],t.cutoff8580[v]);}
 }
};
SidResidFilter::SidResidFilter()=default;
SidResidFilter::~SidResidFilter()=default;
void SidResidFilter::prepare(){if(!impl)impl=std::make_unique<Impl>();reset();}
void SidResidFilter::reset() noexcept {if(impl)impl->reset();}
SidResidFilter::State SidResidFilter::snapshot() const noexcept {
 if(!impl||!impl->engine)return {};
 const auto& p=*impl;const Integrator& a=p.old?static_cast<const Integrator&>(p.hOld):static_cast<const Integrator&>(p.hNew);
 const Integrator& b=p.old?static_cast<const Integrator&>(p.bOld):static_cast<const Integrator&>(p.bNew);
 return {double(p.engine),double(p.old),double(a.biscotVx()),double(a.biscotVc()),double(b.biscotVx()),double(b.biscotVc()),double(p.hp),double(p.bp),double(p.lp),p.phase};
}
void SidResidFilter::restore(const State& s) noexcept {
 reset();if(!impl)return;for(auto v:s)if(!std::isfinite(v))return;
 if(s[0]<1||s[0]>5||s[1]<0||s[1]>1||s[9]<0||s[9]>=1)return;
 for(auto i:{2,4,6,7,8})if(s[i]<0||s[i]>65535)return;
 for(auto i:{3,5})if(s[i]<-1073741824.||s[i]>1073741823.)return;
 auto& p=*impl;p.init(s[1]!=0,unsigned(s[0]));p.hp=int(s[6]);p.bp=int(s[7]);p.lp=int(s[8]);p.phase=s[9];
 auto& m=p.t.config(p.old); // Reject corrupt capacitor states: vx must correspond to vc.
 if(int(s[2])!=m.getOpampRev((int(s[3])>>15)+32768)||int(s[4])!=m.getOpampRev((int(s[5])>>15)+32768)){reset();return;}
 Integrator& a=p.old?static_cast<Integrator&>(p.hOld):static_cast<Integrator&>(p.hNew);
 Integrator& b=p.old?static_cast<Integrator&>(p.bOld):static_cast<Integrator&>(p.bNew);
 a.biscotRestore(int(s[2]),int(s[3]));b.biscotRestore(int(s[4]),int(s[5]));
}
// Two channels with identical inputs and histories solve the same circuit.
// Compare the actual capacitor states, not merely the current pan setting.
bool SidResidFilter::sameState(const SidResidFilter& other) const noexcept {
 if(!impl||!other.impl)return false;
 const auto& a=*impl;const auto& b=*other.impl;
 if(a.engine!=b.engine)return false;
 if(!a.engine)return true; // process() initializes both on the next sample.
 if(a.old!=b.old||a.hp!=b.hp||a.bp!=b.bp||a.lp!=b.lp||a.phase!=b.phase)return false;
 const auto equal=[](const auto& x,const auto& y){return x.biscotVx()==y.biscotVx()&&x.biscotVc()==y.biscotVc();};
 return a.old?equal(a.hOld,b.hOld)&&equal(a.bOld,b.bOld):equal(a.hNew,b.hNew)&&equal(a.bNew,b.bNew);
}
void SidResidFilter::copyStateFrom(const SidResidFilter& other) noexcept {
 if(!impl||!other.impl)return;
 auto& a=*impl;const auto& b=*other.impl;
 if(!b.engine){a.reset();return;}
 if(a.engine!=b.engine||a.old!=b.old)a.init(b.old,b.engine);
 if(b.fc>=0)a.cutoff(b.fc);else a.fc=-1;
 a.hp=b.hp;a.bp=b.bp;a.lp=b.lp;a.phase=b.phase;
 a.fixed=b.fixed;a.fixedInput=b.fixedInput;a.fixedCount=b.fixedCount;a.fixedRes=b.fixedRes;
 const auto copy=[](auto& x,const auto& y){x.biscotRestore(y.biscotVx(),y.biscotVc());};
 if(b.old){copy(a.hOld,b.hOld);copy(a.bOld,b.bOld);}else{copy(a.hNew,b.hNew);copy(a.bNew,b.bNew);}
}
double SidResidFilter::process(double input,double reg,double resonance,double rate,double clock,bool model,unsigned engine,unsigned routed,bool onLP,bool onBP,bool onHP,double lg,double bg,double hg,double ro) noexcept {
 if(!impl||engine<1||engine>5)return input;
 auto& p=*impl;if(p.engine!=engine||p.old!=model)p.init(model,engine);
 p.cutoff(int(std::clamp(reg,0.,2047.)+.5));
 auto& m=p.t.config(model);
 const unsigned count=std::min(routed,3u);
 // Biscot gives us a sum of bipolar, envelope-scaled voices, not reSIDfp
 // Voice objects. Map that sum into the original voltage domain, preserving
 // the number of input resistors and headroom. The original integrators,
 // nonlinear summer and resonance tables are used without redesign.
 const double scale=p.t.scale[model];
 const int vi=count?int(std::clamp(count*p.t.voiceDC[model]+std::clamp(input,-double(count)*2.,double(count)*2.)*.5*scale,0.,double(count)*65535.)):0;
 const unsigned res=unsigned(std::clamp(resonance+15.*ro,0.,15.)+.5);
 const auto* summer=m.getSummer()+summerOffsets[count];const auto* q=m.getResonance()+(res<<16);
 p.phase+=std::clamp(clock/std::max(1.,rate),0.,256.);const int n=int(p.phase);p.phase-=n;
 // The default 6581 range is immutable in Biscot; non-default ranges
 // retain the previous solver without cross-sample memoization. 8580
 // coefficients depend only on curve and cutoff.
 const bool cacheable=!model||p.t.old.biscotDefaultRange();
 if(!cacheable)p.fixed=false;
 // The input and coefficients are constant for this audio sample. If a
 // complete clock leaves both integrators and both feedback voltages
 // unchanged, the remaining clocks are exactly the same fixed point.
 // Test only the first clock, so active filters keep a tight inner loop.
 auto advance=[&](auto& h,auto& b){
  auto step=[&]{
   p.hp=summer[q[p.bp]+p.lp+vi];
   p.bp=h.solve(p.hp);p.lp=b.solve(p.bp);
   p.bp=std::clamp(p.bp,0,65535);p.lp=std::clamp(p.lp,0,65535);
  };
  if(n<=0)return;
  if(p.fixed&&p.fixedInput==vi&&p.fixedCount==count&&p.fixedRes==res)return;
  p.fixed=false;
  const int bp=p.bp,lp=p.lp,hx=h.biscotVx(),hc=h.biscotVc(),bx=b.biscotVx(),bc=b.biscotVc();
  step();
  if(p.bp==bp&&p.lp==lp&&h.biscotVx()==hx&&h.biscotVc()==hc&&b.biscotVx()==bx&&b.biscotVc()==bc){
   if(cacheable){p.fixed=true;p.fixedInput=vi;p.fixedCount=count;p.fixedRes=res;}return;
  }
  for(int i=1;i<n;++i)step();
 };
 if(model)advance(p.hOld,p.bOld);else advance(p.hNew,p.bNew);
 if(!onLP&&!onBP&&!onHP)return input*(model?1.122018454:1.);
 // The reSIDfp filter voltages are inverted by the final analog mixer.
 // Biscot retains its own output stage and independent mode gain/routing.
 const double zero=p.t.zero[model];double out=0.;
 if(onLP)out+=(zero-p.lp)*lg;if(onBP)out+=(zero-p.bp)*bg;if(onHP)out+=(zero-p.hp)*hg;
 return out*2./std::max(1.,scale)*(model?.93:1.);
}
}
