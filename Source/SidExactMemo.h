#pragma once
#include <array>
#include <bit>
#include <cstdint>
#include <cstddef>
namespace biscot {
template<std::size_t N> inline bool sidExactKeys(const std::array<double,N>& a,const std::array<double,N>& b) noexcept {
 for(std::size_t i=0;i<N;++i)if(std::bit_cast<std::uint64_t>(a[i])!=std::bit_cast<std::uint64_t>(b[i]))return false;
 return true;
}
template<class Result,std::size_t N> struct SidExactMemo {
 std::array<double,N> key{};Result result{};bool valid=false;
 template<class Compute> const Result& get(const std::array<double,N>& k,Compute&& compute) noexcept {
  if(!valid||!sidExactKeys(key,k)){result=compute();key=k;valid=true;}return result;
 }
};
}
