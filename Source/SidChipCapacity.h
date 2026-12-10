// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
namespace biscot {
// Keep in sync with vendored Mixer::MAX_SIDS. See Docs/SID_FORMAT_ROADMAP.md.
inline constexpr unsigned sidMaxChips=15;
inline constexpr float sidChipMixGain(unsigned count,unsigned chip,bool right) noexcept {
 if(count<=1)return 1.f;
 if(count>4)return ((chip%2)==unsigned(right)?1.f:.5f)/(float(count)*.75f+(count%2?(right?-.25f:.25f):0.f));
 if(count==4)return ((chip%2)==unsigned(right)?1.f:.5f)/3.f;
 return (right?(chip==0?.5f:1.f):(chip==count-1?.5f:1.f))*(count==2?1.f/1.5f:1.f/2.5f);
}
}
