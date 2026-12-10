// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <map>
#include <string>
#include <string_view>
#include <sstream>
#include <charconv>
#include <iomanip>
#include <limits>
#include "SidPlaylistTiming.h"
namespace biscot {
enum class SidLengthMode { database=0, manual=1, infinite=2 };
struct SidLengthRecord { int database=-1, manual=-1; };
using SidLengthKey=std::pair<std::string,unsigned>;
using SidPersonalLengths=std::map<SidLengthKey,SidLengthRecord>;
inline bool validSidHash(std::string_view s){return s.size()==32&&s.find_first_not_of("0123456789abcdef")==std::string_view::npos;}
inline int parseSidClockMilliseconds(std::string_view s){
 // User notation M.SS or M:SS, optionally M:SS.mmm or M.SS.mmm.
 const auto sep=s.find_first_of(":."); if(sep==s.npos||sep==0)return -1;
 auto digits=[](std::string_view t,int& n){if(t.empty()||t.find_first_not_of("0123456789")!=t.npos)return false;auto r=std::from_chars(t.data(),t.data()+t.size(),n);return r.ec==std::errc()&&r.ptr==t.data()+t.size();};
 int m=0,sec=0,ms=0; if(!digits(s.substr(0,sep),m))return -1;
 auto rest=s.substr(sep+1);auto dot=rest.find('.');auto secs=rest.substr(0,dot);
 if(secs.size()!=2||!digits(secs,sec)||sec>59)return -1;
 if(dot!=rest.npos){auto frac=rest.substr(dot+1);if(frac.size()>3||!digits(frac,ms))return -1;for(auto i=frac.size();i<3;++i)ms*=10;}
 auto total=static_cast<long long>(m)*60000+sec*1000+ms;
 return total>=0&&total<=std::numeric_limits<int>::max()?int(total):-1;
}
// Keep the original strict song-length parser for existing callers.
inline int parseSidManualLength(std::string_view s){const int n=parseSidClockMilliseconds(s);return n>0?n:-1;}
// Playlist trim fields accept the existing M.SS[.mmm] clock notation and
// the decimal seconds copied directly from Ctrl+J (always three decimals).
// A single dot followed by two digits remains the legacy clock notation.
// A comma explicitly selects decimal seconds, including two decimals.
// -1 is an empty/automatic field, -2 is invalid input, 0 is a valid Start.
inline int parseSidTrimMilliseconds(std::string_view s) noexcept {
 const auto first=s.find_first_not_of(" \t\r\n");
 if(first==s.npos)return -1;
 s=s.substr(first,s.find_last_not_of(" \t\r\n")-first+1);
 const auto dot=s.find('.');
 const bool clock=s.find(':')!=s.npos||(dot!=s.npos&&(s.find('.',dot+1)!=s.npos||s.size()-dot-1==2));
 if(clock){const int ms=parseSidClockMilliseconds(s);return ms>=0?ms:-2;}
 const auto ms=sidParsePauseMilliseconds(s);
 return ms&&*ms<=std::numeric_limits<int>::max()?int(*ms):-2;
}
inline std::string sidLengthLabel(int ms,bool exact=false){if(ms<=0)return "Length unknown";std::ostringstream o;o<<ms/60000<<'.'<<std::setfill('0')<<std::setw(2)<<(ms/1000)%60;if(exact&&ms%1000)o<<'.'<<std::setw(3)<<ms%1000;return o.str();}
inline int effectiveSidLength(const SidPersonalLengths& db,const std::string& hash,unsigned song,SidLengthMode mode){
 if(mode==SidLengthMode::infinite)return -1;auto i=db.find({hash,song});if(i==db.end())return -1;
 return mode==SidLengthMode::manual&&i->second.manual>0?i->second.manual:i->second.database;
}
inline SidPersonalLengths readSidPersonalLengths(std::istream& in){SidPersonalLengths result;std::string line;while(std::getline(in,line)){std::istringstream s(line);std::string hash;unsigned song;SidLengthRecord r;if(s>>hash>>song>>r.database>>r.manual&&validSidHash(hash)&&song>0&&song<=256&&(r.database>0||r.manual>0)){if(r.database<=0)r.database=-1;if(r.manual<=0)r.manual=-1;result[{hash,song}]=r;}}return result;}
inline std::string writeSidPersonalLengths(const SidPersonalLengths& db){std::ostringstream out;out<<"# MD5 subsong imported-ms manual-ms (-1 unknown)\n";for(const auto& [key,r]:db)if(r.database>0||r.manual>0)out<<key.first<<'\t'<<key.second<<'\t'<<r.database<<'\t'<<r.manual<<'\n';return out.str();}
}
