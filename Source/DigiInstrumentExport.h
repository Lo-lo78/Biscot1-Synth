// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "SidDigiSampler.h"
#include <filesystem>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <locale>
#include <stdexcept>
namespace biscot::digiexport {
using Bytes=std::vector<uint8_t>;
inline void u16(Bytes& b,unsigned v){b.push_back(uint8_t(v));b.push_back(uint8_t(v>>8));}
inline void u32(Bytes& b,uint32_t v){u16(b,v);u16(b,v>>16);}
inline void tag(Bytes& b,const char* s){b.insert(b.end(),s,s+4);}
inline void fixed(Bytes& b,const std::string& s,size_t n){for(size_t i=0;i<n;++i)b.push_back(i<s.size()?uint8_t(s[i]):0);}
inline void append(Bytes& b,const Bytes& x){b.insert(b.end(),x.begin(),x.end());}
inline void chunk(Bytes& b,const char* id,const Bytes& x){tag(b,id);u32(b,uint32_t(x.size()));append(b,x);if(x.size()%2)b.push_back(0);}
inline void list(Bytes& b,const char* id,const Bytes& x){Bytes q;tag(q,id);append(q,x);chunk(b,"LIST",q);}
inline void write(const std::filesystem::path& path,const Bytes& b){std::ofstream f(path,std::ios::binary);f.write(reinterpret_cast<const char*>(b.data()),std::streamsize(b.size()));if(!f)throw std::runtime_error("Cannot write exported file");}
inline Bytes wave(const DigiPCM& pcm){Bytes b;tag(b,"RIFF");u32(b,36+uint32_t(pcm.size()*2));tag(b,"WAVE");tag(b,"fmt ");u32(b,16);u16(b,1);u16(b,1);u32(b,digiSampleRate);u32(b,digiSampleRate*2);u16(b,2);u16(b,16);tag(b,"data");u32(b,uint32_t(pcm.size()*2));for(auto v:pcm)u16(b,uint16_t(v));return b;}
struct Zone {int sample,root,low,high,tune,pan,loopMode,loopStart,loopEnd;float gain,attack,hold,decay,sustain,release;};
struct Instrument {std::vector<DigiPCM> pcm;std::vector<std::string> names;std::vector<int> roots;std::vector<Zone> zones;};
inline Instrument prepare(const DigiBank& bank,float master){
 Instrument out;size_t exportedFrames=0;std::array<bool,128> claimed{};bool solo=false;for(const auto& s:bank)if(s.pcm&&s.edit[2]>.5f)solo=true;
 for(const auto& s:bank){if(!s.pcm||s.pcm->empty()||s.low<0||s.high>127||s.low>s.high)continue;
  const auto& e=s.edit;const int last=int(s.pcm->size()-1);const auto frame=[&](float v){return std::clamp(int(std::lround(last*v/100.)),0,last);};
  const int a=frame(std::min(e[7],e[8])),b=frame(std::max(e[7],e[8]));if(b<a)continue;
  auto pcm=DigiPCM(s.pcm->begin()+a,s.pcm->begin()+b+1);if(e[9]>.5f)std::reverse(pcm.begin(),pcm.end());
  int ls=std::clamp(frame(std::min(e[17],e[18])),a,b)-a,le=std::clamp(frame(std::max(e[17],e[18])),a,b)-a;
  if(e[9]>.5f){const int old=ls;ls=b-a-le;le=b-a-old;}
  // Bake only static elastic edits. Standard sample formats do not carry the
  // native live envelope-to-pan/pitch/volume modulation or elastic reader.
  const double stretch=std::clamp(double(e[22])*.01,.25,4.);
  const size_t frames=std::max<size_t>(1,size_t(std::llround(pcm.size()*stretch)));
  if(frames>digiMaxBankBytes/2-exportedFrames)throw std::runtime_error("Digi export exceeds 64 MiB after time stretch");
  exportedFrames+=frames;
  if(pcm.size()>1&&(e[22]!=100.f||e[23]!=0.f)){
   DigiPCM rendered(frames);DigiElasticReader reader;const double rate=std::pow(2.,e[23]/12.);
   for(size_t j=0;j<frames;++j){const float x=reader.tick(pcm,std::min(double(pcm.size()-1),j/stretch),1./stretch,rate,digiSampleRate,0.,double(pcm.size()-1));rendered[j]=int16_t(std::lround(std::clamp(double(x)*32768.,-32768.,32767.)));}
   const double scale=double(frames-1)/double(pcm.size()-1);ls=int(std::lround(ls*scale));le=int(std::lround(le*scale));pcm=std::move(rendered);
  }
  int loop=e[16]>.5f&&le>ls?2:e[10]>.5f?0:3;
  float gain=(e[1]>.5f||(solo&&e[2]<.5f))?0.f:std::max(0.f,e[0]*master/10000.f);
  // Muted zones remain mapped but silent. Preserve gain as a separate value.
  if(gain==0.f){std::fill(pcm.begin(),pcm.end(),0);gain=1.f;}
  const int sample=int(out.pcm.size());out.pcm.push_back(std::move(pcm));out.names.push_back(s.name.empty()?"Digi sample":s.name);out.roots.push_back(s.root);
  // Match Biscot's first mapped sample wins rule for overlapping ranges.
  for(int n=s.low;n<=s.high;){if(claimed[size_t(n)]){++n;continue;}int lo=n;while(n<=s.high&&!claimed[size_t(n)]){claimed[size_t(n)]=true;++n;}
   out.zones.push_back({sample,s.root,lo,n-1,int(std::lround(e[4]*100+e[5])),int(std::lround(e[3])),loop,ls,le,gain,e[20]==0.f?0.f:e[11],e[20]==0.f?0.f:e[12],e[20]==0.f?0.f:e[13],100.f-e[20]*(1.f-e[14]*.01f),e[15]});}
 }
 if(out.zones.empty())throw std::runtime_error("No samples assigned to MIDI keys");return out;
}
inline int level(const Zone& z){return int(std::lround(2000.*std::log10(std::max(.000001f,z.gain))));}
inline int timecents(float sec){return sec<=0?-12000:std::clamp(int(std::lround(1200.*std::log2(sec))),-12000,8000);}
inline Bytes sf2(const Instrument& p,int bank,int program){
 Bytes info,sdta,pdta,smpl,phdr,pbag,pmod,pgen,inst,ibag,imod,igen,shdr;
 Bytes vers;u16(vers,2);u16(vers,1);chunk(info,"ifil",vers);Bytes engine;fixed(engine,"EMU8000",8);chunk(info,"isng",engine);Bytes title;fixed(title,"Biscot Digi",12);chunk(info,"INAM",title);
 const auto ph=[&](const std::string& name,int pr,int ba,int bag){fixed(phdr,name,20);u16(phdr,pr);u16(phdr,ba);u16(phdr,bag);u32(phdr,0);u32(phdr,0);u32(phdr,0);};
 ph("Biscot Digi",program,bank,0);ph("EOP",0,0,1);u16(pbag,0);u16(pbag,0);u16(pbag,1);u16(pbag,0);pmod.resize(10);u16(pgen,41);u16(pgen,0);u16(pgen,0);u16(pgen,0);
 fixed(inst,"Biscot Digi",20);u16(inst,0);fixed(inst,"EOI",20);u16(inst,unsigned(p.zones.size()));imod.resize(10);
 const auto gen=[&](unsigned op,int val){u16(igen,op);u16(igen,unsigned(val));};
 // One sample header per region keeps root and loop metadata independent.
 for(size_t i=0;i<p.zones.size();++i){const auto& z=p.zones[i];const auto& pcm=p.pcm[size_t(z.sample)];
  const uint32_t start=uint32_t(smpl.size()/2);for(auto x:pcm)u16(smpl,uint16_t(int16_t(std::lround(std::clamp(double(x)*std::max(1.f,z.gain),-32768.,32767.)))));for(size_t n=pcm.size();n<48;++n)u16(smpl,0);const uint32_t end=uint32_t(smpl.size()/2);for(int j=0;j<46;++j)u16(smpl,0);
  fixed(shdr,p.names[size_t(z.sample)],20);u32(shdr,start);u32(shdr,end);u32(shdr,z.loopMode==2?start+uint32_t(z.loopStart):start+8);u32(shdr,z.loopMode==2?start+uint32_t(z.loopEnd+1):end-8);u32(shdr,digiSampleRate);shdr.push_back(uint8_t(z.root));shdr.push_back(0);u16(shdr,0);u16(shdr,1);
  u16(ibag,unsigned(igen.size()/4));u16(ibag,0);gen(43,z.low|(z.high<<8));gen(17,z.pan*5);gen(34,timecents(z.attack));gen(35,timecents(z.hold));gen(36,timecents(z.decay));gen(37,std::clamp(int(std::lround(-200.*std::log10(std::max(.000001f,z.sustain/100.f)))),0,1440));gen(38,timecents(z.loopMode==3?100.f:z.release));gen(48,std::clamp(-level(z)/10,0,1440));gen(51,std::clamp(z.tune/100,-120,120));gen(52,z.tune%100);gen(54,z.loopMode==2?3:0);gen(58,z.root);gen(53,int(i));
 }
 u16(ibag,unsigned(igen.size()/4));u16(ibag,0);gen(0,0);fixed(shdr,"EOS",20);shdr.resize(shdr.size()+26,0);
 chunk(sdta,"smpl",smpl);chunk(pdta,"phdr",phdr);chunk(pdta,"pbag",pbag);chunk(pdta,"pmod",pmod);chunk(pdta,"pgen",pgen);chunk(pdta,"inst",inst);chunk(pdta,"ibag",ibag);chunk(pdta,"imod",imod);chunk(pdta,"igen",igen);chunk(pdta,"shdr",shdr);
 Bytes body;tag(body,"sfbk");list(body,"INFO",info);list(body,"sdta",sdta);list(body,"pdta",pdta);Bytes file;tag(file,"RIFF");u32(file,uint32_t(body.size()));append(file,body);return file;
}
inline std::string filename(size_t i){std::ostringstream s;s<<"sample"<<std::setfill('0')<<std::setw(4)<<i+1<<".wav";return s.str();}
inline std::string sfz(const Instrument& p){std::ostringstream s;s.imbue(std::locale::classic());s<<"<control> default_path=Samples/\n";for(const auto& z:p.zones){s<<"<region> sample="<<filename(size_t(z.sample))<<" lokey="<<z.low<<" hikey="<<z.high<<" pitch_keycenter="<<z.root<<" transpose="<<z.tune/100<<" tune="<<z.tune%100<<" volume="<<std::clamp(level(z)/100.,-144.,48.)<<" pan="<<z.pan<<" ampeg_attack="<<z.attack<<" ampeg_hold="<<z.hold<<" ampeg_decay="<<z.decay<<" ampeg_sustain="<<z.sustain<<" ampeg_release="<<z.release<<" loop_mode="<<(z.loopMode==2?"loop_sustain":z.loopMode==3?"one_shot":"no_loop");if(z.loopMode==2)s<<" loop_start="<<z.loopStart<<" loop_end="<<z.loopEnd;s<<'\n';}return s.str();}
inline std::string xmlEscape(const std::string& s){std::string r;for(char c:s){switch(c){case '&':r+="&amp;";break;case '<':r+="&lt;";break;case '>':r+="&gt;";break;case '"':r+="&quot;";break;default:if(uint8_t(c)>=32)r+=c;}}return r;}
inline std::string hash(const Bytes& data){uint64_t h=14695981039346656037ull;for(auto c:data){h^=c;h*=1099511628211ull;}std::ostringstream s;s<<std::hex<<std::setw(16)<<std::setfill('0')<<h;return s.str();}
// LSFX v5 self-contained sequential project container, accepted by LSFX 0.99.6.
inline void lsfx(const std::filesystem::path& file,const Instrument& p){std::vector<Bytes> audio;std::ostringstream s;s<<"<?xml version=\"1.0\" encoding=\"UTF-8\"?><LSFXInstrument version=\"5\" name=\"Biscot Digi\" format=\"sfz\"><Samples>";
 for(size_t i=0;i<p.pcm.size();++i){audio.push_back(wave(p.pcm[i]));s<<"<Sample name=\""<<xmlEscape(p.names[i])<<"\" extension=\"wav\" root=\""<<p.roots[i]<<"\" bytes=\""<<audio.back().size()<<"\" hash=\""<<hash(audio.back())<<"\"/>";}
 s<<"</Samples><Draft name=\"Biscot Digi\" format=\"sfz\"><Refs>";for(size_t i=0;i<audio.size();++i)s<<"<Ref id=\""<<i<<"\" name=\""<<xmlEscape(p.names[i])<<"\" root=\""<<p.roots[i]<<"\"/>";s<<"</Refs><Zones>";
 for(const auto& z:p.zones)s<<"<Zone sample=\""<<z.sample<<"\" root=\""<<z.root<<"\" low=\""<<z.low<<"\" high=\""<<z.high<<"\" lowVel=\"1\" highVel=\"127\" level=\""<<std::clamp(level(z),-14400,4800)<<"\" pan=\""<<z.pan<<"\" pitch=\""<<std::clamp(z.tune,-4800,4800)<<"\" loopMode=\""<<z.loopMode<<"\" loopStart=\""<<z.loopStart<<"\" loopEnd=\""<<z.loopEnd<<"\" ampAttack=\""<<std::lround(z.attack*1000)<<"\" ampHold=\""<<std::lround(z.hold*1000)<<"\" ampDecay=\""<<std::lround(z.decay*1000)<<"\" ampSustain=\""<<std::lround(z.sustain)<<"\" ampRelease=\""<<std::lround(z.release*1000)<<"\"/>";
 s<<"</Zones></Draft><Programs/></LSFXInstrument>";auto manifest=s.str();std::ofstream f(file,std::ios::binary);f.write("LSFXRAW1",8);for(int i=0;i<8;++i)f.put(char(uint64_t(manifest.size())>>(8*i)));f.write(manifest.data(),std::streamsize(manifest.size()));for(const auto& x:audio)f.write(reinterpret_cast<const char*>(x.data()),std::streamsize(x.size()));if(!f)throw std::runtime_error("Cannot write LSFX instrument");}
}
