#pragma once
#include <array>
#include <algorithm>
namespace biscot {
using SynthRoutes=std::array<int,4>;
struct SynthBusMix {
 std::array<std::array<float,2>,7> dry{};
 std::array<std::array<float,2>,7> filtered{};
 std::array<bool,7> assigned{};
};
// Dry operator stems and the shared filter are mutually exclusive sources.
// Add in operator order to preserve the original Main summation exactly.
inline SynthBusMix synthBusMix(const SynthRoutes& routes,const std::array<float,8>& sources) noexcept {
 SynthBusMix result;
 for(int i=0;i<4;++i){
  const auto bus=static_cast<std::size_t>(std::clamp(routes[static_cast<std::size_t>(i)],0,6));
  result.assigned[bus]=true;
  for(int ch=0;ch<2;++ch){
   if(i==3)result.filtered[bus][ch]+=sources[2*i+ch];
   else result.dry[bus][ch]+=sources[2*i+ch];
  }
 }
 return result;
}
}
