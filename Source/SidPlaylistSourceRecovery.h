// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "SidMetadata.h"
#include <sidplayfp/SidTune.h>
#include <sidplayfp/SidTuneInfo.h>
#include <filesystem>
#include <fstream>
#include <optional>
#include <iterator>
#include <system_error>

namespace biscot {
// Songlengths comments start with '/', but are relative to the installed
// HVSC root. Reject traversal, Windows device/drive syntax and non-SID paths.
inline std::optional<std::string> sidRecoveryHvscRelative(std::string_view path){
 if(path.size()<2||path.size()>1024||path.front()!='/'||path.find_first_of("\\:<>\"|?*")!=path.npos)return {};
 path.remove_prefix(1);
 for(size_t start=0;;){const auto end=path.find('/',start);const auto part=path.substr(start,end-start);
  if(part.empty()||part=="."||part==".."||part.back()=='.'||part.back()==' ')return {};
  for(unsigned char c:part)if(c<32||c==127)return {};
  const auto base=sidMetaLower(part.substr(0,part.find('.')));
  if(base=="con"||base=="prn"||base=="aux"||base=="nul"||base=="conin$"||base=="conout$"||(base.size()==4&&(base.rfind("com",0)==0||base.rfind("lpt",0)==0)&&base[3]>='0'&&base[3]<='9'))return {};
  if(end==path.npos)break;start=end+1;
 }
 if(path.size()<5||sidMetaLower(path.substr(path.size()-4))!=".sid")return {};
 return std::string(path);
}
inline bool sidRecoveryFilename(std::string_view name){
 if(name.size()<5||name.find('/')!=name.npos)return false;
 return sidRecoveryHvscRelative("/"+std::string(name)).has_value();
}
inline std::string sidRecoveryStem(std::string_view name){return sidRecoveryFilename(name)?sidMetaLower(name.substr(0,name.size()-4)):std::string();}
inline bool sidRecoveryRelatedName(std::string_view candidate,std::string_view expected,std::string_view title){
 const auto c=sidRecoveryStem(candidate);if(c.empty())return false;
 for(const auto ref:{expected,title}){const auto s=sidRecoveryStem(ref);if(s.empty())continue;
  if(c==s)return true;
  // JUCE's collision suffixes may be bare numbers, space/underscore, or
  // parenthesised numbers. Do not match unrelated titles with a common prefix.
  if(c.size()<=s.size()||c.compare(0,s.size(),s)!=0)continue;
  auto tail=std::string_view(c).substr(s.size());while(!tail.empty()&&(tail.front()==' '||tail.front()=='_'||tail.front()=='-'))tail.remove_prefix(1);
  if(tail.size()>2&&tail.front()=='('&&tail.back()==')'){tail.remove_prefix(1);tail.remove_suffix(1);}
  if(!tail.empty()&&tail.find_first_not_of("0123456789")==tail.npos)return true;
 }return false;
}
inline bool sidRecoveryMatches(const std::vector<std::uint8_t>& data,std::string_view expected,unsigned song){
 if(!sidMetaHash(expected)||song<1||data.size()<4||data.size()>1024*1024)return false;
 if(std::memcmp(data.data(),"PSID",4)!=0&&std::memcmp(data.data(),"RSID",4)!=0)return false;
 try{SidTune tune(data.data(),static_cast<uint_least32_t>(data.size()));
  if(!tune.getStatus()||!tune.getInfo()||song>tune.getInfo()->songs())return false;
  char key[SidTune::MD5_LENGTH+1]{};return tune.createMD5New(key)&&sidMetaLower(key)==sidMetaLower(expected);
 }catch(...){return false;}
}
inline std::vector<std::uint8_t> sidReadRecoveryCandidate(const std::filesystem::path& path,std::string_view expected,unsigned song){
 namespace fs=std::filesystem;std::error_code ec;
 // Never follow a symlink candidate. Managed HVSC has no links; the selected
 // library root stays private to this product (portable or VST3).
 if(!fs::is_regular_file(fs::symlink_status(path,ec))||ec)return {};
 const auto size=fs::file_size(path,ec);if(ec||size<4||size>1024*1024)return {};
 std::ifstream input(path,std::ios::binary);if(!input)return {};
 std::vector<std::uint8_t> data(static_cast<size_t>(size));
 if(!input.read(reinterpret_cast<char*>(data.data()),static_cast<std::streamsize>(size))||input.peek()!=std::char_traits<char>::eof())return {};
 return sidRecoveryMatches(data,expected,song)?std::move(data):std::vector<std::uint8_t>{};
}
inline std::filesystem::path sidRecoveryPath(std::string_view text){
 return std::filesystem::path(std::u8string(text.begin(),text.end()));
}
inline std::string sidRecoveryUtf8(const std::filesystem::path& path){const auto u=path.u8string();return std::string(reinterpret_cast<const char*>(u.data()),u.size());}
// Exceptional recovery only. Do not walk the 60k HVSC files or rescan an
// entire playlist: check related local filenames, then the official MD5 index.
// Return the verified source bytes, not a reference to another product's root.
inline std::vector<std::uint8_t> sidRecoverPlaylistSource(const std::filesystem::path& root,std::string_view name,std::string_view title,std::string_view hash,unsigned song){
 namespace fs=std::filesystem;
 if(!sidRecoveryFilename(name)||!sidMetaHash(hash)||song<1)return {};
 try{
  const auto library=root/"SID";std::error_code ec;
  for(fs::directory_iterator it(library,fs::directory_options::skip_permission_denied,ec),end;!ec&&it!=end;it.increment(ec)){
   if(!sidRecoveryRelatedName(sidRecoveryUtf8(it->path().filename()),name,title))continue;
   if(auto data=sidReadRecoveryCandidate(it->path(),hash,song);!data.empty())return data;
  }
  const auto hvsc=root/"HVSC";const auto db=hvsc/"DOCUMENTS"/"Songlengths.md5";
  ec.clear();const auto size=fs::file_size(db,ec);if(ec||size==0||size>64ull*1024*1024)return {};
  std::ifstream in(db,std::ios::binary);if(!in)return {};
  std::string line,path;const auto key=sidMetaLower(hash);
  while(std::getline(in,line)){
   const auto s=sidMetaTrim(line);if(s.empty()){path.clear();continue;}
   if(s.front()==';'){path=sidMetaTrim(std::string_view(s).substr(1));continue;}
   const auto eq=s.find('=');
   if(eq!=s.npos&&sidMetaLower(std::string_view(s).substr(0,eq))==key){
    if(auto relative=sidRecoveryHvscRelative(sidMetaUtf8(path))){
     // Check the canonical path remains beneath the collection. Never follow a
     // path supplied by a playlist's absolute libraryPath or by another install.
     std::error_code rootError,fileError;const auto base=fs::weakly_canonical(hvsc,rootError);
     const auto candidate=hvsc/sidRecoveryPath(*relative);const auto real=fs::weakly_canonical(candidate,fileError);
     if(!rootError&&!fileError){const auto rel=real.lexically_relative(base);
      if(!rel.empty()&&!rel.is_absolute()&&*rel.begin()!=fs::path("..")){
       if(auto data=sidReadRecoveryCandidate(candidate,hash,song);!data.empty())return data;
      }
     }
    }
   }
   path.clear();
  }
 }catch(...){return {};}
 return {};
}
}
