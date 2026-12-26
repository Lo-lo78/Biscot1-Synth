// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "BiscotOpl2.h"
#include <vector>
#include <span>
#include <string_view>
#include <stdexcept>
#include <cstring>
namespace biscot {
inline constexpr size_t adlibMaxBytes=32*1024*1024;
inline constexpr std::string_view adlibExtensions="*.imf;*.wlf;*.adlib;*.dro;*.raw;*.vgm;*.vgz;*.bopl";
inline bool isAdlibTimeline(std::span<const uint8_t> b){return b.size()>=12&&!std::memcmp(b.data(),"BOP1",4);}
struct AdlibEvent {uint32_t us;uint8_t reg,value;};
struct AdlibTimeline {
 std::vector<AdlibEvent> events;double seconds=0;
 void write(unsigned r,unsigned v){if(r>255||v>255||events.size()>=5000000||seconds>1800)throw std::runtime_error("Unsupported or oversized OPL2 stream");events.push_back({uint32_t(std::llround(seconds*1000000.)),uint8_t(r),uint8_t(v)});}
 void wait(double s){if(!std::isfinite(s)||s<0||seconds+s>1800)throw std::runtime_error("Invalid or oversized AdLib timing");seconds+=s;}
 uint32_t durationUs()const{return uint32_t(std::llround(seconds*1000000.));}
 std::vector<uint8_t> encode()const{if(events.empty()||seconds<=0)throw std::runtime_error("No playable OPL2 events");std::vector<uint8_t> b{'B','O','P','1'};auto put=[&](uint32_t x){for(int i=0;i<4;++i)b.push_back(uint8_t(x>>(8*i)));};put(durationUs());put(uint32_t(events.size()));for(auto e:events){put(e.us);b.push_back(e.reg);b.push_back(e.value);}return b;}
};
inline uint32_t adlibLE(std::span<const uint8_t> b,size_t p,unsigned n){if(n>4||p>b.size()||n>b.size()-p)throw std::runtime_error("Truncated AdLib file");uint32_t x=0;for(unsigned i=0;i<n;++i)x|=uint32_t(b[p+i])<<(8*i);return x;}
inline AdlibTimeline decodeAdlib(std::span<const uint8_t> b,std::string_view ext){
 AdlibTimeline t;if(b.empty()||b.size()>adlibMaxBytes)throw std::runtime_error("Invalid AdLib size");auto u=[&](size_t p,unsigned n=1){return adlibLE(b,p,n);};
 if(isAdlibTimeline(b)){const auto dur=u(4,4),count=u(8,4);if(count>5000000||b.size()!=12+size_t(count)*6||dur>1800000000||!dur||!count)throw std::runtime_error("Invalid BOPL stream");uint32_t prev=0;for(size_t p=12;p<b.size();p+=6){auto at=u(p,4);if(at<prev||at>dur)throw std::runtime_error("Invalid BOPL time");t.events.push_back({at,b[p+4],b[p+5]});prev=at;}t.seconds=dur/1e6;return t;}
 if(ext==".imf"||ext==".wlf"||ext==".adlib"){
  // Headerless type 0 or length-prefixed type 1, common 700/560 Hz variants.
  size_t p=0,end=b.size();const auto len=u(0,2);if(len&&len%4==0&&len<=b.size()-2&&b.size()%4!=0){p=2;end=2+len;}if((end-p)%4)throw std::runtime_error("Invalid IMF record length");const double hz=ext==".wlf"?700.:560.;// IMF commonly 560 Hz; files do not encode rate.
  for(;p<end;p+=4){t.write(u(p),u(p+1));t.wait(u(p+2,2)/hz);}
 }else if(ext==".raw"){
  if(b.size()<10||std::memcmp(b.data(),"RAWADATA",8))throw std::runtime_error("Expected RdosPlay RAWADATA");auto clock=u(8,2);if(!clock)throw std::runtime_error("Zero RAW clock");for(size_t p=10;p+1<b.size();p+=2){auto v=u(p),r=u(p+1);if(r==0)t.wait(v*clock/1193180.);else if(r==2){if(v==0){clock=u(p+2,2);p+=2;if(!clock)throw std::runtime_error("Zero RAW clock");}else if(v!=1)throw std::runtime_error("RAW requires second OPL chip");}else if(r==255&&v==255)break;else t.write(r,v);}
 }else if(ext==".dro"){
  if(b.size()<26||std::memcmp(b.data(),"DBRAWOPL",8)||u(8,2)!=2||u(10,2)!=0)throw std::runtime_error("Only DOSBox DRO 2.0 supported by native decoder");if(u(20)!=0||u(21)!=0||u(22)!=0)throw std::runtime_error("DRO is not uncompressed single OPL2");auto pairs=u(12,4),shortDelay=u(23),longDelay=u(24),map=u(25);size_t start=26+map;if(!map||start>b.size()||pairs>(b.size()-start)/2)throw std::runtime_error("Truncated DRO");for(size_t p=start;p<start+size_t(pairs)*2;p+=2){auto c=u(p),v=u(p+1);if(c==shortDelay)t.wait((v+1)*.001);else if(c==longDelay)t.wait((v+1)*.256);else{if(c&128||c>=map)throw std::runtime_error("DRO requires another OPL chip or invalid register");t.write(u(26+c),v);}}
 }else if(ext==".vgm"||ext==".vgz"){
  if(b.size()<0x80||std::memcmp(b.data(),"Vgm ",4))throw std::runtime_error("Expected uncompressed VGM");auto version=u(8,4),clock=u(0x50,4);if(!clock||clock&0xc0000000)throw std::runtime_error("VGM needs a single YM3812");size_t p=version>=0x150&&u(0x34,4)?0x34+u(0x34,4):0x40;bool ended=false;while(p<b.size()){auto c=u(p++);if(c==0x5a){t.write(u(p),u(p+1));p+=2;}else if(c==0x61){t.wait(u(p,2)/44100.);p+=2;}else if(c==0x62)t.wait(735./44100);else if(c==0x63)t.wait(882./44100);else if(c>=0x70&&c<=0x7f)t.wait((1+(c&15))/44100.);else if(c==0x66){ended=true;break;}else throw std::runtime_error("VGM contains unsupported commands or chips");}if(!ended)throw std::runtime_error("Missing VGM end");
 }else throw std::runtime_error("AdLib format requires the optional AdPlug decoder");
 if(t.events.empty()||t.seconds<=0)throw std::runtime_error("Empty AdLib song");return t;
}
class AdlibStream {
 AdlibTimeline timeline;double sr=44100;
public:
 BiscotOpl2 engine;size_t cursor=0;double us=0;
 AdlibStream(std::span<const uint8_t> bytes,double rate):timeline(decodeAdlib(bytes,".bopl")),sr(rate){engine.prepare(sr);}
 double duration()const{return timeline.seconds;}
 void restart(){engine.reset();cursor=0;us=0;}
 std::array<float,2> render(double speed,OplVoiceTaps* taps=nullptr){if(taps)taps->fill(0.f);while(cursor<timeline.events.size()&&timeline.events[cursor].us<=us+1e-6){auto e=timeline.events[cursor++];engine.write(e.reg,e.value);}if(us>=timeline.seconds*1e6)return {};auto f=engine.sample(taps);us+=speed*1e6/sr;return f;}
};
}
