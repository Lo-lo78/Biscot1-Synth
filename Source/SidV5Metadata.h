// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <cstddef>
#include <cstdint>
#include <array>
#include <algorithm>
namespace biscot {
// Private Biscot duration record in unused PSID payload RAM. Never interpreted
// as instructions. Standard PSID players can load the file unchanged.
inline constexpr std::array<std::uint8_t,12> nativeSidLengthTag{'B','I','S','C','O','T','-','E','N','D',1,0};
inline constexpr std::size_t nativeSidLengthSize=nativeSidLengthTag.size()+8;
inline int nativeSidEmbeddedLengthMs(const std::uint8_t* d,std::size_t n,unsigned song) noexcept {
 if(!d||n<124+nativeSidLengthSize||song!=1||d[0]!='P'||d[1]!='S'||d[2]!='I'||d[3]!='D'||d[4]!=0||(d[5]!=2&&d[5]!=3)||d[14]!=0||d[15]!=1)return -1;
 const auto* p=d+n-nativeSidLengthSize;
 if(!std::equal(nativeSidLengthTag.begin(),nativeSidLengthTag.end(),p))return -1;
 p+=nativeSidLengthTag.size();std::uint32_t ms=0,check=0;
 for(unsigned i=0;i<4;++i){ms|=std::uint32_t(p[i])<<(8*i);check|=std::uint32_t(p[i+4])<<(8*i);}
 return (ms^check)==0xffffffffu&&ms>0&&ms<=2147483647u?int(ms):-1;
}

// Only use after SID format validation. SID v5 lengths are metadata, not C64 RAM.
inline int sidV5EmbeddedLengthMs(const std::uint8_t* d,std::size_t n,unsigned song) noexcept {
 if(const int native=nativeSidEmbeddedLengthMs(d,n,song);native>0)return native;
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
