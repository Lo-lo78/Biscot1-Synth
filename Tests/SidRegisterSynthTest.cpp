#include "../Source/SidRegisterSynth.h"
#include "../Source/SidPlayerParameters.h"
#include <iostream>
#include <cstdlib>
#include <cmath>
#include <memory>
#include <vector>
using namespace biscot;
static void check(bool ok,const char* msg){if(!ok){std::cerr<<msg<<'\n';std::exit(1);}}
// Each register synth owns about 240 KiB of wavetable data. Keep test
// instances on the heap: MSVC executables normally have a 1 MiB stack.
int main(){
 std::cout << "Native register DSP test started" << std::endl;
 SidRegisterEnvelope env;env.setGate(true);for(int i=0;i<100;++i)env.tick(0xf0,0xf0);env.tick(0,0xf0);check(env.level==0,"ADSR delay comparator");for(int i=0;i<32768;++i)env.tick(0,0xf0);check(env.level>0,"ADSR resumes");
 auto chipStorage=std::make_unique<SidRegisterSynth>(); auto& chip=*chipStorage;chip.prepare(985248,44100);chip.setModel(false);
 chip.write(0,0x68);chip.write(1,0x1d);chip.write(5,0);chip.write(6,0xf0);chip.write(24,15);chip.write(4,0x21);
 unsigned frames=0;double sum=0;unsigned crossings=0;double prev=0;
 chip.clock(985248,[&](double v){check(std::isfinite(v),"finite");if(frames>4410){sum+=v*v;if(prev<=0&&v>0)++crossings;}prev=v;++frames;});
 check(frames==44100,"PAL sample count");check(chip.envelope(0)==255,"sustain");check(sum>1,"native audio");check(crossings>380&&crossings<410,"frequency approx 442 Hz");
 chip.setVoice(0,1,true);auto phase=chip.phase(0);chip.clock(1000,[](double){});check(chip.phase(0)!=phase,"mute preserves oscillator");
 chip.write(4,0x28);chip.clock(50,[](double){});check(chip.phase(0)==0,"TEST bit");
 chip.write(4,0x20);chip.clock(985248/2,[](double){});check(chip.envelope(0)==0,"release");
 // One parity for every Gate rising edge, regardless of operator or mute.
 {
  auto d=std::make_unique<SidRegisterSynth>();d->prepare(985248.,48000.);d->setModel(false);d->setVoice(3,0.,true);d->write(24,15);d->setDelaySends(1,0,0);
  for(unsigned i=0;i<3;++i){d->write(7*i,0x68);d->write(7*i+1,0x1d);d->write(7*i+5,0);d->write(7*i+6,0xf0);}
  d->setEventPan(0,100,0,0,0);d->write(4,0x21);
  auto energy=[&](unsigned cycles){std::array<double,2> e{};d->clockFrame(cycles,[&](const SidAudioFrame& x){for(unsigned c=0;c<2;++c)e[c]+=x[14+c]*x[14+c];});return e;};
  auto a=energy(20000);check(a[0]>0.01&&a[1]==0.,"first gate pans left");
  d->write(4,0x41);d->write(0,0x69);check(d->snapshot().nextPan==-1.f,"wave and pitch changes do not retrigger pan");
  d->write(4,0x20);d->write(4,0x21);auto b=energy(20000);check(b[1]>0.01&&b[0]==0.,"same operator second gate pans right");
  d->write(18,0x21);d->write(11,0x21);auto s=d->snapshot();check(s.panDirections[0]==-1&&s.panDirections[2]==1&&s.panDirections[1]==-1&&s.nextPan==1,"global parity across operators, including disabled pan");
  d->setEventPan(0,100,100,0,0);d->write(4,0x20);d->write(4,0x21);d->clockSilent(985248/80);s=d->snapshot();check(s.panDirections[0]==1&&s.panAges[0]==985248/80,"seek advances only held event age");
  a=energy(100);check(a[0]>a[1]*100.,"held pan reaches first side");d->clockSilent(985248/40-100);b=energy(100);check(b[1]>b[0]*100.,"held pan continues to opposite side");
  d->restoreSnapshot(s);check(d->snapshot().panDirections==s.panDirections&&d->snapshot().panAges==s.panAges&&d->snapshot().nextPan==s.nextPan,"event pan snapshot continuity");
  d->write(4,0x20);auto released=d->snapshot().panAges[0];d->clockSilent(300);check(d->snapshot().panAges[0]==released,"autopan freezes on release");
  d->setEventPan(0,0,0,100,50);d->write(4,0x21);a=energy(20000);check(a[0]>a[1]*10.,"envelope pan uses same negative event sign");
  std::cout<<"Native player event pan: shared gate parity, independent motion, release, sends and snapshot OK\n";
 }
 // The independent digi path is a volume-DAC contribution, not a fourth oscillator.
 auto digiEnergy=[](bool boost,bool mute,double pan,double gain=1.){auto storage=std::make_unique<SidRegisterSynth>(); auto& d=*storage;d.prepare(985248,44100);d.setModel(false);d.setDigiBoost(boost);d.setVoice(3,gain,mute,pan);std::array<double,2> e{};
  for(int n=0;n<2000;++n){d.write(24,n%2?15:0);d.clockStereo(80,[&](double l,double r){if(n>1000){e[0]+=l*l;e[1]+=r*r;}});}return e;};
 const auto quiet=digiEnergy(false,false,0),boosted=digiEnergy(true,false,0),left=digiEnergy(true,false,-1),silent=digiEnergy(true,true,0);
 check(quiet[0]>0.00001&&boosted[0]>quiet[0]*150,"8580 volume DAC boost");
 const auto gain400=digiEnergy(false,false,0,4.),gain10000=digiEnergy(false,false,0,100.);
 check(gain10000[0]>gain400[0]*100,"digi gain above 400 percent");
 check(digiEnergy(false,false,0,sidPlayerDigiLevel(100,0))==digiEnergy(false,false,0,20.),"Biscot player Digi 100 equals old 2000");
 check(digiEnergy(false,false,0,sidPlayerDigiLevel(100,6))==digiEnergy(false,false,0,20.),"Biscot Warm player Digi 100 equals old 2000");
 check(digiEnergy(false,false,0,sidPlayerDigiLevel(100,1))==quiet,"reSIDfp Digi unchanged");
 check(left[0]>left[1]*100&&left[0]>0.01,"digi pan");check(silent[0]<boosted[0]*0.001,"independent digi mute");
 // The fourth send is isolated, follows Digi pan/mute and cannot change the dry signal.
 auto sendTest=[](double amount,bool mute){auto d=std::make_unique<SidRegisterSynth>();d->prepare(985248.,44100.);d->setModel(false);d->setDigiBoost(true);d->setVoice(3,1.,mute,-1.);d->setDelaySends(0.,0.,0.,amount);std::array<double,3> e{};for(int i=0;i<300;++i){d->write(24,i%2?15:0);d->clockFrame(120,[&](const SidAudioFrame& x){e[0]+=x[0]*x[0];e[1]+=x[14]*x[14];e[2]+=x[15]*x[15];});}return e;};
 const auto offSend=sendTest(0.,false),onSend=sendTest(1.,false),mutedSend=sendTest(1.,true);
 check(offSend[0]==onSend[0]&&offSend[1]==0.&&onSend[1]>0.01&&onSend[2]==0.&&mutedSend[1]==0.,"Digi send isolation and pan");
 // Hosted FX taps are independent of the dry bus destination. The operator
 // tap is pre-filter and follows its pan/mute; Filter is the real filtered output.
 {auto d=std::make_unique<SidRegisterSynth>();d->prepare(985248.,44100.);d->setModel(false);d->setVoice(3,1.,true);d->setOutputRouting({1,2,3,4,5});
  for(unsigned v=0;v<3;++v){unsigned b=7*v;d->write(b,0x68+v*13);d->write(b+1,0x1d+v*2);d->write(b+5,0);d->write(b+6,0xf0);d->write(b+4,0x21);}
  d->setVoice(0,1.,false,-1.);d->setVoice(1,1.,false,1.);d->write(21,0);d->write(22,120);d->write(23,1);d->write(24,0x1f);
  auto energy=[&]{std::array<double,10> e{};d->clockFrame(985248/10,[&](const SidAudioFrame& x){for(unsigned c=0;c<e.size();++c)e[c]+=x[sidFxTapFirst+c]*x[sidFxTapFirst+c];check(x[0]==0&&x[1]==0,"tap does not duplicate dry into Main");});return e;};
  auto e=energy();check(e[0]>.01&&e[1]==0.&&e[2]==0.&&e[3]>.01&&e[4]>.01&&e[5]>.01&&e[6]==0.&&e[7]==0.&&e[8]>.001,"all independent operator/filter sends and pan");
  d->setVoice(0,1.,true);d->setVoice(1,1.,true);d->setVoice(2,1.,true);e=energy();for(unsigned c=0;c<8;++c)check(e[c]==0.,"muted taps silent");
  d->setVoice(3,1.,false,-1.);d->setDigiBoost(true);double l=0,r=0;for(int n=0;n<300;++n){d->write(24,n%2?15:0);d->clockFrame(120,[&](const SidAudioFrame& x){l+=x[sidFxTapFirst+6]*x[sidFxTapFirst+6];r+=x[sidFxTapFirst+7]*x[sidFxTapFirst+7];});}check(l>.001&&r==0.,"independent digi tap and pan");
 }
 auto referenceStorage=std::make_unique<SidRegisterSynth>(); auto pitchedStorage=std::make_unique<SidRegisterSynth>();
 auto& reference=*referenceStorage; auto& pitched=*pitchedStorage;for(auto* d:{&reference,&pitched}){d->prepare(985248,44100);d->write(14,0x68);d->write(15,0x1d);d->write(18,0x21);}
 pitched.setVoice(2,1,false,0,2,4,0.2);for(int i=0;i<100;++i){reference.clock(47,[](double){});pitched.clock(47,[](double){});check(reference.read(27)==pitched.read(27),"OSC3 hardware readback unaffected by remix");}
 check(reference.phase(2)!=pitched.phase(2),"transposition changes audio phase");
 // Noise-only controls leave tonal and hardware oscillator paths unchanged.
 for(double rate:{44100.,48000.,96000.}){
  auto a=std::make_unique<SidRegisterSynth>(),b=std::make_unique<SidRegisterSynth>();
  for(auto* d:{a.get(),b.get()}){d->prepare(985248.,rate);d->setModel(false);d->setDigiBoost(false);d->write(24,15);d->write(14,0x68);d->write(15,0x1d);d->write(19,0);d->write(20,0xf0);d->write(18,0x21);}
  b->setNoise(.25,12.);std::vector<double> x,y;
  a->clock(20000,[&](double v){x.push_back(v);});b->clock(20000,[&](double v){y.push_back(v);});check(x==y&&a->phase(2)==b->phase(2),"noise controls leave tonal output exact");
  a->write(18,0x81);b->write(18,0x81);x.clear();y.clear();
  for(int n=0;n<100;++n){a->clock(113,[&](double v){x.push_back(v);});b->clock(113,[&](double v){y.push_back(v);});check(a->read(27)==b->read(27),"noise edits do not affect OSC3");}
  check(x!=y&&a->phase(2)==b->phase(2),"noise is modified independently");
  const auto point=b->snapshot();x.clear();y.clear();b->clock(10000,[&](double v){x.push_back(v);});b->restoreSnapshot(point);b->clock(10000,[&](double v){y.push_back(v);});check(x==y,"noise snapshot exact continuation");
  a->setNoise(.25,12.);a->restoreSnapshot(point);b->restoreSnapshot(point);a->clockSilent(30000);b->clock(30000,[](double){});
  const auto sa=a->snapshot(),sb=b->snapshot();check(sa.noisePhase==sb.noisePhase&&sa.shiftedNoise==sb.shiftedNoise&&sa.cleanNoise==sb.cleanNoise,"noise fast clock exact");
 }
 // Independent pitch of noise for each physical operator, without changing
 // tonal phase, CPU-visible readback or the other operators' noise clocks.
 {
  auto a=std::make_unique<SidRegisterSynth>(),b=std::make_unique<SidRegisterSynth>();
  for(auto* d:{a.get(),b.get()}){d->prepare(985248.,48000.);for(unsigned i=0;i<3;++i){d->write(7*i,0x68);d->write(7*i+1,0x1d);d->write(7*i+4,0x81);}}
  b->setNoise(1.,0.,12.,0.);a->clockSilent(30000);b->clockSilent(30000);
  auto x=a->snapshot(),y=b->snapshot();
  check(x.noisePhase[0]==y.noisePhase[0]&&x.noisePhase[2]==y.noisePhase[2]&&x.noisePhase[1]!=y.noisePhase[1],"per-operator noise pitch isolation");
  check(x.voices==y.voices,"noise pitch leaves hardware and tonal state unchanged");
 }
 // Fixed noise clocks ignore the tonal pitch while other operators remain chromatic.
 {
  auto a=std::make_unique<SidRegisterSynth>(),b=std::make_unique<SidRegisterSynth>();
  for(auto* d:{a.get(),b.get()}){d->prepare(985248.,48000.);for(unsigned i=0;i<3;++i){d->write(7*i,0x68);d->write(7*i+1,0x1d);d->write(7*i+4,0x81);}d->setNoiseFixed(0,true);}
  b->setVoice(0,1.,false,0.,2.);b->setVoice(1,1.,false,0.,2.);
  a->clockSilent(30000);b->clockSilent(30000);
  auto x=a->snapshot(),y=b->snapshot();
  check(x.noisePhase[0]==y.noisePhase[0]&&x.shiftedNoise[0]==y.shiftedNoise[0]&&x.cleanNoise[0]==y.cleanNoise[0],"fixed noise clock ignores tonal pitch");
  check(x.noisePhase[1]!=y.noisePhase[1]&&x.noisePhase[2]==y.noisePhase[2],"fixed noise remains local to the selected operator");
  check(a->phase(0)!=b->phase(0),"fixed noise leaves tonal transposition active");
  b->setNoise(1.,12.,0.,0.);a->clockSilent(12000);b->clockSilent(12000);check(a->snapshot().noisePhase[0]!=b->snapshot().noisePhase[0],"fixed noise pitch remains adjustable");
 }
 // PollyTracker uses OSC3 pulse as a digital sequencer clock. Audio wavetable
 // ringing must never produce intermediate readback values or extra edges.
 for(double rate:{44100.,48000.,96000.})for(bool model:{false,true}){
  auto normal=std::make_unique<SidRegisterSynth>();auto silent=std::make_unique<SidRegisterSynth>();
  for(auto* d:{normal.get(),silent.get()}){d->prepare(985248.,rate);d->setModel(model);d->write(18,0x49);d->write(14,0x70);d->write(15,0);d->write(16,0);d->write(17,7);check(d->read(27)==255,"OSC3 TEST pulse high");d->write(18,0x41);}
  for(unsigned cycle=0;cycle<310000;cycle+=37){
   const auto expected=(((std::uint64_t(cycle)*112u)&0xffffffu)>>12)>=0x700u?255:0;
   check(normal->read(27)==expected,"OSC3 raw pulse comparator");check(silent->read(27)==expected,"OSC3 silent seek comparator");
   normal->clock(37,[](double){});silent->clockSilent(37);
  }
 }

 // 0.99.10 TEST03: independent input drive and output trim.
 for(double rate:{44100.,48000.,96000.})for(bool model:{false,true}){
  auto energy=[&](double in,double out){auto storage=std::make_unique<SidRegisterSynth>();auto& d=*storage;d.prepare(985248.,rate);d.setModel(model);d.setVoice(3,1.,true);d.setOutputRouting({1,2,3,4,5});d.setFilterIO(in,out);
   d.write(0,0x68);d.write(1,0x1d);d.write(5,0);d.write(6,0xf0);d.write(4,0x21);d.write(21,0);d.write(22,120);d.write(23,1);d.write(24,0x1f);
   double e=0.;unsigned n=0;d.clockFrame(985248/4,[&](const SidAudioFrame& x){check(std::isfinite(x[8]),"filter gain finite");if(++n>rate*.10)e+=x[8]*x[8];check(x[0]==0,"filter gains do not duplicate Main");});return e;};
  const double neutral=energy(0,0), quiet=energy(-12,0), trimmed=energy(0,-12);
  check(neutral>0.001&&quiet<neutral*.3&&trimmed<neutral*.3,"independent filter gain controls");
 }
 // Individual stereo stems: a filtered oscillator moves from Op1 to Filter;
 // the volume DAC goes only to Digi and respects pan and mute.
 for(bool model:{false,true}){
  auto energy=[&](unsigned route,bool digi,bool muteDigi,double resonance){
   auto storage=std::make_unique<SidRegisterSynth>(); auto& d=*storage;d.prepare(985248,44100);d.setModel(model);d.setVoice(3,1.,muteDigi,-1.);
   d.setFilter(0.,resonance,0,0,0,false);
   d.write(0,0x68);d.write(1,0x1d);d.write(5,0);d.write(6,0xf0);d.write(4,digi?0:0x21);
   d.write(21,0);d.write(22,model?59:23);d.write(23,0xf0|route);d.write(24,0x1f);
   std::array<double,14> e{};
   for(int n=0;n<8000;++n){if(digi)d.write(24,n%2?0x1f:0x10);d.clockFrame(160,[&](const SidAudioFrame& x){if(n>4000)for(unsigned c=0;c<14;++c){check(std::isfinite(x[c]),"finite stems");e[c]+=x[c]*x[c];}});}return e;
  };
  auto dry=energy(0,false,true,0.),filtered=energy(1,false,true,0.),res=energy(1,false,true,1.),digi=energy(0,true,false,0.),muted=energy(0,true,true,0.);
  check(dry[2]>0.01&&dry[8]<dry[2]*.001,"dry op1 stem");
  check(filtered[8]>.01&&filtered[2]<filtered[8]*.001,"shared filter stem");
  check(digi[10]>.01&&digi[11]<digi[10]*.001&&digi[2]<digi[10]*.001,"isolated digi stem and pan");
  check(muted[10]<digi[10]*.001,"digi stem mute");
  std::cout<<"Model "<<model<<" resonance stem energy "<<filtered[8]<<" -> "<<res[8]<<'\n';
  check(res[8]>filtered[8]*1.05,"resonance remains effective at register maximum");
 }
 // TEST10: exact all-Main parity, exclusive routing and summing.
 for(bool model:{false,true}){
  auto legacyStorage=std::make_unique<SidRegisterSynth>(); auto mainStorage=std::make_unique<SidRegisterSynth>();
  auto combinedStorage=std::make_unique<SidRegisterSynth>(); auto splitStorage=std::make_unique<SidRegisterSynth>();
  auto& legacy=*legacyStorage; auto& main=*mainStorage; auto& combined=*combinedStorage; auto& split=*splitStorage;
  for(auto* d:{&legacy,&main,&combined,&split}){
   d->prepare(985248,44100);d->setModel(model);d->setVoice(3,1.,true);
   for(unsigned v=0;v<2;++v){unsigned base=7*v;d->write(base,0x68+v*15);d->write(base+1,0x1d+v*2);d->write(base+5,0);d->write(base+6,0xf0);d->write(base+4,0x21);}
   d->write(24,15);
  }
  main.setOutputRouting({0,0,0,0,0});combined.setOutputRouting({1,1,1,1,1});split.setOutputRouting({1,2,1,1,1});
  std::array<double,6> energy{};
  for(int n=0;n<1500;++n){SidAudioFrame a{},b{},c{},d{};
   legacy.clockFrame(23,[&](const SidAudioFrame& x){a=x;});main.clockFrame(23,[&](const SidAudioFrame& x){b=x;});combined.clockFrame(23,[&](const SidAudioFrame& x){c=x;});split.clockFrame(23,[&](const SidAudioFrame& x){d=x;});
   for(unsigned ch=0;ch<2;++ch){check(a[ch]==b[ch],"all Main bit-exact");check(a[ch]==c[2+ch],"two ops on same pair preserve full mix");check(c[ch]==0&&d[ch]==0,"empty main exact zero");}
   for(unsigned j=0;j<6;++j)energy[j]+=d[j*2]*d[j*2];
   for(unsigned j=2;j<14;++j)check(b[j]==0,"no duplicate auxiliary signal");
   for(unsigned j=4;j<14;++j)check(c[j]==0,"no duplicate combined signal");
  }
  check(energy[1]>.01&&energy[2]>.01&&energy[0]==0&&energy[3]==0&&energy[4]==0&&energy[5]==0,"split outputs exclusive");
  check(!split.setOutputRouting({1,2,1,1,1}),"unchanged routes preserve state");
  check(split.setOutputRouting({6,6,6,6,6}),"live route change");
  split.clockFrame(100,[&](const SidAudioFrame& x){for(unsigned j=0;j<12;++j)check(x[j]==0,"old output instantly silent");});
  auto filteredStorage=std::make_unique<SidRegisterSynth>(); auto& filtered=*filteredStorage;filtered.prepare(985248,44100);filtered.setModel(model);filtered.setOutputRouting({1,1,1,4,5});
  filtered.write(0,0x68);filtered.write(1,0x1d);filtered.write(5,0);filtered.write(6,0xf0);filtered.write(4,0x21);filtered.write(22,60);filtered.write(23,1);
  std::array<double,6> e{};for(int n=0;n<6000;++n){filtered.write(24,n%2?0x1f:0x10);filtered.clockFrame(80,[&](const SidAudioFrame& x){if(n>3000)for(unsigned j=0;j<6;++j)e[j]+=x[2*j]*x[2*j];});}
  check(e[0]==0&&e[2]==0&&e[3]==0&&e[4]>.001&&e[5]>.001&&e[1]<e[4]*.001,"filter and digi exclusive destination");
 }
 // TEST22: all seven mixed masks containing Pulse, with actual 12-bit
 // register writes, an active envelope and the real native audio output.
 auto pwmStorage=std::make_unique<SidRegisterSynth>();auto& pwm=*pwmStorage;
 for(double rate:{44100.,48000.,96000.}){
  pwm.prepare(985248.,rate);
  for(bool model:{false,true})for(unsigned mask:{5u,6u,7u,12u,13u,14u,15u}){
   double minRms=10.,maxRms=0.;
   for(unsigned width:{0u,4u,41u,410u,1024u,2048u,3072u,3686u,4055u,4092u,4095u}){
    pwm.reset();pwm.setModel(model);pwm.setVoice(3,1.,true);
    pwm.write(0,0x68);pwm.write(1,0x1d);pwm.write(2,width&255);pwm.write(3,width>>8);
    pwm.write(5,0);pwm.write(6,0xf0);pwm.write(24,15);pwm.write(4,(mask<<4)|1);
    unsigned n=0,count=0;double sum=0.,energy=0.;
    pwm.clockFrame(985248/10,[&](const SidAudioFrame& x){
     check(std::isfinite(x[0]),"finite mixed PWM output");
     if(++n>rate*.03){sum+=x[0];energy+=x[0]*x[0];++count;}
    });
    const double dc=sum/count,rms=std::sqrt(std::max(0.,energy/count-dc*dc));
    minRms=std::min(minRms,rms);maxRms=std::max(maxRms,rms);
   }
   check(maxRms>1e-5&&std::isfinite(minRms),"combined PWM finite and audible at some widths");
  }
  std::cout<<rate<<" Hz: all seven mixed Pulse masks on both SID models passed\n";
 }
 // Audio-only Ring/Sync: the raw oscillator and ADSR readback never change.
 for(unsigned mode=0;mode<3;++mode){
  auto dry=std::make_unique<SidRegisterSynth>(),wet=std::make_unique<SidRegisterSynth>();
  for(auto* d:{dry.get(),wet.get()}){d->prepare(985248.,48000.);d->setModel(false);d->write(24,15);d->setVoice(3,0.,true);for(unsigned op=0;op<3;++op){d->write(op*7,0x68+op*31);d->write(op*7+1,0x1d+op*7);d->write(op*7+5,0);d->write(op*7+6,0xf0);d->write(op*7+4,0x11);}d->setVoice(1,1.,true);d->setVoice(2,1.,true);}
  SidFragmentEnvelopeBank cfg;if(mode==1)cfg.voice[0].ring=2;if(mode==2)cfg.voice[0].sync=2;wet->setFragmentEnvelope(cfg);
  bool changed=false;for(int n=0;n<200;++n){std::vector<SidAudioFrame> x,y;dry->clockFrame(200,[&](const auto& a){x.push_back(a);});wet->clockFrame(200,[&](const auto& a){y.push_back(a);});changed|=x!=y;const auto a=dry->snapshot(),b=wet->snapshot();check(a.registers==b.registers,"raw registers unchanged");for(unsigned op=0;op<3;++op)for(unsigned j:{2u,3u,5u,6u,7u,8u,9u,10u})check(a.voices[op*11+j]==b.voices[op*11+j],"raw phase/noise/envelope unchanged");}
  check(changed==(mode!=0),"Ring/Sync override audible, Original exact");
 }
 // Filter AHDSR modulates cutoff only; independent voice envelopes preserve raw levels.
 {
  auto a=std::make_unique<SidRegisterSynth>(),b=std::make_unique<SidRegisterSynth>();
  for(auto* d:{a.get(),b.get()}){d->prepare(985248.,48000.);d->setModel(false);d->setVoice(3,0.,true);d->write(0,0x68);d->write(1,0x1d);d->write(5,0);d->write(6,0xf0);d->write(4,0x21);d->write(22,16);d->write(23,1);d->write(24,0x1f);}
  SidFragmentEnvelopeBank cfg;cfg.filter.mode=1;cfg.filterDepth=80;cfg.filter.attack=0;b->setFragmentEnvelope(cfg);double difference=0;
  for(int n=0;n<100;++n){std::vector<SidAudioFrame> x,y;a->clockFrame(200,[&](const auto& v){x.push_back(v);});b->clockFrame(200,[&](const auto& v){y.push_back(v);});for(size_t i=0;i<x.size();++i)difference+=std::abs(x[i][0]-y[i][0]);check(a->envelope(0)==b->envelope(0),"Filter ENV preserves raw ADSR");}
  check(difference>0.001,"Filter envelope audible");
 }
 std::cout<<"Fragment Ring/Sync, raw SID independence and Filter Envelope: OK\n";
 std::cout<<"Native register DSP: PAL clock, waveform pitch, ADSR delay, gate, TEST and non-destructive mute passed\n";
}
