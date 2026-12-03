// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "SidDigiSampler.h"
#include <optional>
#include <initializer_list>
namespace biscot {
// Conservative recognizers for two compiled player layouts. No title or filename
// matching: require the actual 6510 decoder/table code and validated RAM ranges.
// Unknown revisions use the generic timestamped DAC capture instead.
struct EmbeddedDigiSample {unsigned slot;DigiPCM pcm;};
struct EmbeddedDigiBank {std::string format;std::vector<EmbeddedDigiSample> samples;};
namespace embeddedDigi {
struct Image {
 const std::vector<std::uint8_t>& bytes;size_t offset=0;unsigned load=0;
 explicit Image(const std::vector<std::uint8_t>& b):bytes(b){
  if(b.size()<126||(std::string(reinterpret_cast<const char*>(b.data()),4)!="RSID"&&std::string(reinterpret_cast<const char*>(b.data()),4)!="PSID"))return;
  offset=(unsigned(b[6])<<8)|b[7];load=(unsigned(b[8])<<8)|b[9];if(offset+2>b.size()){load=0;return;}if(!load){load=b[offset]|(unsigned(b[offset+1])<<8);offset+=2;}
  if(!load||b.size()-offset>65536u-load)load=0;
 }
 bool contains(unsigned a,size_t n=1)const noexcept{return load&&a>=load&&size_t(a-load)<=bytes.size()-offset&&n<=bytes.size()-offset-size_t(a-load);}
 unsigned get(unsigned a)const noexcept{return contains(a)?bytes[offset+a-load]:0;}
 unsigned word(unsigned a)const noexcept{return get(a)|(get(a+1)<<8);}
 unsigned end()const noexcept{return load?load+unsigned(bytes.size()-offset):0;}
 // -1 is an operand wildcard, never an unchecked data read.
 bool match(unsigned at,std::initializer_list<int> pattern)const noexcept{if(!contains(at,pattern.size()))return false;for(int x:pattern){if(x>=0&&get(at)!=unsigned(x))return false;++at;}return true;}
 unsigned find(unsigned begin,unsigned end,std::initializer_list<int> pattern)const noexcept{for(unsigned a=begin;a<end;++a)if(match(a,pattern))return a;return 0;}
};
inline DigiPCM convert(const std::uint8_t* src,size_t n,unsigned midpoint,double sourceRate){
 if(!src||!n||sourceRate<=0)return {};
 const size_t count=std::min<size_t>(digiMaxFrames,std::max<size_t>(2,size_t(std::llround(n*digiSampleRate/sourceRate))));DigiPCM pcm(count);
 for(size_t i=0;i<count;++i){const double pos=std::min(double(n-1),i*sourceRate/digiSampleRate);const auto a=size_t(pos),b=std::min(a+1,n-1);const double v=src[a]+(double(src[b])-src[a])*(pos-a);pcm[i]=std::int16_t(std::lround(std::clamp((v-midpoint)/double(midpoint),-1.,1.)*32767.));}return pcm;
}
inline std::optional<EmbeddedDigiBank> polly(const Image& image){
 if(!image.load)return {};
 const unsigned limit=std::min(image.end(),image.load+4096);
 const auto loader=image.find(image.load,limit,{0xa9,-1,0x85,0xfb,0x85,0x2d,0xa9,-1,0x85,0x2e,0xa9,-1,0x85,0xfc,0xc6,0xfc,0xb1,0x2d,0x91,0xfb,0xc8,0xd0,0xf9,0xc6,0x2e,0xa5,0x2e,0xc9,-1,0xd0,0xef,0x84,0x2d,0xa9,0xe0,0x85,0x2e});
 const auto tables=image.find(image.load,limit,{0xbd,0x80,0xff,0x99,0x00,0x05,0xbd,0x90,0xff,0x99,0x00,0x06});
 // The packed player explicitly decodes AE runs, starting at E000, wrapping to 1000.
 const auto rle=image.find(image.load,limit,{0xc9,0xae,0xf0,0x06,0x20,-1,-1,0x18,0x90,0xf3,0x20,-1,-1,0xaa,0xf0,0x13,0xe0,0x04,0xb0,0x04,0xa9,0xae});
 if(!loader||!tables||!rle)return {};
 unsigned pos=((image.get(loader+28)+1)<<8)|image.get(loader+1);if(!image.match(pos,{0xae,0x00}))return {};pos+=2;
 std::vector<std::uint8_t> ram(65536),written(65536);unsigned dest=0xe000;bool wrapped=false,terminated=false;
 while(image.contains(pos)){
  unsigned value=image.get(pos++),count=1;
  if(value==0xae){if(!image.contains(pos))return {};count=image.get(pos++);if(!count){terminated=true;break;}if(count>=4){if(!image.contains(pos))return {};value=image.get(pos++);}}
  while(count--){if(wrapped&&dest>=0xe000)return {};ram[dest]=std::uint8_t(value);written[dest]=1;if(++dest==65536){dest=0x1000;wrapped=true;}}
 }
 if(!terminated||!wrapped||!written[0xff9f])return {};
 EmbeddedDigiBank result{"Pollytracker",{}};
 // Entries below $1000 are player scratch/silence, not embedded samples.
 for(unsigned i=0;i<16;++i){const unsigned start=unsigned(ram[0xff80+i])*256,len=unsigned(ram[0xff90+i])*256;if(start<0x1000||!len)continue;if(start>=0xe000||len>0xe000-start)return {};
  unsigned n=len;while(n&&!written[start+n-1])--n;
  // The packed stream can omit the final padding byte of its last RAM page.
  if(n<2||len-n>1)return {};
  for(unsigned j=0;j<n;++j)if(!written[start+j]||ram[start+j]>63)return {};
  result.samples.push_back({i+1,convert(ram.data()+start,n,32,8000.)});
 }
 if(result.samples.empty())return {};return result;
}
inline std::optional<EmbeddedDigiBank> thcm(const Image& image){
 if(!image.load)return {};
 const unsigned limit=std::min(image.end(),image.load+16384);
 // The player loads a sample pointer from two 32-entry tables, then compares
 // the advancing source pointer to a separate pair of end-address tables.
 const unsigned at=image.find(image.load,limit,{0xb9,-1,-1,0xf0,0x20,0x85,0x26,0xb9,-1,-1,0x85,0x25,0xb9,-1,-1,0xf0,0x0b,0xa9,0x00,0x85,0xe2});
 if(!at)return {};
 const unsigned hi=image.word(at+1),lo=image.word(at+8),flags=image.word(at+13);
 const unsigned cmp=image.find(at,std::min(image.end(),at+256),{0xa5,0x25,0xd9,-1,-1,0xa5,0x26,0xf9,-1,-1,0x90});
 if(!cmp||hi!=lo+32||lo!=flags+96)return {};
 const unsigned elo=image.word(cmp+3),ehi=image.word(cmp+8);if(elo!=hi+32||ehi!=elo+32||!image.contains(flags,7*32))return {};
 // Independently identify the frequency-register/TEST-bit DAC write loop.
 if(!image.find(image.load,limit,{0xa2,0x11,0x8e,0x12,0xd4,0xa2,0x09,0x8e,0x12,0xd4,-1,-1,-1,0x8e,0x0f,0xd4,0xa2,0x01,0x8e,0x12,0xd4}))return {};
 EmbeddedDigiBank result{"THCM",{}};unsigned previousEnd=ehi+32;
 for(unsigned i=0;i<32;++i){const unsigned start=image.get(lo+i)|(image.get(hi+i)<<8),end=image.get(elo+i)|(image.get(ehi+i)<<8);if(start==end)continue;
  if(start<previousEnd||end<=start||!image.contains(start,end-start))return {};
  const auto* src=image.bytes.data()+image.offset+start-image.load;
  result.samples.push_back({i,convert(src,end-start,128,8363.)});previousEnd=end;
 }
 if(result.samples.empty())return {};return result;
}
}
inline std::optional<EmbeddedDigiBank> extractEmbeddedDigi(const std::vector<std::uint8_t>& source){const embeddedDigi::Image image(source);if(auto p=embeddedDigi::polly(image))return p;return embeddedDigi::thcm(image);}
}
