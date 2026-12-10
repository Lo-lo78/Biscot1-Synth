// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <cstddef>
#include <cstdint>
namespace biscot {
// Only use after SID format validation. SID v5 lengths are metadata, not C64 RAM.
inline int sidV5EmbeddedLengthMs(const std::uint8_t* d,std::size_t n,unsigned song) noexcept {
 if(!d||n<124||d[4]!=0||d[5]!=5||!(d[118]&4))return -1;
 const unsigned songs=(unsigned(d[14])<<8)|d[15];
 if(!songs||songs>256||song<1||song>songs||n<=124+4*songs)return -1;
 const auto* p=d+n-4*songs+4*(song-1);
 auto bcd=[](unsigned x){return (x>>4)<=9&&(x&15)<=9;};
 auto decimal=[](unsigned x){return 10*(x>>4)+(x&15);};
 if(!bcd(p[0])||!bcd(p[1])||p[1]>=0x60||p[2]>9||!bcd(p[3]))return -1;
 return int((decimal(p[0])*60+decimal(p[1]))*1000+p[2]*100+decimal(p[3]));
}
}
