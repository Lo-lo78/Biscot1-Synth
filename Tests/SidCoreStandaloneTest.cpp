#include "../Source/SidWaveCore.h"
#include "../Source/SidDownloadNotice.h"
#include "../Source/SidFilterCore.h"
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>

void require(bool ok,const char* message){if(!ok){std::fprintf(stderr,"FAIL: %s\n",message);std::exit(1);}}
static bool close(double x,double y,double delta=1.e-9){return std::abs(x-y)<delta;}
int main(){
 using namespace biscot;
 // The neutral pure-noise transform does not quantize the Clean generator.
 SidNoiseSynthesis digital;
 for(int i=0;i<1000;++i){const double n=i/499.5-1.;require(digital.transform(n,i,.23)==n,"neutral pure noise identity");}
 digital.shape=1.;require(digital.transform(.27,1,.1)==1.&&digital.transform(-.27,1,.1)==-1.,"binary noise shape");
 digital.shape=0.;digital.periodicity=1.;require(digital.transform(.27,1,.1)==1.&&digital.transform(.27,1,.8)==-1.,"periodic square");
 digital.duty=40.;require(digital.transform(.27,1,.8)==1.,"periodic duty");
 digital={};digital.crush=7.;require(digital.transform(.2,1,.2)==1.&&digital.transform(-.2,1,.2)==-1.,"one bit DAC");
 digital={};digital.rotate=1.;require(SidNoiseSynthesis::word(digital.transform(SidNoiseSynthesis::dac(128),1,0))==1,"bit rotation");
 digital.rotate=0.;digital.xorMask=255.;require(SidNoiseSynthesis::word(digital.transform(SidNoiseSynthesis::dac(128),1,0))==127,"bit XOR");
 digital={};digital.density=1.;unsigned sparse=0;for(unsigned i=0;i<10000;++i)if(digital.transform(.8,i,.2)==0.)++sparse;
 require(sparse>9800&&sparse<10000,"sparse noise density");
 digital={};const double tone=SidNoiseSynthesis::dac(0xaa),noise=SidNoiseSynthesis::dac(0x55);
 const unsigned expectedWords[]{0,255,255,0,255,0,0xa5};
 for(unsigned mode=0;mode<7;++mode){digital.interaction=mode;digital.volume=0.;if(mode!=5)require(SidNoiseSynthesis::word(digital.fuse(tone,noise))==expectedWords[mode],"digital logic word");
  for(int db=-59;db<0;++db){digital.volume=db;const double x=digital.fuse(tone,noise);require(std::isfinite(x)&&std::abs(x)<=1.,"bounded fusion");if(mode!=5)require(x==SidNoiseSynthesis::dac(SidNoiseSynthesis::word(x)),"one DAC word");}
  digital.volume=-60.;require(digital.fuse(tone,noise)==tone&&digital.gain()==0.,"noise volume bypass");}
 std::puts("OK: neutral noise, binary/periodic shape, duty, density, bit operations, single-word fusion and bypass");
 SidWaveCore waves;waves.prepare();
 for(double rate:{44100.,48000.,96000.,192000.}){
  SidDownloadNotice cue;require(cue.next(waves,rate)==0.f&&!cue.active(),"download notice idle");cue.start();
  double energy=0.;unsigned frames=0;while(cue.active()){const float y=cue.next(waves,rate);require(std::isfinite(y)&&std::abs(y)<.2f,"download notice level");energy+=double(y)*y;++frames;require(frames<=unsigned(rate*.33),"download notice stuck");}
  require(energy>1.&&frames>=unsigned(rate*.31),"download notice duration and sound");require(cue.next(waves,rate)==0.f,"download notice ended");cue.start();require(cue.active()&&cue.next(waves,rate)==0.f,"download notice retrigger");
 }

 require(close(waves.sawMip(9,0.),0.),"mip9 saw first sample");
 require(close(waves.triMip(9,0.),-1.,0.002),"mip9 triangle first sample");
 require(SidWaveCore::mip(.00087890625)==9,"top mip boundary");
 require(SidWaveCore::mip(.225)==1,"first mip boundary");
 for(int wave=0;wave<=7;++wave)for(bool model : {false,true})
   for(double pwm : {.00001,.25,.5,.75,.99999})
     for(int i=0;i<300;++i){
      const double phase=i/300.;
      const double v=waves.render(wave,phase,440./44100.,pwm,0.,model);
      require(std::isfinite(v),"bandlimited wave non-finite");
     }
 // Verify each appended choice against the shared single-word digital noise fusion.
 constexpr int bases[]{0,1,4,2,5,6,7};
 unsigned comparisons=0;
 for(int wave=8;wave<=14;++wave)for(bool model:{false,true})
  for(double pwm:{0.,.25,.5,.75,1.})for(int i=0;i<100;++i){
   const double phase=i/100.,inc=.013,noise=(i%19)/9.-1.;
   const int base=bases[wave-8];
   require(SidWaveCore::noiseTonalWave(wave)==base,"mixed waveform index");
   for(bool ring:{false,true})for(bool sync:{false,true}){
    const double tonal=waves.render(base,phase,inc,pwm,noise,model,ring,sync,.3,.01);
    const double expected=SidNoiseSynthesis{}.fuse(tonal,noise);
    const double mixed=waves.render(wave,phase,inc,pwm,noise,model,ring,sync,.3,.01);
    require(mixed==expected&&std::isfinite(mixed),"mixed waveform adaptive parity");
    require(SidWaveCore::combineNoise(wave,mixed,noise,pwm)==mixed,"no duplicate noise mix");
    ++comparisons;
   }
   SidResidPulseTables::LiveCache a,b;
   const double tonal=waves.render1x(base,phase,inc,pwm,noise,model,a);
   const double expected=SidNoiseSynthesis{}.fuse(tonal,noise);
   require(waves.render1x(wave,phase,inc,pwm,noise,model,b)==expected,"mixed waveform 1x parity");
   ++comparisons;
  }
 std::printf("OK: %u exact mixed waveform comparisons\n",comparisons);
 // Independent reference samples: retuned 6581 and 8580
 // (7 Hz/register and three prewarped Euler substeps at 44.1 kHz).
 constexpr std::array<double,10> input{.2,-.4,.1,0.,.7,-.25,0.,0.,0.,0.};
 constexpr std::array<double,10> expected8580{
   0.168348026841466,-0.2124142976844462,-0.1614206214822232,
   0.00773608872643556,0.6587829414895517,0.2611226254463117,
   -0.1521702508951462,-0.1922198095264051,-0.04826395948749057,
   0.05004188577100929};
 constexpr std::array<double,10> expected6581{
   0.4194810862791884, -0.73080267727707449, -0.0041849944549267604, 0.094601331418826318, 1.3955816317909433, -0.2299362435274154, -0.28552563452714447, -0.12153120730744324, -0.0043421671579920024, 0.026730391324613609, 
 };
 for(bool model : {false,true}){
   SidFilterCore filter;
   const auto& expected=model?expected6581:expected8580;
   for(size_t i=0;i<input.size();++i){
     const double y=filter.process(input[i],1200.,7.5,44100.,model,true,false,false);
     require(close(y,expected[i],1.e-10),"calibrated 8580 / calibrated 6581 sample regression");
   }
   filter.reset();
   require(filter.lp==0. && filter.bp==0. && filter.body==0.,"filter reset");
 }
 // Independent gain paths: inactive gains must not affect LP; muting the
 // selected mode also removes its resonant contribution, while state evolves.
 for(bool model:{false,true}){
  for(int mode=0;mode<3;++mode){
   SidFilterCore unity,boost,zero,other;
   double e0=0,e1=0,e2=0;
   for(int i=0;i<2000;++i){const double x=.15*std::sin(i*.093);
    const bool lp=mode==0,bp=mode==1,hp=mode==2;
    const double a=unity.process(x,1200,7.5,44100,model,lp,bp,hp);
    const double b=boost.process(x,1200,7.5,44100,model,lp,bp,hp,lp?1.5:1.,bp?1.5:1.,hp?1.5:1.);
    const double c=zero.process(x,1200,7.5,44100,model,lp,bp,hp,lp?0.:1.,bp?0.:1.,hp?0.:1.);
    const double d=other.process(x,1200,7.5,44100,model,lp,bp,hp,lp?1.:3.,bp?1.:3.,hp?1.:3.);
    require(close(a,d,1e-12),"inactive filter mode gain does not affect active mode");
    e0+=a*a;e1+=b*b;e2+=c*c;
   }
   require(e0>0&&e1>e0*1.5&&e2<1e-20,"independent mode gain and zero");
  }
 }
 // Independent fixtures from the upstream 8-bit .dat files (expanded to 12 bits).
 require(SidResidPulseTables::code(5,true,2047,0)==4080,"6581 PT measured sample");
 require(SidResidPulseTables::code(5,true,2559,0)==0,"6581 PT measured falling half");
 require(SidResidPulseTables::code(5,false,2559,0)==2048,"8580 PT measured falling half");
 require(SidResidPulseTables::code(6,false,2047,0)==4080,"8580 PS measured sample");
 require(SidResidPulseTables::code(7,true,4095,0)==2032,"6581 PST measured sample");
 require(SidResidPulseTables::code(7,false,4095,0)==4080,"8580 PST measured sample");
 // TEST22: the real reSID table is pulse-gated, not blended with a carrier.
 // Independently integrate the raw lookup over a full period and check that
 // the audio path is just the original waveform minus DC, times one gain.
 for(bool model:{false,true})for(int shape:{5,6,7})for(bool flip:{false,true}){
  if(flip&&shape!=5)continue;
  for(unsigned width:{0u,410u,1024u,2048u,3072u,4055u,4095u,4096u}){
   double mean=0.,energy=0.,cross=0.,audioEnergy=0.;
   for(unsigned i=0;i<4096;++i)mean+=SidResidPulseTables::code(shape,model,i,width,flip)/2047.5;
   mean/=4096.;
   for(unsigned i=0;i<4096;++i){
    const double ph=(i+.5)/4096.;
    const double raw=SidResidPulseTables::code(shape,model,i,width,flip)/2047.5;
    if(i<width)require(raw==0.,"closed comparator raw zero");
    const double audio=waves.render(shape,ph,1e-8,width/4096.,0.,model,flip,false,0.,0.);
    require(std::isfinite(audio),"finite table waveform");
    const double v=raw-mean;energy+=v*v;cross+=v*audio;audioEnergy+=audio*audio;
    const double digital=waves.render(shape,ph,1e-8,width/4096.,0.,model,flip,false,0.,0.,false);
    require(close(digital,(SidResidPulseTables::code(shape,model,i,width,flip)>>4)/127.5-1.),"raw readback without gain");
   }
   if(energy<1e-12)require(audioEnergy<1e-12,"no artificial carrier on silent waveform");
   else{
    const double gain=cross/energy;
    require(gain>=.999999&&gain<=4.000001,"bounded table gain");
    require(std::abs(audioEnergy-cross*gain)<1e-7*std::max(1.,audioEnergy),"no unrelated waveform injected");
   }
  }
  for(double sr:{44100.,48000.,96000.})for(int i=0;i<1000;++i){
   const double ph=SidWaveCore::wrap(i*440./sr),pw=.5+.49*std::sin(i*.1);
   const double a=waves.render(shape,ph,440./sr,pw,0.,model,flip,true,.1,.02);
   const double b=waves.render(shape,ph,440./sr,pw,0.,model,flip,true,.1,.02,true);
   require(a==b&&std::isfinite(a),"shared moving PWM with ring/sync");
  }
 }
 // Resonance offset and boost use one filter law, preserving legacy at zero.
 for(bool model:{false,true})for(double sr:{44100.,48000.,96000.}){
  SidFilterCore base,boost,player;double dry=0.,wet=0.;
  for(int i=0;i<8192;++i){const double x=.05*std::sin(i*(model?2.*SidFilterCore::pi*SidFilterCore::cutoff6581(1200.)/sr:.16));
   const double a=base.process(x,1200,15,sr,model,true,false,false,1.,1.,1.,0.);
   const double b=boost.process(x,1200,15,sr,model,true,false,false,1.,1.,1.,1.);
   const double c=player.process(x,1200,15,sr,model,true,false,false,1.,1.,1.,1.);
   require(b==c&&std::isfinite(b),"shared resonance extension");dry+=a*a;wet+=b*b;
  }
  require(wet>dry,"extended resonance acts beyond the hardware register maximum");
 }
 std::puts("OK: calibrated 8580 and calibrated 6581 LP regression, independent LP/BP/HP gain, reSID combined PWM table fidelity, table/mip integrity");
}
