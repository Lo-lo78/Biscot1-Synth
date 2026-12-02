// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <array>
#include <bit>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <stdexcept>
namespace biscot {
// Portable IEEE float WAV with a fact chunk. Explicit little endian output.
class SidWavWriter {
 std::ofstream stream;
 std::uint32_t expected=0,written=0;
 void tag(const char* x){stream.write(x,4);}
 void u16(std::uint16_t x){const char b[]{char(x&255),char((x>>8)&255)};stream.write(b,2);}
 void u32(std::uint32_t x){const char b[]{char(x&255),char((x>>8)&255),char((x>>16)&255),char((x>>24)&255)};stream.write(b,4);}
public:
 SidWavWriter(const std::filesystem::path& path,unsigned sampleRate,std::int64_t frames){
  if(frames<=0||frames>(0x7fffffffull-64)/8||sampleRate<8000||sampleRate>192000)throw std::runtime_error("Unsupported WAV duration or sample rate");
  expected=std::uint32_t(frames);stream.open(path,std::ios::binary|std::ios::trunc);if(!stream)throw std::runtime_error("Cannot create WAV file");
  const auto bytes=expected*8;tag("RIFF");u32(48+bytes);tag("WAVE");tag("fmt ");u32(16);u16(3);u16(2);u32(sampleRate);u32(sampleRate*8);u16(8);u16(32);tag("fact");u32(4);u32(expected);tag("data");u32(bytes);
  if(!stream)throw std::runtime_error("Cannot write WAV header");
 }
 void write(const float* left,const float* right,int n){
  if(n<0||std::uint64_t(written)+unsigned(n)>expected)throw std::runtime_error("Unexpected WAV frame count");
  for(int i=0;i<n;++i){u32(std::bit_cast<std::uint32_t>(left[i]));u32(std::bit_cast<std::uint32_t>(right[i]));}
  written+=unsigned(n);if(!stream)throw std::runtime_error("Cannot write WAV audio");
 }
 void finish(){if(written!=expected)throw std::runtime_error("Incomplete WAV");stream.close();if(!stream)throw std::runtime_error("WAV write failed");}
};
}
