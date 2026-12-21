#include "TrackerC64FrameCells.h"
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "TrackerC64Song.h"
#include "TrackerSongParameters.h"
#include <bit>
#include <cctype>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string_view>
namespace biscot::compilerlab {
inline void require(bool b,const char* msg){if(!b)throw std::runtime_error(msg);}
inline std::string readFile(const std::filesystem::path& p){std::ifstream f(p,std::ios::binary|std::ios::ate);require(bool(f),"Cannot open input");auto n=f.tellg();require(n>=0&&n<=128*1024*1024,"Input exceeds 128 MiB");std::string s(size_t(n),'\0');f.seekg(0);require(bool(f.read(s.data(),std::streamsize(s.size()))),"Cannot read input");return s;}
inline uint32_t le32(std::string_view x,size_t at){require(at<=x.size()&&x.size()-at>=4,"Truncated integer");uint32_t v=0;for(unsigned i=0;i<4;++i)v|=uint32_t(uint8_t(x[at+i]))<<(8*i);return v;}
inline std::string decodeJuce(std::string_view s){const auto dot=s.find('.');require(dot!=s.npos&&dot>0&&dot<10,"Invalid JUCE MemoryBlock length");size_t n=0;for(char c:s.substr(0,dot)){require(c>='0'&&c<='9',"Invalid JUCE length");n=n*10+unsigned(c-'0');}require(n<=64*1024*1024,"Bank too large");s.remove_prefix(dot+1);require(s.size()==(n*8+5)/6,"Invalid JUCE payload size");constexpr std::string_view alphabet=".ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+";std::string out;out.reserve(n);unsigned bits=0,v=0;for(char c:s){auto k=alphabet.find(c);require(k!=alphabet.npos,"Invalid JUCE base64 digit");v|=unsigned(k)<<bits;bits+=6;if(bits>=8){out.push_back(char(v&255));v>>=8;bits-=8;}}require(out.size()==n&&v==0,"Invalid JUCE padding");return out;}
inline std::string decodeStandard(std::string_view s){constexpr std::string_view a="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";std::string out;unsigned bits=0,v=0,pad=0;for(char c:s){if(c=='\r'||c=='\n')continue;if(c=='='){++pad;continue;}require(!pad,"Invalid preset padding");auto k=a.find(c);require(k!=a.npos,"Invalid preset base64");v=(v<<6)|unsigned(k);bits+=6;if(bits>=8){bits-=8;out.push_back(char(v>>bits));v&=(1u<<bits)-1;}}require(pad<=2&&bits<6&&v==0,"Invalid preset base64 ending");return out;}
class Reader {std::string d;size_t p=0;public:explicit Reader(std::string s):d(std::move(s)){}int readInt(){auto v=le32(d,p);p+=4;return std::bit_cast<int32_t>(v);}double readDouble(){require(d.size()-p>=8,"Truncated double");uint64_t v=0;for(unsigned i=0;i<8;++i)v|=uint64_t(uint8_t(d[p++]))<<(8*i);return std::bit_cast<double>(v);}std::string readString(){auto end=d.find('\0',p);require(end!=d.npos&&end-p<=1024,"Invalid bank string");auto s=d.substr(p,end-p);p=end+1;return s;}bool isExhausted()const{return p>=d.size();}size_t getPosition()const{return p;}size_t getDataSize()const{return d.size();}};
inline constexpr int trackerFineMagic=0x42545033,trackerFrameMagic=0x42545032,trackerMagic=0x42545031;
inline constexpr int trackerSongFineMagic=0x42545335,trackerSongTransposeMagic=0x42545334, trackerSongAutomationMagic=0x42545333,trackerSongMagic=0x42545332,trackerSongLegacyMagic=0x42545331;
inline bool readTrackerBank(std::string_view text,TrackerPatternBank& result){
 Reader in(decodeJuce(text));
 const int magic=in.readInt();if(magic!=trackerMagic&&magic!=trackerFrameMagic&&magic!=trackerFineMagic)return false;const bool fine=magic==trackerFineMagic;const bool hasFrames=fine||magic==trackerFrameMagic;
 TrackerPatternBank fresh;fresh.patterns.clear();
 const int current=in.readInt(),count=in.readInt();
 if(current<0||current>=1000||count<0||count>1000)return false;
 for(int x=0;x<count;++x){
  if(in.isExhausted())return false;
  const int slot=in.readInt();const auto name=in.readString();
  const int length=in.readInt(),midi=in.readInt(),repeats=in.readInt(),release=in.readInt();
  if(slot<0||slot>=1000||length<1||length>1024||midi< -1||midi>127||repeats<1||repeats>1000)return false;
  TrackerPattern pat(false);pat.name=name;pat.length=length;pat.midiNote=midi;pat.repeat=repeats;pat.releaseArp=release!=0;
  pat.repeatSpeeds.clear();pat.repeatTransposes.clear();
  for(int y=0;y<repeats;++y){
   const double speed=in.readDouble();const double transpose=in.readInt()/(fine?100.:1.);
   if(!std::isfinite(speed)||speed<0.25||speed>16||transpose< -96||transpose>96)return false;
   pat.repeatSpeeds.push_back(speed);pat.repeatTransposes.push_back(transpose);
  }
  const int rows=in.readInt();if(rows<0||rows>1024)return false;
  for(int y=0;y<rows;++y){
   const int step=in.readInt();if(step<0||step>=1024)return false;
   int total=0;
   for(int tab=0;tab<3;++tab){
    const int n=in.readInt();total+=n;if(n<0||total>128)return false;
    auto& a=pat.steps[step].tabs[(size_t)tab];
    for(int z=0;z<n;++z){
     const int id=in.readInt();const double value=in.readDouble();
     if(id<0||id>10000||!std::isfinite(value))return false;
     a.push_back({id,value});
    }
   }
   if(hasFrames){
    const int count=in.readInt();if(count<0||count>trackerMaxStepFrames)return false;
    auto& frames=pat.steps[step].frames;
    for(int f=0;f<count;++f){const int index=in.readInt(),n=in.readInt();
     if(index<0||index>=trackerMaxStepFrames||n<1||n>trackerMaxFrameCells||frames.count(index))return false;
     auto& cells=frames[index];for(int c=0;c<n;++c){TrackerCell cell{in.readInt(),in.readDouble()};if(!c64tracker::validFrameCell(cell)||std::any_of(cells.begin(),cells.end(),[&](auto old){return old.id==cell.id;}))return false;cells.push_back(cell);}
    }
   }
  }
  if(!fresh.patterns.emplace(slot,std::move(pat)).second)return false;
 }
 fresh.activePattern=current;
 if(fresh.patterns.find(current)==fresh.patterns.end())fresh.patterns.try_emplace(current);
 if(in.getPosition()!=in.getDataSize())return false;
 result=std::move(fresh);return true;
}
inline bool readSongBank(std::string_view text,TrackerSongBank& result){
 Reader in(decodeJuce(text));
 const auto available=[&](int64_t n){return n>=0 && in.getPosition()<=in.getDataSize() &&
    n<=(int64_t)(in.getDataSize()-in.getPosition());};
 if(!available(12))return false;const int magic=in.readInt();if(magic!=trackerSongFineMagic&&magic!=trackerSongTransposeMagic&&magic!=trackerSongAutomationMagic&&magic!=trackerSongMagic&&magic!=trackerSongLegacyMagic)return false;const bool hasSongRepeat=magic!=trackerSongLegacyMagic;const bool fine=magic==trackerSongFineMagic;const bool hasTranspose=fine||magic==trackerSongTransposeMagic;const bool hasAutomation=hasTranspose||magic==trackerSongAutomationMagic;
 TrackerSongBank fresh;fresh.songs.clear();
 const int current=in.readInt(),count=in.readInt();
 if(current<0||current>=100||count<0||count>100)return false;
 for(int x=0;x<count;++x){
  if(!available(4))return false;
  const int slot=in.readInt();
  if(slot<0||slot>=100||fresh.songs.count(slot))return false;
  const auto name=in.readString();
  if(name.length()>1024||!available(4*(hasSongRepeat?16:15)))return false;
  TrackerSong song;song.name=name;
  song.midiNote=in.readInt();song.songEnd=in.readInt();song.loopTarget=in.readInt();song.chainLoop=in.readInt()!=0;
  song.filterOwner=in.readInt();song.filterMask=in.readInt();
  for(auto& v:song.lfoOwners)v=in.readInt();
  for(auto& v:song.mixerVolumes)v=in.readInt();
  song.mixerMuteMask=in.readInt();song.mixerSoloLane=in.readInt();if(hasSongRepeat)song.songRepeat=in.readInt();
  if(song.songRepeat<1||song.songRepeat>256||song.midiNote< -1||song.midiNote>127||song.songEnd< -1||song.songEnd>99||
     song.loopTarget< -1||song.loopTarget>99||song.filterOwner<1||song.filterOwner>3||
     song.filterMask<0||song.filterMask>7||song.mixerMuteMask<0||song.mixerMuteMask>7||
     song.mixerSoloLane<0||song.mixerSoloLane>3)return false;
  for(int v:song.lfoOwners)if(v<1||v>3)return false;
  for(int v:song.mixerVolumes)if(v<0||v>100)return false;
  for(int lane=0;lane<3;++lane){
   if(!available(8))return false;
   const int len=in.readInt(),repeats=in.readInt();
   if(len<1||len>4096||repeats<1||repeats>1000||!available((int64_t)repeats*(hasTranspose?12:8)+4))return false;
   song.laneLengths[(size_t)lane]=len;song.laneRepeats[(size_t)lane]=repeats;
   auto& speeds=song.laneSpeeds[(size_t)lane];speeds.clear();
   for(int i=0;i<repeats;++i){
    const double speed=in.readDouble();
    if(!std::isfinite(speed)||speed<0.25||speed>16.)return false;
    speeds.push_back(speed);
   }
   auto& trans=song.laneTransposes[(size_t)lane];trans.assign(size_t(repeats),0);if(hasTranspose)for(auto& n:trans){n=in.readInt()/(fine?100.:1.);if(n< -96||n>96)return false;}
   const int rows=in.readInt();if(rows<0||rows>4096)return false;
   auto& a=song.lanes[(size_t)lane];
   for(int r=0;r<rows;++r){
    if(!available(8))return false;
    const int step=in.readInt(),entries=in.readInt();
    if(step<0||step>=4096||entries<1||entries>(hasAutomation?int(maxSongStepCells):18)||a.count(step)||!available((int64_t)entries*12))return false;
    TrackerSongStep entry;
    for(int k=0;k<entries;++k){
     const int id=in.readInt();const double value=in.readDouble();
     if(!std::isfinite(value)||(id>24&&!hasAutomation)||!entry.insert(id))return false;
     if(const auto* def=songParam(id)){
      if(value<def->min-1.0e-7||value>def->max+1.0e-7)return false;
     }
     entry.values[(size_t)id]=value;
    }
    if(entry.contains(1)){
     if(!available(16))return false;
     entry.values[5]=in.readDouble();entry.values[6]=in.readDouble();
     if(!std::isfinite(entry.values[5])||!std::isfinite(entry.values[6])||
        entry.values[5]<0||entry.values[5]>1023||entry.values[6]<1||entry.values[6]>1024)return false;
    }
    a.emplace(step,std::move(entry));
   }
  }
  fresh.songs.emplace(slot,std::move(song));
 }
 if(!available(0)||in.getPosition()!=in.getDataSize())return false;
 fresh.activeSong=current;
 if(!fresh.songs.count(current))fresh.songs.try_emplace(current);
 if(in.getPosition()!=in.getDataSize())return false;
 result=std::move(fresh);return true;
}
// Read only the XML root attributes; project child fragments are deliberately
// not interpreted by this initial lab. Referenced fragments fail closed.
inline std::string xmlUnescape(std::string_view s){std::string out;for(size_t i=0;i<s.size();++i){if(s[i]!='&'){out+=s[i];continue;}auto e=s.find(';',i+1);require(e!=s.npos,"Invalid XML entity");auto q=s.substr(i+1,e-i-1);if(q=="amp")out+='&';else if(q=="quot")out+='"';else if(q=="apos")out+='\'';else if(q=="lt")out+='<';else if(q=="gt")out+='>';else if(q.starts_with("#")){bool hex=q.starts_with("#x");auto v=std::string(q.substr(hex?2:1));size_t used=0;auto code=std::stoul(v,&used,hex?16:10);require(used==v.size()&&code>0&&code<=0x10ffff&&!(code>=0xd800&&code<=0xdfff),"Invalid numeric XML entity");if(code<128)out+=char(code);else if(code<2048){out+=char(0xc0|(code>>6));out+=char(0x80|(code&63));}else if(code<65536){out+=char(0xe0|(code>>12));out+=char(0x80|((code>>6)&63));out+=char(0x80|(code&63));}else{out+=char(0xf0|(code>>18));out+=char(0x80|((code>>12)&63));out+=char(0x80|((code>>6)&63));out+=char(0x80|(code&63));}}else throw std::runtime_error("Unsupported XML entity");i=e;}return out;}
inline std::map<std::string,std::string> attributes(std::string_view x){size_t p=0;if(x.starts_with("\xef\xbb\xbf"))p=3;auto ws=[&]{while(p<x.size()&&std::isspace(static_cast<unsigned char>(x[p])))++p;};ws();if(x.substr(p).starts_with("<?xml")){auto e=x.find("?>",p);require(e!=x.npos,"Invalid XML declaration");p=e+2;}ws();require(p<x.size()&&x[p++]=='<',"Invalid XML root");auto name=[&]{auto start=p;while(p<x.size()&&(std::isalnum(static_cast<unsigned char>(x[p]))||x[p]=='_'||x[p]=='-'||x[p]==':'))++p;require(p>start,"Invalid XML name");return std::string(x.substr(start,p-start));};auto root=name();require(root=="C64Tracker"||root=="BISCOT1","Unsupported project XML root");std::map<std::string,std::string> a;while(true){ws();require(p<x.size(),"Truncated XML root");if(x[p]=='>'||(x[p]=='/'&&p+1<x.size()&&x[p+1]=='>'))break;auto key=name();ws();require(p<x.size()&&x[p++]=='=',"Invalid XML attribute");ws();require(p<x.size()&&(x[p]=='\''||x[p]=='"'),"Invalid XML attribute quote");auto quote=x[p++];auto end=x.find(quote,p);require(end!=x.npos,"Truncated XML attribute");require(a.emplace(key,xmlUnescape(x.substr(p,end-p))).second,"Duplicate XML attribute");p=end+1;}return a;}
struct Project {c64tracker::Config cfg;std::array<TrackerPatternBank,2> patterns;std::array<TrackerSongBank,2> songs;int start=0;};
inline Project loadProject(const std::filesystem::path& file){auto text=readFile(file);if(text.starts_with("Biscot1 Patch Snapshot")){auto at=text.find("\nState: ");require(at!=text.npos,"Missing preset state");at+=8;auto e=text.find_first_of("\r\n",at);auto state=decodeStandard(std::string_view(text).substr(at,e-at));require(state.starts_with("VC2!"),"Unsupported preset state container");auto n=le32(state,4);require(n>0&&n<=state.size()-8,"Truncated preset XML");text=state.substr(8,n);}auto a=attributes(text);auto get=[&](const char* k,std::string fallback=""){auto it=a.find(k);return it==a.end()?fallback:it->second;};Project p;require(readTrackerBank(get("c64TrackerPatterns"),p.patterns[0]),"Invalid Pattern bank SID 1");if(a.count("c64TrackerPatterns2"))require(readTrackerBank(get("c64TrackerPatterns2"),p.patterns[1]),"Invalid Pattern bank SID 2");else p.patterns[1]=p.patterns[0];require(readSongBank(get("c64TrackerSongs1"),p.songs[0]),"Invalid Song bank SID 1");if(a.count("c64TrackerSongs2"))require(readSongBank(get("c64TrackerSongs2"),p.songs[1]),"Invalid Song bank SID 2");for(auto& b:p.patterns)c64tracker::sanitize(b);for(auto& b:p.songs)c64tracker::sanitize(b);for(const auto& [slot,song]:p.songs[1].songs)if(!p.songs[0].find(slot)){auto& t=p.songs[0].at(slot);t.laneLengths={1,1,1};t.songEnd=song.songEnd;t.songRepeat=song.songRepeat;}for(const auto& [slot,song]:p.songs[0].songs){auto& other=p.songs[1].at(slot);other.songEnd=song.songEnd;other.songRepeat=song.songRepeat;}
 auto flag=[&](const char* k,bool d){auto s=get(k,d?"1":"0");require(s=="0"||s=="1"||s=="true"||s=="false","Invalid hardware flag");return s=="1"||s=="true";};p.cfg.dual=flag("c64TrackerDual",false);p.cfg.ntsc=flag("c64TrackerNTSC",false);p.cfg.model8580=flag("c64Tracker8580",true);p.cfg.second8580=flag("c64TrackerSecond8580",true);auto bpm=std::stod(get("c64TrackerBPM","120"));require(std::isfinite(bpm),"Invalid BPM");p.cfg.engineSpeed=unsigned(std::clamp(std::stoi(get("c64TrackerEngineSpeed","1")),1,4));p.cfg.restoreTempo(bpm,std::stoi(get("c64TrackerFramesPerStep","0")));p.cfg.fixedPatternGrid=flag("c64TrackerFixedGrid",false);require(c64tracker::parseSongOrder(get("c64TrackerSongOrder"),p.cfg.songOrder),"Invalid Song order");p.cfg.songOrderLoop=std::stoi(get("c64TrackerSongOrderLoop","-1"));p.cfg.title=get("c64TrackerTitle");p.cfg.author=get("c64TrackerAuthor");p.cfg.released=get("c64TrackerReleased");p.start=p.songs[flag("c64TrackerLastChip",false)&&p.cfg.dual?1:0].activeSong;if(p.cfg.title.empty())if(auto* s=p.songs[0].find(p.start))p.cfg.title=s->name;return p;}
inline void checkFragments(const Project& p){auto plan=c64tracker::planArrangement(p.cfg,p.songs[0],p.start);for(int slot:plan.songs)for(unsigned c=0;c<(p.cfg.dual?2u:1u);++c)if(auto* song=p.songs[c].find(slot))for(const auto& lane:song->lanes)for(const auto& [r,step]:lane)if(step.contains(24)&&step.values[24]>=0)throw std::runtime_error("This lab version cannot import referenced SID Fragments. No silent substitution.");}
}
