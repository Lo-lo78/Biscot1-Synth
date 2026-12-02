#include "../Source/SidRegisterSynth.h"
#include <iostream>
#include <cstdlib>
#include <cmath>
using namespace biscot;
static void check(bool ok,const char* msg){if(!ok){std::cerr<<msg<<'\n';std::exit(1);}}
int main(){
 SidRegisterEnvelope env;env.setGate(true);for(int i=0;i<100;++i)env.tick(0xf0,0xf0);env.tick(0,0xf0);check(env.level==0,"ADSR delay comparator");for(int i=0;i<32768;++i)env.tick(0,0xf0);check(env.level>0,"ADSR resumes");
 SidRegisterSynth chip;chip.prepare(985248,44100);chip.setModel(false);
 chip.write(0,0x68);chip.write(1,0x1d);chip.write(5,0);chip.write(6,0xf0);chip.write(24,15);chip.write(4,0x21);
 unsigned frames=0;double sum=0;unsigned crossings=0;double prev=0;
 chip.clock(985248,[&](double v){check(std::isfinite(v),"finite");if(frames>4410){sum+=v*v;if(prev<=0&&v>0)++crossings;}prev=v;++frames;});
 check(frames==44100,"PAL sample count");check(chip.envelope(0)==255,"sustain");check(sum>1,"native audio");check(crossings>380&&crossings<410,"frequency approx 442 Hz");
 chip.setVoice(0,1,true);auto phase=chip.phase(0);chip.clock(1000,[](double){});check(chip.phase(0)!=phase,"mute preserves oscillator");
 chip.write(4,0x28);chip.clock(50,[](double){});check(chip.phase(0)==0,"TEST bit");
 chip.write(4,0x20);chip.clock(985248/2,[](double){});check(chip.envelope(0)==0,"release");
 // The independent digi path is a volume-DAC contribution, not a fourth oscillator.
 auto digiEnergy=[](bool boost,bool mute,double pan,double gain=1.){SidRegisterSynth d;d.prepare(985248,44100);d.setModel(false);d.setDigiBoost(boost);d.setVoice(3,gain,mute,pan);std::array<double,2> e{};
  for(int n=0;n<2000;++n){d.write(24,n%2?15:0);d.clockStereo(80,[&](double l,double r){if(n>1000){e[0]+=l*l;e[1]+=r*r;}});}return e;};
 const auto quiet=digiEnergy(false,false,0),boosted=digiEnergy(true,false,0),left=digiEnergy(true,false,-1),silent=digiEnergy(true,true,0);
 check(quiet[0]>0.00001&&boosted[0]>quiet[0]*150,"8580 volume DAC boost");
 const auto gain400=digiEnergy(false,false,0,4.),gain10000=digiEnergy(false,false,0,100.);
 check(gain10000[0]>gain400[0]*100,"digi gain above 400 percent");
 check(left[0]>left[1]*100&&left[0]>0.01,"digi pan");check(silent[0]<boosted[0]*0.001,"independent digi mute");
 SidRegisterSynth reference,pitched;for(auto* d:{&reference,&pitched}){d->prepare(985248,44100);d->write(14,0x68);d->write(15,0x1d);d->write(18,0x21);}
 pitched.setVoice(2,1,false,0,2,4,0.2);for(int i=0;i<100;++i){reference.clock(47,[](double){});pitched.clock(47,[](double){});check(reference.read(27)==pitched.read(27),"OSC3 hardware readback unaffected by remix");}
 check(reference.phase(2)!=pitched.phase(2),"transposition changes audio phase");
 std::cout<<"Native register DSP: PAL clock, waveform pitch, ADSR delay, gate, TEST and non-destructive mute passed\n";
}
