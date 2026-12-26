// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
namespace biscot {
inline constexpr unsigned sidRegisterFxTapChannels=10, sidFxTapChannels=28;
// Keep in sync with vendored Mixer::MAX_SIDS. See Docs/SID_FORMAT_ROADMAP.md.
inline constexpr unsigned sidMaxChips=15;
// Reference: libsidplayfp SimpleMixer (src/simpleMixer.h/.cpp).
// Q16 coefficients floor(65536 / sqrt(N)); floating-point audio is unclipped.
inline constexpr float sidReferenceGain(unsigned count) noexcept {
 constexpr unsigned q16[]={0, 65536, 46340, 37837, 32768, 29308, 26754, 24770, 23170, 21845, 20724, 19759, 18918, 18176, 17515, 16921};
 return count<=sidMaxChips?float(q16[count])/65536.f:1.f;
}
inline constexpr float sidChipMixGain(unsigned count,unsigned chip,bool right) noexcept {
 if(count<=1)return 1.f;
 const float g=sidReferenceGain(count);
 // No explicit pans: upstream fixed matrix for 2/3 SID, centered chips
 // with its generic mixer for larger counts.
 if(count>3)return g;
 return (right?(chip==0?.5f:1.f):(chip==count-1?.5f:1.f))*g;
}
}
