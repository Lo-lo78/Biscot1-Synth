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
 std::cout<<"Native register DSP: PAL clock, waveform pitch, ADSR delay, gate, TEST and non-destructive mute passed\n";
}
