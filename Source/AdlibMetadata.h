// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "AdlibTimeline.h"
#include <string>
namespace biscot {
struct AdlibMetadata {
 std::string format, title, game, system, author, released, creator, notes;
 uint32_t version=0, clock=0, totalSamples=0, loopSamples=0;
 bool hasLoop=false;
};
inline void adlibUtf8(std::string& out,uint32_t c){
 if(c<=0x7f)out+=char(c);
 else if(c<=0x7ff){out+=char(0xc0|(c>>6));out+=char(0x80|(c&63));}
 else if(c<=0xffff){out+=char(0xe0|(c>>12));out+=char(0x80|((c>>6)&63));out+=char(0x80|(c&63));}
 else{out+=char(0xf0|(c>>18));out+=char(0x80|((c>>12)&63));out+=char(0x80|((c>>6)&63));out+=char(0x80|(c&63));}
}
inline AdlibMetadata describeAdlib(std::span<const uint8_t> b,std::string_view ext){
 AdlibMetadata m;
 if(isAdlibTimeline(b)){m.format="BOPL (Biscot register stream)";return m;}
 if(ext==".imf"||ext==".wlf"||ext==".adlib"){m.format="IMF register stream";return m;}
 if(ext==".dro"){m.format="DOSBox DRO";if(b.size()>=12)m.version=adlibLE(b,8,2);return m;}
 if(ext==".raw"){m.format="RdosPlay RAWADATA";return m;}
 if((ext==".vgm"||ext==".vgz")&&b.size()>=0x54&&!std::memcmp(b.data(),"Vgm ",4)){
  m.format=ext==".vgz"?"VGZ (compressed VGM)":"VGM";
  m.version=adlibLE(b,8,4);m.clock=adlibLE(b,0x50,4)&0x3fffffff;
  m.totalSamples=adlibLE(b,0x18,4);
  m.hasLoop=adlibLE(b,0x1c,4)!=0;m.loopSamples=m.hasLoop?adlibLE(b,0x20,4):0;
  // GD3 is optional. Malformed/truncated tags must never reject a valid stream.
  const auto off=adlibLE(b,0x14,4);
  if(!off||size_t(off)>b.size()-0x14)return m;
  size_t p=0x14+size_t(off);
  if(b.size()-p<12||std::memcmp(b.data()+p,"Gd3 ",4)!=0)return m;
  const auto bytes=adlibLE(b,p+8,4);p+=12;
  if(bytes>b.size()-p||bytes>1024*1024||bytes%2)return m;
  const size_t end=p+bytes;std::array<std::string,11> fields;
  for(auto& text:fields){
   while(p+2<=end){
    auto c=adlibLE(b,p,2);p+=2;if(c==0)break;
    if(c>=0xd800&&c<=0xdbff&&p+2<=end){const auto low=adlibLE(b,p,2);if(low>=0xdc00&&low<=0xdfff){p+=2;c=0x10000+((c-0xd800)<<10)+(low-0xdc00);}else c=0xfffd;}
    else if(c>=0xd800&&c<=0xdfff)c=0xfffd;
    adlibUtf8(text,c);
   }
  }
  auto prefer=[&](size_t i){return fields[i].empty()?fields[i+1]:fields[i];};
  m.title=prefer(0);m.game=prefer(2);m.system=prefer(4);m.author=prefer(6);m.released=fields[8];m.creator=fields[9];m.notes=fields[10];
  return m;
 }
 m.format="AdLib (optional decoder)";return m;
}
}
