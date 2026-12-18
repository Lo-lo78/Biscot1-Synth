// SPDX-License-Identifier: AGPL-3.0-or-later
#include "CompilerLabProjectInput.h"
#include "TrackerC64CycleMeasure.h"
#include <chrono>
#include <iomanip>
#include <iostream>
#include <set>
using namespace biscot;
using namespace biscot::compilerlab;
using namespace biscot::c64tracker;
using namespace libsidplayfp;
namespace {
using Path=std::filesystem::path;
struct Header {
 std::string bytes; unsigned version=0,offset=0,load=0,init=0,play=0,songs=0,selected=1,flags=0,second=0,third=0;uint32_t speed=0;int duration=-1;
 explicit Header(const Path& p):bytes(readFile(p)){
  require(bytes.size()>=118&&bytes.starts_with("PSID"),"Only PSID files supported by the flat-bus analyzer");
  auto b=[&](size_t i){return unsigned(uint8_t(bytes.at(i)));};auto be=[&](size_t i){return b(i)*256+b(i+1);};version=be(4);offset=be(6);load=be(8);init=be(10);play=be(12);songs=be(14);selected=be(16);speed=(uint32_t(be(18))<<16)|be(20);
  require(version>=1&&version<=4&&offset>=(version==1?118u:124u)&&offset<bytes.size()&&songs>=1&&selected>=1&&selected<=songs,"Invalid or unsupported PSID header");
  if(version>=2){flags=be(118);if(version>=3)second=b(122);if(version>=4)third=b(123);}
  if(!load){require(bytes.size()-offset>2,"Missing load address");load=b(offset)+256*b(offset+1);offset+=2;}if(!init)init=load;
  require(bytes.size()-offset<=65536-load,"PSID image exceeds RAM");duration=nativeSidEmbeddedLengthMs(reinterpret_cast<const uint8_t*>(bytes.data()),bytes.size(),selected);
 }
 unsigned size()const{return unsigned(bytes.size()-offset);}unsigned frameCycles()const{return ((flags>>2)&3)==2?17095:19656;}double frameRate()const{return (((flags>>2)&3)==2?1022727.:985248.)/frameCycles();}
};
struct Timed {unsigned cycle,address,value;bool operator==(const Timed&)const=default;};
struct Trace: CPUDataBus {
 EventScheduler scheduler;std::array<uint8_t,65536> ram{};std::vector<std::vector<Timed>> frames;std::vector<Timed> initWrites;std::vector<unsigned> costs;std::map<unsigned,unsigned> counts;event_clock_t start=0;bool active=false,initializing=true,invalid=false;unsigned base2=0; bool stress=false,tracking=false; unsigned salt=0,violations=0,loadBegin=0,loadEnd=0; std::array<uint8_t,256> host{}; std::set<unsigned> zpTouched,zpRead; unsigned bssEnd=0,entry=0,restartAt=0;bool entered=false,restarting=false;std::vector<Timed> restartWrites;unsigned readViolations=0;std::set<unsigned> readOutside,writeOutside;
 void poisonBss(){if(stress)for(unsigned a=loadEnd;a<bssEnd;++a)ram[a]=uint8_t(0x5b+(a-loadEnd)*31+salt);}

