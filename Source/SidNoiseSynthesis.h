#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
namespace biscot {
// No new RNG, oscillators or history: all transforms read the current digital
// noise word and its existing clock. CPU-visible SID registers are untouched.
inline constexpr int sidNoiseFieldCount=9, sidLiveNoiseFirst=319;
struct SidNoiseSynthesis {
 double volume=0.,density=0.,shape=0.,periodicity=0.,crush=0.,rotate=0.,xorMask=0.,interaction=0.,duty=0.;
 static unsigned word(double x) noexcept {return unsigned(std::clamp((x+1.)*127.5+.5,0.,255.));}
 static double dac(unsigned x) noexcept {return double(x)/127.5-1.;}
 double gain() const noexcept {return volume>=0.?1.:volume<=-60.?0.:std::exp2(volume/6.020599913279624);}
 double transform(double noise,std::uint32_t seed,double phase) const noexcept {
  if(density==0.&&shape==0.&&periodicity==0.&&crush==0.&&rotate==0.&&xorMask==0.)return noise;
  if(periodicity!=0.){const double square=phase<std::clamp(.5+duty*.01,.01,.99)?1.:-1.;noise+=(square-noise)*std::clamp(periodicity,0.,1.);}
  if(shape!=0.)noise+=((noise>=0.?1.:-1.)-noise)*std::clamp(shape,0.,1.);
  if(crush!=0.||rotate!=0.||xorMask!=0.){
   unsigned bits=word(noise);const unsigned c=unsigned(std::clamp(crush,0.,7.)),r=unsigned(std::clamp(rotate,0.,7.));
   if(c){const unsigned levels=255u>>c;bits=((bits*levels+127u)/255u)*255u/levels;}
   if(r)bits=((bits<<r)|(bits>>(8-r)))&255u;
   bits^=unsigned(std::clamp(xorMask,0.,255.));noise=dac(bits);
  }
  if(density>0.){seed^=seed>>16;seed*=0x7feb352du;seed^=seed>>15;seed*=0x846ca68bu;seed^=seed>>16;
   if(double(seed)/4294967296.<std::clamp(density,0.,1.)*.995)return 0.;}
  return noise;
 }
 // One digital DAC word, not a sum of the tonal oscillator and raw noise.
 // Volume selects the significance of the bits that may change. The output
 // remains a single DAC word even at intermediate volume; -60 dB is bypass.
 double fuse(double tonal,double noise) const noexcept {
  const double g=gain();if(g==0.)return tonal;
  const unsigned a=word(tonal),b=word(noise);unsigned out=0;
  switch(unsigned(std::clamp(interaction,0.,6.))){
   case 1:out=a^b;break;case 2:out=a|b;break;case 3:out=(a^b)^255u;break;
   case 4:out=(a&b)^255u;break;case 5:return std::clamp(tonal,-1.,1.)*(1.+g*(noise-1.));
   case 6:out=(a&0xf0u)|(b>>4);break;default:out=a&b;break;
  }
  if(g==1.)return dac(out);
  const double budget=g*255.;unsigned mask=0;
  for(unsigned bit=1;bit<=128;bit<<=1){
   if(budget>=double(mask+bit)){mask|=bit;continue;}
   // Deterministic sub-bit-depth transition, no extra RNG or phase state.
   const unsigned threshold=((b*73u+19u)&255u);
   if((budget-double(mask))*256.>=double(threshold+1u)*bit)mask|=bit;
   break;
  }
  return mask?dac((a&~mask)|(out&mask)):tonal;
 }
};
template<class Read> inline SidNoiseSynthesis sidReadNoise(Read read) noexcept {
 return {double(read(0)),double(read(1)),double(read(2)),double(read(3)),double(read(4)),double(read(5)),double(read(6)),double(read(7)),double(read(8))};
}
inline constexpr int sidLiveNoiseWave(int wave) noexcept {constexpr int mixed[]{8,9,11,3,10,12,13,14};return wave>=0&&wave<8?mixed[wave]:wave;}
}
