#pragma once
namespace biscot {
inline constexpr bool sidSynthAcceptsChannel(int mode,int channel) noexcept {
 return channel==0||(mode==2?channel>=1&&channel<=3:channel==1);
}
}
