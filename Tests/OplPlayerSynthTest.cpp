// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../Source/SidNativeSession.h"
#include "../Source/SidOfflineRender.h"
#include "../Source/OplSynthParameters.h"
#include <iostream>
#include <fstream>
#include <set>
#include <cassert>
using namespace biscot;
static void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
// A sustained full-level sine carrier is the fixed FM reference.
static double referenceOpl(double rate,float master){
 BiscotOpl2 fm;fm.prepare(rate);fm.initSynth();auto c=oplOriginalControls();c[0]=master;fm.setControls(c);
 fm.write(0x20,0x21);fm.write(0x23,0x21);fm.write(0x40,63);fm.write(0x43,0);
 fm.write(0x60,0xf0);fm.write(0x63,0xf0);fm.write(0x80,8);fm.write(0x83,8);fm.note(0,69,0,true);
 double sum=0,sq=0;unsigned n=unsigned(rate);
 for(unsigned i=0;i<2*n;++i){auto f=fm.sample();check(f[0]==f[1],"Centered FM changed");if(i>=n){sum+=f[0];sq+=double(f[0])*f[0];}}
 return std::sqrt(std::max(0.,sq/n-(sum/n)*(sum/n)));
}
static double referenceSid(double rate,bool model,unsigned waveform){
 auto s=std::make_unique<SidRegisterSynth>();s->prepare(985248.,rate);s->setModel(model);s->setVoice(3,0.,true);
 const unsigned freq=unsigned(std::lround(440.*16777216./985248.));
 s->write(0,freq&255);s->write(1,freq>>8);s->write(5,0);s->write(6,0xf0);s->write(24,15);s->write(4,waveform|1);
 double sum=0,sq=0;unsigned i=0,n=0;
 s->clockStereo(985248*2,[&](double l,double){if(i++>=unsigned(rate)){sum+=l;sq+=l*l;++n;}});
 return std::sqrt(std::max(0.,sq/n-(sum/n)*(sum/n)));
}
static void calibrationTest(){
 for(double rate:{44100.,48000.,96000.}){
  const auto fm=referenceOpl(rate,100);
  check(fm>.20&&fm<.22,"FM reference amplitude");
  check(std::abs(referenceOpl(rate,50)/fm-.5)<1e-6&&referenceOpl(rate,0)==0.,"FM master law");
  for(bool model:{false,true})for(unsigned waveform:{0x10u,0x20u}){
   const auto sid=referenceSid(rate,model,waveform);
   check(std::abs(20.*std::log10(fm/sid))<1.5,"FM/SID single-voice reference differs by over 1.5 dB");
  }
 }
}
static std::vector<uint8_t> fixture(bool sidTone=false){
 std::vector<uint8_t> b(124);b[0]='P';b[1]='S';b[2]='I';b[3]='D';b[5]=5;b[7]=124;b[8]=b[10]=0x10;b[15]=b[17]=1;b[118]=8;b[119]=0x24;
 auto reg=[&](uint8_t a,uint8_t v){b.insert(b.end(),{0xa9,a,0x8d,0x40,0xdf,0xa9,v,0x8d,0x50,0xdf});};
 reg(1,32);reg(0x20,0x21);reg(0x23,0x21);reg(0x40,24);reg(0x43,0);reg(0x60,0xf5);reg(0x63,0xf5);reg(0x80,0x48);reg(0x83,0x48);reg(0xc0,0);reg(0xa0,0x44);reg(0xb0,0x32);
 if(sidTone){auto sid=[&](uint8_t a,uint8_t v){b.insert(b.end(),{0xa9,v,0x8d,a,0xd4});};sid(24,15);sid(0,0x00);sid(1,0x20);sid(5,0);sid(6,0xf0);sid(4,0x21);}
 b.push_back(0x60);b[12]=0x10;b[13]=uint8_t(b.size()-124);b.push_back(0x60);return b;
}
static void renderTest(const std::vector<uint8_t>& b,unsigned blocks){
 auto a=std::make_unique<SidNativeSession>(b,44100),m=std::make_unique<SidNativeSession>(b,44100);
 check(a->hasOpl(),"FM-YAM header was not recognized");
 auto c=oplOriginalControls();c[0]=0;m->setOplControls(c);
 std::array<float,256> l{},r{},x{},y{};double energy=0,baseEnergy=0,peak=0,fmPeak=0;
 for(unsigned i=0;i<blocks;++i){check(a->render(l.data(),r.data(),256,1)&&m->render(x.data(),y.data(),256,1),"C64 render failed");for(unsigned k=0;k<256;++k){check(std::isfinite(l[k])&&std::isfinite(r[k]),"Nonfinite output");const auto d=l[k]-x[k];energy+=d*d;baseEnergy+=x[k]*x[k];peak=std::max(peak,double(std::abs(l[k])));fmPeak=std::max(fmPeak,double(std::abs(d)));}}
 check(a->oplDevice()->writeCount()>0&&energy>1e-5,"Missing audible FM contribution");
 std::cout<<"FM writes="<<a->oplDevice()->writeCount()<<" FM RMS="<<std::sqrt(energy/(256*blocks))<<" SID RMS="<<std::sqrt(baseEnergy/(256*blocks))<<" FM peak="<<fmPeak<<" mix peak="<<peak<<"\n";
}
static void hybridMixerTest(){
 const auto data=fixture(true);auto baseline=std::make_unique<SidNativeSession>(data,44100);
 auto explicitUnity=std::make_unique<SidNativeSession>(data,44100),fmOnly=std::make_unique<SidNativeSession>(data,44100),sidOnly=std::make_unique<SidNativeSession>(data,44100),muted=std::make_unique<SidNativeSession>(data,44100);
 explicitUnity->setChipGain(1.f);fmOnly->setChipGain(0.f);muted->setChipGain(0.f);
 auto c=oplOriginalControls();c[0]=0.f;sidOnly->setOplControls(c);muted->setOplControls(c);
 double sidEnergy=0.,fmEnergy=0.;std::array<std::array<float,256>,5> l{},r{};
 for(unsigned block=0;block<40;++block){std::array<SidNativeSession*,5> engines{baseline.get(),explicitUnity.get(),fmOnly.get(),sidOnly.get(),muted.get()};
  for(unsigned k=0;k<engines.size();++k)check(engines[k]->render(l[k].data(),r[k].data(),256,1.f),"hybrid mixer render");
  check(l[0]==l[1]&&r[0]==r[1],"unity changed existing render");
  for(unsigned i=0;i<256;++i){check(std::abs(l[0][i]-l[2][i]-l[3][i])<1.e-6f&&std::abs(r[0][i]-r[2][i]-r[3][i])<1.e-6f,"independent SID and FM sum");
   check(l[4][i]==0.f&&r[4][i]==0.f,"independent mixer zero");sidEnergy+=l[3][i]*l[3][i];fmEnergy+=l[2][i]*l[2][i];}
 }
 check(sidEnergy>.01&&fmEnergy>.01,"both hybrid sources must be audible");
 SidMixSnapshot p{};for(size_t i=0;i<p.size();++i)p[i]=sidPlayerParameters[i].initial;p[sidChipVolumeFirst]=0;p[sidMasterVolumeIndex]=0;
 SidOfflineRender render(data,44100,1,p,120.);SidOfflineRender::AudioBlock out{};
 for(unsigned block=0;block<40;++block){check(render.renderBuses(out,256),"offline mixed render");for(const auto& ch:out)for(float s:ch)check(s==0.f,"Song Volume zero must silence FM and SID");}
 p[sidMasterVolumeIndex]=100;render.applyMix(p,120.);double offlineFm=0;
 for(unsigned block=0;block<40;++block){check(render.renderBuses(out,256),"offline FM render");for(float s:out[0])offlineFm+=s*s;}
 check(offlineFm>.01,"offline FM is audible after Song Volume is restored");
 std::cout<<"Hybrid mixer: bit-identical unity, independent SID/FM, song mute OK\n";
}
static void fmVoiceSendsTest(){
 BiscotOpl2 original,expanded;original.prepare(48000.);expanded.prepare(48000.);original.initSynth();expanded.initSynth();
 for(unsigned v=0;v<oplVoices;++v){original.note(v,48+int(v),0.,true);expanded.note(v,48+int(v),0.,true);}
 std::array<double,oplVoices> energy{};for(int n=0;n<4096;++n){OplVoiceTaps taps{};auto a=original.sample(),b=expanded.sample(&taps);check(a==b,"OPL taps changed original mix");for(unsigned c=0;c<2;++c){double sum=0;for(unsigned v=0;v<oplVoices;++v){const auto x=taps[2*v+c];sum+=x;energy[v]+=x*x;}check(std::abs(sum-b[c])<2.e-6,"Nine channel taps do not sum to FM mix");}}
 for(auto e:energy)check(e>.01,"Missing FM channel tap");
 AdlibTimeline t;constexpr unsigned reg[][2]={{1,32},{0x20,0x21},{0x23,0x21},{0x40,24},{0x43,0},{0x60,0xf5},{0x63,0xf5},{0x80,0x48},{0x83,0x48},{0xa0,0x44},{0xb0,0x32}};
 for(auto& q:reg)t.write(q[0],q[1]);t.wait(1.);
 for(const auto& data:{fixture(true),t.encode()}){
  SidNativeSession session(data,44100.);session.setChipGain(0.f);SidFxTapBlock taps{};std::array<float,256> l{},r{};double e=0.;
  for(int n=0;n<16;++n){check(session.render(l.data(),r.data(),256,1.f,{},nullptr,{},sidFxTapPointers(taps)),"FM native tap render");for(unsigned j=0;j<256;++j){check(l[j]==taps[sidRegisterFxTapChannels][j],"FM native voice 1 taps differ from dry");for(unsigned c=sidRegisterFxTapChannels+2;c<sidFxTapChannels;++c)check(taps[c][j]==0.f,"Inactive FM channel leaked");e+=l[j]*l[j];}}
  check(e>.01,"Native FM source silent");
  SidMixSnapshot m{};for(size_t j=0;j<m.size();++j)m[j]=sidPlayerParameters[j].initial;m[sidChipVolumeFirst]=0;m[sidFxModeIndex(0)]=1;m[sidOplFxSendIndex(0,0)]=100;
  SidOfflineRender offline(data,44100.,1,m,120.);SidOfflineRender::AudioBlock out{};e=0.;
  for(int n=0;n<16;++n){check(offline.renderBuses(out,256,nullptr,&taps),"Offline FM tap render");SidFxRoutingBlock routing{};sidBuildFxRouting(routing,taps,256,m);for(unsigned j=0;j<256;++j){check(std::abs(out[0][j]-routing.input[0][0][j])<1.e-6f,"Offline voice send differs from dry");e+=out[0][j]*out[0][j];}}
  check(e>.01,"Offline FM send silent");
 }
 std::cout<<"Nine FM taps, hybrid and AdLib live/offline routing, exact dry mix OK\n";
}
int main(int argc,char** argv){try{
 hybridMixerTest();
 fmVoiceSendsTest();
 calibrationTest();
 std::set<std::string> ids;for(const auto& d:sidPlayerParameters)check(d.id&&ids.insert(d.id).second,"Invalid/duplicate player parameter");
 for(unsigned i=0;i<oplCount;++i)check(oplOriginalControls()[i]==sidPlayerParameters[sidOplFirst+i].initial,"Player Original mismatch");
 BiscotOpl2 fm;fm.prepare(44100);fm.write(2,255);fm.write(4,1);fm.advanceTimers(.0002);check((fm.readStatus()&0xc0)==0xc0,"OPL timer 1");fm.write(4,128);check(!(fm.readStatus()&0xe0),"OPL IRQ clear");
 fm.initSynth();fm.note(0,60,0,true);double energy=0.;for(int i=0;i<6000;++i){auto f=fm.sample();energy+=f[0]*f[0];}check(energy>1e-5,"FM note is silent");
 OplMidiSynth synth;synth.prepare(44100);OplControls p{};for(unsigned i=0;i<oplCount;++i)p[i]=oplSynthDefs[i].initial;std::array<unsigned,9> modes{},custom{};
 synth.configure(true,p,1,modes,custom);check(synth.voicesForChannel(7)==5&&synth.voicesForChannel(8)==4,"Group layout");check(!synth.channel(6)&&synth.channel(7)&&!synth.channel(16),"MIDI channel isolation");
 for(unsigned n=60;n<65;++n)synth.midi(7,0x90,n,100);synth.midi(8,0x90,72,127);check(synth.noteAt(0)==60&&synth.noteAt(4)==64&&synth.noteAt(5)==72,"Poly allocator");
 synth.midi(7,0xb0,64,127);synth.midi(7,0x80,60,0);check(synth.noteAt(0)==60,"Sustain");synth.midi(7,0xb0,64,0);check(synth.noteAt(0)==-1,"Sustain release");
 modes[0]=oplUnison;synth.configure(true,p,1,modes,custom);synth.midi(7,0x90,62,127);for(unsigned i=0;i<5;++i)check(synth.noteAt(i)==62,"Unison group");
 synth.midi(7,0x90,67,127);synth.midi(7,0x80,67,0);check(synth.noteAt(0)==62,"Last note priority");
 modes[0]=oplLayer;synth.configure(true,p,1,modes,custom);synth.midi(7,0x90,64,127);for(unsigned i=0;i<5;++i)check(synth.noteAt(i)==64,"Layer group");
 custom={2,0,4,0,0,0,0,0,8};synth.configure(true,p,5,modes,custom);check(synth.voicesForChannel(7)==2&&synth.voicesForChannel(9)==4&&synth.voicesForChannel(15)==3,"Custom layout clamp");
 synth.midi(9,0x90,64,100);energy=0;for(int i=0;i<2048;++i){auto f=synth.sample();energy+=f[0]*f[0];}check(energy>1e-5,"MIDI synth silent");synth.suspend();check(synth.sample()[0]==0,"Disabled FM output");
 auto b=fixture();renderTest(b,80);
 auto a=std::make_unique<SidNativeSession>(b,44100),seek=std::make_unique<SidNativeSession>(b,44100);
 double pos=0;while(pos<44100*.15){double x=0;check(a->scanSilent(44100*.15-pos,x)&&x>0,"FM silent scan");pos+=x;}
 SidNativeSession::SeekState checkpoint;check(a->saveSeekState(checkpoint)&&seek->restoreSeekState(checkpoint),"FM seek checkpoint");std::array<float,256> l{},r{},x{},y{};
 check(a->render(l.data(),r.data(),256,1)&&seek->render(x.data(),y.data(),256,1),"Restored render");double error=0;for(unsigned i=0;i<256;++i)error+=std::abs(l[i]-x[i]);check(error<1e-5,"FM checkpoint not repeatable");
 auto mix=SidMixSnapshot{};for(size_t i=0;i<mix.size();++i)mix[i]=sidPlayerParameters[i].initial;auto offline=std::make_unique<SidOfflineRender>(b,44100.,1,mix,125.,false);SidOfflineRender::AudioBlock audio{};check(offline->renderBuses(audio,256),"Offline FM audio");
 if(argc>1){std::ifstream in(argv[1],std::ios::binary);std::vector<uint8_t> data((std::istreambuf_iterator<char>(in)),{});check(!data.empty(),"Missing supplied file");renderTest(data,1000);}
 std::cout<<"OPL timer, register-driven audio, Original, seek state, offline and MIDI groups OK\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
