// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>
namespace biscot {
// Register-compatible, floating-point musical YM3812 model. Envelope timing,
// feedback and percussion are modeled musically, not cycle-exact silicon.
// Fixed per-channel output reference: one full-level OPL carrier at A4
// matches the RMS of one unfiltered Biscot SID triangle/saw (100% mixer).
// No per-song normalization, polyphony compensation or extra clipping.
inline constexpr double oplOutputCalibration = 0.30;
inline constexpr unsigned oplVoices=9, oplGlobalCount=6, oplVoiceStride=32, oplCount=oplGlobalCount+oplVoices*oplVoiceStride;
inline constexpr unsigned oplVoice(unsigned v,unsigned f=0){return oplGlobalCount+v*oplVoiceStride+f;}
enum OplVoiceField {oplGain,oplPan,oplMute,oplSolo,oplTranspose,oplAlgorithm,oplFeedback,oplModDepth,oplOp1,oplOp2=20};
enum OplOperatorField {oplMultiplier,oplLevel,oplAttack,oplDecay,oplSustain,oplRelease,oplWaveform,oplKsl,oplKsr,oplSustainMode,oplVibrato,oplTremolo};
using OplVoiceTaps=std::array<float,2*oplVoices>;
using OplControls=std::array<float,oplCount>;
inline OplControls oplOriginalControls() {
 OplControls c{};c[0]=100;c[2]=c[3]=c[4]=c[5]=-1;
 for(unsigned v=0;v<9;++v){auto i=oplVoice(v);c[i]=100;c[i+5]=c[i+6]=-1;c[i+7]=100;for(unsigned f=8;f<32;++f)c[i+f]=-1;}
 return c;
}
class BiscotOpl2 {
 static constexpr double pi=std::numbers::pi_v<double>, nativeRate=3579545./72.;
 static constexpr unsigned slot[9]={0,1,2,8,9,10,16,17,18};
 static constexpr double multipliers[16]={.5,1,2,3,4,5,6,7,8,9,10,10,12,12,15,15};
 struct Operator {double phase=0,env=0;unsigned stage=0;bool gate=false;};
 struct Channel {Operator op[2];double fb1=0,fb2=0;};
 struct OpConfig {double inc=0,level=0,attack=0,decay=0,sustain=0,release=0;unsigned wave=0;bool hold=false,vib=false,trem=false;};
 struct VoiceConfig {OpConfig op[2];double feedback=0,depth=0,l=0,r=0;bool additive=false;};
 std::array<uint8_t,256> regs{};
 std::array<Channel,9> voices{};
 std::array<VoiceConfig,9> config{};
 OplControls controls=oplOriginalControls();
 double sr=44100.,speed=1.,tempo=1.,vibPhase=0,tremPhase=0,noisePhase=0;
 uint32_t noise=1;
 uint8_t address=0,status=0;
 double timer[2]{};
 uint64_t writes=0;
 bool dirty=true, rhythm=false;
 bool active=false;
 static double wrap(double x){return x-std::floor(x);}
 static double wave(double phase,unsigned type) {
  phase=wrap(phase);const double s=std::sin(2*pi*phase);
  switch(type){case 1:return phase<.5?s:0.;case 2:return std::abs(s);case 3:return phase<.25?std::abs(s):0.;default:return s;}
 }
 int overrideValue(unsigned i,unsigned original)const {return controls[i]<0?int(original):int(controls[i]);}
 static double rateCoefficient(int value,int keyRate,double rate,bool attack) {
  if(value==0)return 0.;
  // The YM rate scale is approximately exponential, with a four-step key
  // scale subdivision. The fastest rates remain finite in the modern DSP.
  const double effective=std::min(63,value*4+keyRate);
  const double seconds=(attack?9.0:38.0)*std::exp2(-effective/4.);
  return 1.-std::exp(-1./(std::max(.00008,seconds)*rate));
 }
 void gate(Operator& o,bool on) {
  if(on==o.gate)return;o.gate=on;
  if(on){o.phase=0;o.stage=1;active=true;}else if(o.stage)o.stage=4;
 }
 void refresh() {
  dirty=false;
  rhythm=overrideValue(4,(regs[0xbd]>>5)&1)!=0;
  bool solo=false;for(unsigned v=0;v<9;++v)solo|=controls[oplVoice(v,oplSolo)]>0;
  const double tickRate=sr*2./speed;
  for(unsigned v=0;v<9;++v){
   auto& c=config[v];auto& s=voices[v];const unsigned i=oplVoice(v);
   const unsigned fnum=regs[0xa0+v]|((regs[0xb0+v]&3)<<8),block=(regs[0xb0+v]>>2)&7;
   const unsigned key=block*2+((fnum>>((regs[8]&64)?8:9))&1);
   const double hz=std::ldexp(double(fnum)*nativeRate, int(block)-20)*std::exp2(controls[i+oplTranspose]/12.)/tempo;
   const double pan=std::clamp((controls[i+oplPan]+controls[1])/100.,-1.,1.);
   const double g=(solo&&controls[i+oplSolo]<=0)||controls[i+oplMute]>0?0.:controls[0]*controls[i+oplGain]/10000.*oplOutputCalibration;
   c.l=g*(pan>0?1.-pan:1.);c.r=g*(pan<0?1.+pan:1.);
   c.additive=overrideValue(i+oplAlgorithm,regs[0xc0+v]&1)!=0;
   const int fb=overrideValue(i+oplFeedback,(regs[0xc0+v]>>1)&7);
   c.feedback=fb?std::ldexp(1.,fb-6):0.;c.depth=controls[i+oplModDepth]/100.*2.;
   for(unsigned o=0;o<2;++o){
    const unsigned a=slot[v]+o*3,p=i+oplOp1+o*12;
    const unsigned r20=regs[0x20+a],r40=regs[0x40+a],r60=regs[0x60+a],r80=regs[0x80+a];
    auto& d=c.op[o];
    d.inc=std::clamp(hz*multipliers[overrideValue(p,r20&15)]/tickRate,0.,.49);
    const int ksl=overrideValue(p+7,r40>>6),ksr=overrideValue(p+8,(r20>>4)&1);
    const double scale=ksl?std::max(0.,double(int(block)-3)*6.+6.*std::log2(std::max(1.,double(fnum))/512.))*(ksl==1?1.:ksl==2?.5:2.):0.;
    d.level=std::pow(10.,-(overrideValue(p+1,r40&63)*.75+scale)/20.);
    const int kr=ksr?int(key):int(key/4);
    d.attack=rateCoefficient(overrideValue(p+2,r60>>4),kr,tickRate,true);
    d.decay=rateCoefficient(overrideValue(p+3,r60&15),kr,tickRate,false);
    const int sl=overrideValue(p+4,r80>>4);d.sustain=std::pow(10.,-(sl==15?93.:sl*3.)/20.);
    d.release=rateCoefficient(overrideValue(p+5,r80&15),kr,tickRate,false);
    d.wave=overrideValue(5,(regs[1]>>5)&1)?unsigned(overrideValue(p+6,regs[0xe0+a]&3)):0;
    d.hold=overrideValue(p+9,(r20>>5)&1)!=0;d.vib=overrideValue(p+10,(r20>>6)&1)!=0;d.trem=overrideValue(p+11,(r20>>7)&1)!=0;
    bool on=(regs[0xb0+v]&32)!=0;
    if(rhythm&&v>=6){constexpr unsigned triggers[3][2]={{16,16},{1,8},{4,2}};on=(regs[0xbd]&triggers[v-6][o])!=0;}
    gate(s.op[o],on);
   }
  }
 }
 double operatorSample(Operator& s,const OpConfig& p,double mod,double vib,double trem) {
  if(!s.stage)return 0.;
  if(s.stage==1){s.env+=(1.-s.env)*p.attack;if(s.env>=.999||p.attack>.9){s.env=1.;s.stage=2;}}
  else if(s.stage==2){s.env+=(p.sustain-s.env)*p.decay;if(s.env<=p.sustain+.00001){s.env=p.sustain;s.stage=3;}}
  else if(s.stage==4||(s.stage==3&&!p.hold)){s.env-=s.env*p.release;if(s.env<.000015){s.env=0.;s.stage=0;return 0.;}}
  const auto x=wave(s.phase+mod,p.wave)*s.env*p.level*(p.trem?trem:1.);
  s.phase=wrap(s.phase+p.inc*(p.vib?vib:1.));return x;
 }
public:
 void prepare(double rate){sr=std::clamp(rate,8000.,384000.);reset();}
 void reset(){regs={};voices={};config={};vibPhase=tremPhase=noisePhase=0;noise=1;address=status=0;timer[0]=timer[1]=0;writes=0;dirty=true;active=false;}
 void setRate(double rate,double tempoRatio=1.){if(speed!=rate||tempo!=tempoRatio){speed=std::clamp(rate,.0625,64.);tempo=std::clamp(tempoRatio,.25,2.);dirty=true;}}
 void setControls(const OplControls& c){if(c!=controls){controls=c;dirty=true;}}
 const OplControls& getControls()const{return controls;}
 uint8_t reg(unsigned i)const{return regs[i&255];}
 uint64_t writeCount()const{return writes;}
 void select(uint8_t a){address=a;}
 void data(uint8_t v){write(address,v);}
 void write(unsigned a,uint8_t v){
  a&=255;++writes;
  if(a==4){if(v&128){status=0;return;}for(unsigned t=0;t<2;++t)if((v&(1<<t))&&!(regs[4]&(1<<t)))timer[t]=0;status&=uint8_t(~(v&0x60));}
  if(regs[a]==v)return;
  regs[a]=v;dirty=true;
  // Preserve all intermediate Key Off/On transitions between samples.
  if((a>=0xb0&&a<=0xb8)||a==0xbd)refresh();
 }
 void advanceTimers(double seconds){
  for(unsigned t=0;t<2;++t)if(regs[4]&(1<<t)){
   const double period=(256-int(regs[2+t]))*(t?1152.:288.)/3579545.;
   timer[t]+=seconds;if(timer[t]>=period){timer[t]=std::fmod(timer[t],period);if(!(regs[4]&(t?0x20:0x40)))status|=uint8_t(t?0x20:0x40);}
  }
 }
 uint8_t readStatus()const{return uint8_t(status|(status?0x80:0)|6);}
 // Called once per host frame. Two substeps plus averaging reduce foldback.
 std::array<float,2> sample(OplVoiceTaps* taps=nullptr){
  if(taps)taps->fill(0.f);
  if(dirty)refresh();
  if(!active)return {};
  double l=0,r=0;bool sounding=false;std::array<double,2*oplVoices> voiceMix{};
  for(int sub=0;sub<2;++sub){
   const double dt=speed/(2.*sr);
   vibPhase=wrap(vibPhase+6.1*dt);tremPhase=wrap(tremPhase+3.7*dt);
   const double vib=1.+std::sin(2*pi*vibPhase)*(overrideValue(3,(regs[0xbd]>>6)&1)?.0081:.00405);
   const double trem=std::pow(10.,-(.5-.5*std::cos(2*pi*tremPhase))*(overrideValue(2,regs[0xbd]>>7)?4.8:1.)/20.);
   noisePhase+=nativeRate*dt;while(noisePhase>=1.){noisePhase-=1.;noise=(noise>>1)|(((noise^(noise>>5))&1)<<22);if(!noise)noise=1;}
   const double n=(noise&1)?1.:-1.;
   for(unsigned v=0;v<9;++v){
    auto& s=voices[v];const auto& c=config[v];
    if(!s.op[0].stage&&!s.op[1].stage)continue;
    const double m=operatorSample(s.op[0],c.op[0],(s.fb1+s.fb2)*.5*c.feedback,vib,trem);
    s.fb2=s.fb1;s.fb1=m;
    double y=operatorSample(s.op[1],c.op[1],c.additive?0.:m*c.depth,vib,trem);
    if(rhythm&&v>=7)y=(v==7?m*n+y*n:m+y*n)*.7;
    else if(c.additive)y+=m;
    l+=y*c.l;r+=y*c.r;if(taps){voiceMix[2*v]+=y*c.l;voiceMix[2*v+1]+=y*c.r;}sounding|=s.op[0].stage||s.op[1].stage;
   }
  }
  if(taps)for(unsigned i=0;i<taps->size();++i)(*taps)[i]=float(voiceMix[i]*.5);
  active=sounding;return {float(l*.5),float(r*.5)};
 }
 void note(unsigned v,int midi,double bend,bool on){
  if(v>=9)return;
  const bool percussion=v>=6&&overrideValue(4,(regs[0xbd]>>5)&1);constexpr unsigned drumMask[]{16,9,6};
  if(!on){write(0xb0+v,regs[0xb0+v]&~32);if(percussion)write(0xbd,regs[0xbd]&~drumMask[v-6]);return;}
  const double hz=440.*std::exp2((midi-69+bend)/12.);
  unsigned block=0;double f=hz*1048576./nativeRate;while(f>1023.&&block<7){f*=.5;++block;}
  unsigned fn=unsigned(std::clamp(std::round(f),0.,1023.));
  write(0xa0+v,fn&255);write(0xb0+v,((fn>>8)&3)|(block<<2)|(percussion?0:32));if(percussion)write(0xbd,regs[0xbd]|drumMask[v-6]);
 }
 void initSynth(){
  reset();write(1,32);
  for(unsigned v=0;v<9;++v){const auto a=slot[v];write(0x20+a,0x21);write(0x20+a+3,0x21);write(0x40+a,24);write(0x40+a+3,0);write(0x60+a,0xf5);write(0x60+a+3,0xf5);write(0x80+a,0x48);write(0x80+a+3,0x48);}
 }
};
}
