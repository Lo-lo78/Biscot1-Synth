#include "../Source/SidWaveCore.h"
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
 SidWaveCore waves;waves.prepare();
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
 // Values independently calculated by translating the JSFX v2.38 @slider/@sample
 // filter equations with the same input sequence (reg 1200, resonance 7.5, LP).
 constexpr std::array<double,10> input{.2,-.4,.1,0.,.7,-.25,0.,0.,0.,0.};
 constexpr std::array<double,10> expected8580{
   .19454767509231874,-.2804998650657974,-.1210879808274098,.01099106309347348,
   .7388695810699597,.17456750440580154,-.13631775616541475,-.17127717903865938,
   -.06849446624824947,.02077369056712828};
 constexpr std::array<double,10> expected6581{
   .2179145736727023,-.2815667132977439,-.10419243041827671,-.06508207689654749,
   .6894945381684204,.2479336271083588,.13889698098133996,.05491314662484066,
   -.0021861485494651294,-.03469352236051407};
 for(bool model : {false,true}){
   SidFilterCore filter;
   const auto& expected=model?expected6581:expected8580;
   for(size_t i=0;i<input.size();++i){
     const double y=filter.process(input[i],1200.,7.5,44100.,model,true,false,false);
     require(close(y,expected[i],1.e-10),"JSFX filter sample parity");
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
  double oldEnergy=0,newEnergy=0,dc=0;
  for(int i=0;i<4096;++i){const double ph=i/4096.;
   const double a=waves.render(6,ph,440./44100.,.25,0.,model,false,false,0.,0.,false);
   const double b=waves.render(6,ph,440./44100.,.25,0.,model,false,false,0.,0.,true);
   require(std::isfinite(b),"finite native Saw+Pulse");oldEnergy+=a*a;newEnergy+=b*b;dc+=b;
  }
  require(newEnergy>oldEnergy*4&&newEnergy/4096.<1.5&&std::abs(dc/4096.)<.02,"Saw+Pulse PWM gain/polarity/DC calibration");
 }
 // Sweep all tonal Pulse combinations through every mip, including the two
 // comparator extremes and between calibration nodes. Measure AC, not DC.
 for(bool model:{false,true})for(int wave:{5,6,7}){
  double worst=1.;
  for(double inc:{.0001,.001,.002,.004,.008,.016,.032,.064,.128,.24}){
   double lo=10.,hi=0.;
   for(int width=0;width<=128;++width){
    const double pw=width/128.;double sum=0.,energy=0.;
    constexpr int n=1024;
    for(int i=0;i<n;++i){const double v=waves.render(wave,i/double(n),inc,pw,0.,model,false,false,0.,0.,true);
     require(std::isfinite(v),"finite combined PWM");sum+=v;energy+=v*v;}
    const double dc=sum/n,rms=std::sqrt(std::max(0.,energy/n-dc*dc));
    require(std::abs(dc)<.02,"combined PWM DC compensation");
    lo=std::min(lo,rms);hi=std::max(hi,rms);
   }
   require(lo>.5&&lo>=hi*.80,"combined PWM does not disappear at extremes");
   worst=std::min(worst,lo/hi);
  }
  double difference=0.;
  for(int i=0;i<1024;++i){const double ph=i/1024.;
   const double a=waves.render(wave,ph,.01,.25,0.,model,false,false,0.,0.,true);
   const double b=waves.render(wave,ph,.01,.75,0.,model,false,false,0.,0.,true);
   difference+=(a-b)*(a-b);
  }
  require(difference/1024.>.04,"PWM continues to change the waveform");
  std::printf("Combined PWM model %d wave %d minimum/maximum AC RMS %.3f\n",int(model),wave,worst);
 }
 // Exercise the BLEP / ring / hard-sync paths with moving source phase,
 // not just fixed-duty free-running wavetables. Use a truncated sync period.
 for(bool model:{false,true})for(int shape:{5,6,7})for(int mode=0;mode<3;++mode){
  double minimum=10.,maximum=0.;
  for(int step=0;step<=32;++step){
   double sum=0.,energy=0.;const double width=step/32.;
   constexpr int n=4096;
   for(int i=0;i<n;++i){
    const double src=SidWaveCore::wrap(i*.004381);
    const double phase=mode?SidWaveCore::wrap(src*1.72):SidWaveCore::wrap(i*.009173);
    const double v=waves.render(shape,phase,.009173,width,0.,model,mode!=1,mode!=0,src,.004381);
    const double player=waves.render(shape,phase,.009173,width,0.,model,mode!=1,mode!=0,src,.004381,true);
    require(v==player,"shared MIDI/SID musical oscillator path");sum+=v;energy+=v*v;
   }
   const double rms=std::sqrt(std::max(0.,energy/n-std::pow(sum/n,2)));
   minimum=std::min(minimum,rms);maximum=std::max(maximum,rms);
  }
  require(minimum>.5&&minimum>maximum*.80,"ring/sync mixed Pulse remains audible across duty");
 }
 // Resonance offset and boost use one filter law, preserving legacy at zero.
 for(bool model:{false,true})for(double sr:{44100.,48000.,96000.}){
  SidFilterCore base,boost,player;double dry=0.,wet=0.;
  for(int i=0;i<8192;++i){const double x=.05*std::sin(i*0.16);
   const double a=base.process(x,1200,15,sr,model,true,false,false,1.,1.,1.,0.);
   const double b=boost.process(x,1200,15,sr,model,true,false,false,1.,1.,1.,1.);
   const double c=player.process(x,1200,15,sr,model,true,false,false,1.,1.,1.,1.);
   require(b==c&&std::isfinite(b),"shared resonance extension");dry+=a*a;wet+=b*b;
  }
  require(wet>dry,"extended resonance acts beyond the hardware register maximum");
 }
 std::puts("OK: JSFX LP parity, independent LP/BP/HP gain, combined native PWM AC level, table/mip integrity");
}
