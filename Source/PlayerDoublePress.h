// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <cstdint>
namespace biscot {
// Independent of JUCE, so press/release and auto-repeat can be tested.
struct PlayerDoublePress {
 enum class Result { first, second, repeat };
 static constexpr uint32_t intervalMs=550;
 int last=-1, heldKey=0, lastPhysical=0;uint32_t at=0;
 void release() noexcept {heldKey=0;}
 void reset() noexcept {last=-1;heldKey=0;lastPhysical=0;}
 Result press(int command,int physicalKey,uint32_t now) noexcept {
  if(heldKey==physicalKey&&physicalKey!=0)return Result::repeat;
  heldKey=physicalKey;lastPhysical=physicalKey;
  if(last==command&&uint32_t(now-at)<=intervalMs){last=-1;return Result::second;}
  last=command;at=now;return Result::first;
 }
};
}
