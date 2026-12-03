// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <filesystem>
#include <array>
#include <fstream>
#include <cmath>
#include <algorithm>
#include <cstdint>
#include <stdexcept>
namespace biscot {
// Big-endian 24-bit PCM AIFF. An integral sample rate fits exactly in the 80-bit field.
class SidAiffWriter {
 std::ofstream out;uint32_t expected,written=0;
 void tag(const char* x){out.write(x,4);}void byte(unsigned x){out.put(char(x&255));}
 void u16(unsigned x){byte(x>>8);byte(x);}void u32(uint32_t x){u16(x>>16);u16(x);}
public:
 SidAiffWriter(const std::filesystem::path& path,unsigned rate,int64_t frames):expected(uint32_t(frames)){
  if(frames<=0||frames>int64_t((0xffffffffull-46)/6)||rate<8000||rate>192000)throw std::runtime_error("AIFF exceeds 4 GB or sample rate is unsupported; use WAV/RF64 for long playlists");
  out.open(path,std::ios::binary|std::ios::trunc);if(!out)throw std::runtime_error("Cannot create AIFF");const auto bytes=expected*6;
  tag("FORM");u32(46+bytes);tag("AIFF");tag("COMM");u32(18);u16(2);u32(expected);u16(24);
  int exp=0;const double f=std::frexp(double(rate),&exp);const uint64_t mant=uint64_t(std::ldexp(f,64));u16(unsigned(exp-1+16383));u32(uint32_t(mant>>32));u32(uint32_t(mant));
  tag("SSND");u32(8+bytes);u32(0);u32(0);if(!out)throw std::runtime_error("Cannot write AIFF header");
 }
 void write(const float* l,const float* r,int n){if(n<0||uint64_t(written)+unsigned(n)>expected)throw std::runtime_error("Unexpected AIFF frame count");
  std::array<char,1536> bytes{};for(int pos=0;pos<n;){const int count=std::min(256,n-pos);size_t k=0;for(int i=0;i<count;++i)for(float x:{l[pos+i],r[pos+i]}){const auto v=uint32_t(int32_t(std::lround(std::clamp(std::isfinite(x)?x:0.f,-1.f,1.f)*8388607.f)));bytes[k++]=char((v>>16)&255);bytes[k++]=char((v>>8)&255);bytes[k++]=char(v&255);}out.write(bytes.data(),static_cast<std::streamsize>(k));pos+=count;}written+=unsigned(n);if(!out)throw std::runtime_error("AIFF write failed");}
 void finish(){if(written!=expected)throw std::runtime_error("Incomplete AIFF");out.close();if(!out)throw std::runtime_error("AIFF write failed");}
};
}