 void fillHost(){for(unsigned i=2;i<256;++i){host[i]=uint8_t(i*37+salt*13+1);ram[i]=host[i];}++salt;}
 void checkHost(){if(stress)for(unsigned i=2;i<256;++i)if(ram[i]!=host[i])++violations;}
 uint8_t cpuRead(uint_least16_t a)override{if(tracking&&a==entry)entered=true;if(entered&&a<256)zpRead.insert(a);if(entered&&stress&&!(a>=0x100&&a<0x200)&&!(a>=0x400&&a<0x41a)&&!(a>=loadBegin&&a<bssEnd)&&!(a>=0xd400&&a<=0xd4ff)){++readViolations;readOutside.insert(a);}return ram[a];}
 void cpuWrite(uint_least16_t a,uint8_t v)override{
  ram[a]=v;if(entered&&a<256)zpTouched.insert(a);if(entered&&stress&&a!=0x0200&&a!=0x0201&&!(a>=0x100&&a<0x200)&&!(a>=loadBegin&&a<bssEnd)&&!(a>=0xd400&&a<=0xd418)){++violations;writeOutside.insert(a);}auto now=scheduler.getTime(EVENT_CLOCK_PHI2);
  if(a==0x0200){if(restarting){ram[0x0418]=0x0a;restarting=false;}if(stress){checkHost();fillHost();}if(active)invalid=true;active=true;initializing=false;start=now;frames.emplace_back();}
  else if(a==0x0201){checkHost();if(!active)invalid=true;else{active=false;auto n=now-start;costs.push_back(n>=12?unsigned(n-12):0u);if(restartAt&&costs.size()==restartAt){initializing=true;restarting=true;ram[0x0418]=0x05;poisonBss();}}}
  if((a>=0xd400&&a<=0xd418)||(base2&&a>=base2&&a<=base2+24)){if(active){frames.back().push_back({unsigned(now-start),a,v});++counts[a];}else if(initializing){(restarting?restartWrites:initWrites).push_back({unsigned(now),a,v});}}
 }
 void run(const Header& h,unsigned ticks,const std::function<void(unsigned)>& progress={}){require(ticks>0&&ticks<=100000,"Frames must be 1..100000");require(h.play!=0&&h.third==0&&!(h.speed&(1u<<std::min(h.selected-1,31u))),"Requires an explicit VBI Play address, at most two SIDs; CIA/RSID not supported");require(((h.flags>>2)&3)!=3,"Ambiguous PAL/NTSC timing");require(h.load>=0x0420&&h.load+h.size()<=0xd000,"Image conflicts with flat-bus harness or I/O");require(h.init>=h.load&&h.init<h.load+h.size()&&h.play>=h.load&&h.play<h.load+h.size(),"Init/Play must be in the loaded image");if(h.second){base2=0xd000+16*h.second;require(base2>=0xd420&&base2<=0xd7e0&&!(base2&31),"Unsupported second SID address");}
  loadBegin=h.load;loadEnd=h.load+h.size();if(!bssEnd)bssEnd=loadEnd;require(bssEnd>=loadEnd&&bssEnd<0xd000,"bad BSS boundary");entry=h.init;if(stress)fillHost();std::copy(h.bytes.begin()+h.offset,h.bytes.end(),ram.begin()+h.load);poisonBss();std::array<uint8_t,26> caller{0x78,0xd8,0xa2,0xff,0x9a,0xa9,uint8_t(h.selected-1),0x20,uint8_t(h.init),uint8_t(h.init>>8),0xa9,0,0x8d,0,2,0x20,uint8_t(h.play),uint8_t(h.play>>8),0xa9,0,0x8d,1,2,0x4c,0x0a,4};std::copy(caller.begin(),caller.end(),ram.begin()+0x0400);ram[0xfffc]=0;ram[0xfffd]=4;
  frames.reserve(ticks);costs.reserve(ticks);MOS6510 cpu(scheduler,*this);scheduler.reset();cpu.reset();tracking=true;try{unsigned last=0;for(uint64_t i=0;i<200000000ull&&costs.size()<ticks&&!invalid;++i){scheduler.clock();if(progress&&(i&4095u)==0){unsigned percent=unsigned(costs.size()*100/ticks);if(percent>last){last=percent;progress(percent);}}}}catch(const MOS6510::haltInstruction&){throw std::runtime_error("6510 halted");}require(!invalid&&costs.size()==ticks&&frames.size()==ticks,"Trace incomplete: routine did not return or harness conflict");
 }
};

}
int main(int argc,char** argv){try{
 // Optional independent binary-only benchmark; no zero-page claim and
 // no musical source inference for these historical exports.
 if(argc==4&&std::string_view(argv[1])=="--legacy-compare"){
  Header a(argv[2]),b(argv[3]);Trace x,y;constexpr unsigned n=10000;x.run(a,n);y.run(b,n);
  uint64_t writes=0,changed=0;bool equal=x.initWrites.size()==y.initWrites.size();
  for(size_t j=0;equal&&j<x.initWrites.size();++j)equal=x.initWrites[j].address==y.initWrites[j].address&&x.initWrites[j].value==y.initWrites[j].value;
  for(unsigned i=0;equal&&i<n;++i){if(x.frames[i].size()!=y.frames[i].size()){equal=false;break;}for(size_t j=0;j<x.frames[i].size();++j){auto u=x.frames[i][j],v=y.frames[i][j];if(u.address!=v.address||u.value!=v.value){equal=false;break;}++writes;if(u.cycle!=v.cycle)++changed;}}
  auto stats=[](const Header& h,const Trace& t){const auto end=h.duration>0?std::min(t.costs.size(),size_t(std::ceil(h.duration*h.frameRate()/1000.))):t.costs.size();
   const double mean=double(std::accumulate(t.costs.begin(),t.costs.begin()+end,uint64_t(0)))/end;
   std::cout<<"SID bytes "<<h.bytes.size()<<", loaded "<<h.size()<<", duration tag "<<h.duration<<" ms; average over "<<end<<" calls "<<mean<<" cycles, peak "<<*std::max_element(t.costs.begin(),t.costs.end())<<" cycles\n";};
  stats(a,x);stats(b,y);std::cout<<"Binary-only comparison: ordered equality "<<equal<<", writes "<<writes<<", changed Play write cycles "<<changed<<" (10000 calls)\n";return equal?0:3;
 }
 require(argc==5||argc==6,"reference candidate calls candidateBssEnd [restartAt]");Header a(argv[1]),b(argv[2]);unsigned n=unsigned(std::stoul(argv[3]));Trace x,y;y.stress=true;y.bssEnd=unsigned(std::stoul(argv[4],nullptr,0));if(argc==6)x.restartAt=y.restartAt=unsigned(std::stoul(argv[5]));x.run(a,n);y.run(b,n);auto same=[](const auto&u,const auto&v){if(u.size()!=v.size())return false;for(size_t i=0;i<u.size();++i)if(u[i].address!=v[i].address||u[i].value!=v[i].value)return false;return true;};bool init=same(x.initWrites,y.initWrites),reinit=same(x.restartWrites,y.restartWrites),play=true;unsigned long long writes=0,changed=0;int minDelta=0,maxDelta=0;for(unsigned i=0;i<n;++i){if(!same(x.frames[i],y.frames[i])){play=false;std::cout<<"First differing register/value/order call "<<i+1<<"\n";break;}writes+=x.frames[i].size();for(size_t j=0;j<x.frames[i].size();++j){int d=int(y.frames[i][j].cycle)-int(x.frames[i][j].cycle);if(d)++changed;minDelta=std::min(minDelta,d);maxDelta=std::max(maxDelta,d);}}
std::cout<<"Init ordered register/value "<<init<<"; Play ordered register/value "<<play<<"; calls "<<n<<"; writes "<<writes<<"; writes with changed cycle "<<changed<<"; nominal cycle delta min/max "<<minDelta<<"/"<<maxDelta<<"\n";std::cout<<"Host stress "<<y.stress<<"; violations "<<y.violations<<"; ZP addresses written:";for(auto v:y.zpTouched)std::cout<<" $"<<std::hex<<v;std::cout<<std::dec<<"\n";std::cout<<"ZP read addresses:";for(auto v:y.zpRead)std::cout<<" $"<<std::hex<<v;std::cout<<std::dec<<"; outside reads "<<y.readViolations<<"; reinit writes equal "<<reinit<<" ("<<y.restartWrites.size()<<")\n";for(auto v:y.readOutside)std::cout<<"Outside read $"<<std::hex<<v<<std::dec<<"\n";for(auto v:y.writeOutside)std::cout<<"Outside write $"<<std::hex<<v<<std::dec<<"\n";auto gateReport=[](const Trace& t,const char* name){std::array<bool,3> gate{};std::array<long long,3> off{-1,-1,-1};unsigned count=0,sameFrame=0;long long min=999999999,max=0;for(unsigned i=0;i<t.frames.size();++i)for(auto w:t.frames[i])if(w.address==0xd404||w.address==0xd40b||w.address==0xd412){unsigned v=(w.address-0xd404)/7;bool g=w.value&1;long long now=19656ll*i+w.cycle;if(gate[v]&&!g)off[v]=now;if(!gate[v]&&g&&off[v]>=0){auto d=now-off[v];min=std::min(min,d);max=std::max(max,d);++count;if(off[v]/19656==now/19656)++sameFrame;off[v]=-1;}gate[v]=g;}std::cout<<name<<" Gate off/on intervals "<<count<<", within frame "<<sameFrame<<", nominal min/max cycles "<<min<<"/"<<max<<"\n";};gateReport(x,"Reference");gateReport(y,"Candidate");std::cout<<"Peak all calls "<<*std::max_element(y.costs.begin(),y.costs.end())<<" cycles\n";return init&&reinit&&play&&!y.violations&&!y.readViolations&&y.zpRead.empty()&&y.zpTouched.empty()?0:1;}catch(const std::exception&e){std::cerr<<e.what()<<"\n";return 2;}}
