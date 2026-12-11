#pragma once
#include <array>
#include <algorithm>
#include "SidOutputStage.h"
namespace biscot {
using SynthRoutes=std::array<int,4>;
struct SynthBusMix {
 std::array<std::array<float,2>,7> dry{};
 std::array<std::array<float,2>,7> filtered{};
 std::array<bool,7> assigned{};
};
// Only exact Main routes qualify; legacy duplicated outputs must remain separate.
inline bool synthMainOnly(bool legacy,const SynthRoutes& routes) noexcept {
 return !legacy && routes[0]==0 && routes[1]==0 && routes[2]==0 && routes[3]==0;
}
// Dry was accumulated in operator order starting at +0, just as synthBusMix.
// Keep the float addition to +0 for the shared filter (including signed zero).
inline float synthMainOutput(float dry,float filtered,double normTotal,bool model6581,
                             double masterGain,SidOutputStage& stage) noexcept {
 double mix=(dry*(model6581?1.122018454:1.0)+(0.f+filtered))/normTotal;
 if(model6581){const double dirty=SidOutputStage::softclip(mix*1.006)/1.006;mix=mix*0.88+dirty*0.12;}
 return (float)(stage.process(mix,model6581)*masterGain);
}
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
