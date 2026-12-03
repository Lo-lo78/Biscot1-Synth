// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <array>
#include <algorithm>
#include <bit>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <stdexcept>
namespace biscot {
// Portable IEEE float WAV with a fact chunk. Explicit little endian output.
class SidWavWriter {
 std::ofstream stream;
 std::uint64_t expected=0,written=0;
 void tag(const char* x){stream.write(x,4);}
 void u16(std::uint16_t x){const char b[]{char(x&255),char((x>>8)&255)};stream.write(b,2);}
 void u32(std::uint32_t x){const char b[]{char(x&255),char((x>>8)&255),char((x>>16)&255),char((x>>24)&255)};stream.write(b,4);}
 void u64(std::uint64_t x){u32(std::uint32_t(x));u32(std::uint32_t(x>>32));}
public:
 SidWavWriter(const std::filesystem::path& path,unsigned sampleRate,std::int64_t frames){
  if(frames<=0||frames>(INT64_MAX-92)/8||sampleRate<8000||sampleRate>192000)throw std::runtime_error("Unsupported WAV duration or sample rate");
  expected=std::uint64_t(frames);stream.open(path,std::ios::binary|std::ios::trunc);if(!stream)throw std::runtime_error("Cannot create WAV file");
  const auto bytes=expected*8;const bool rf64=bytes>0xffffffffull-48;
  tag(rf64?"RF64":"RIFF");u32(rf64?0xffffffffu:std::uint32_t(48+bytes));tag("WAVE");
  if(rf64){tag("ds64");u32(28);u64(84+bytes);u64(bytes);u64(expected);u32(0);}
  tag("fmt ");u32(16);u16(3);u16(2);u32(sampleRate);u32(sampleRate*8);u16(8);u16(32);tag("fact");u32(4);u32(expected>0xffffffffull?0xffffffffu:std::uint32_t(expected));tag("data");u32(rf64?0xffffffffu:std::uint32_t(bytes));
  if(!stream)throw std::runtime_error("Cannot write WAV header");
 }
 void write(const float* left,const float* right,int n){
  if(n<0||std::uint64_t(written)+unsigned(n)>expected)throw std::runtime_error("Unexpected WAV frame count");
  std::array<char,2048> bytes{};
  for(int pos=0;pos<n;){const int count=std::min(256,n-pos);size_t k=0;
   for(int i=0;i<count;++i)for(float v:{left[pos+i],right[pos+i]}){const auto x=std::bit_cast<std::uint32_t>(v);for(unsigned shift=0;shift<32;shift+=8)bytes[k++]=char((x>>shift)&255);}
   stream.write(bytes.data(),static_cast<std::streamsize>(k));pos+=count;
  }
  written+=unsigned(n);if(!stream)throw std::runtime_error("Cannot write WAV audio");
 }
 void finish(){if(written!=expected)throw std::runtime_error("Incomplete WAV");stream.close();if(!stream)throw std::runtime_error("WAV write failed");}
};
}
