// SIDId matcher adapted from SIDId V1.09 by Cadaver and contributors.
// Copyright (C) 2006-2026 by the author & contributors. All rights reserved.
// Redistribution terms and disclaimer: ThirdParty/SIDId/readme.txt.
#pragma once
#include "SidIdData.h"
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <map>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace biscot {
inline std::string sidMetaTrim(std::string_view s){
 const auto first=s.find_first_not_of(" \t\r\n");
 if(first==s.npos)return {};
 return std::string(s.substr(first,s.find_last_not_of(" \t\r\n")-first+1));
}
inline std::string sidMetaLower(std::string_view s){std::string r(s);for(auto& c:r)if(c>='A'&&c<='Z')c=char(c-'A'+'a');return r;}
inline bool sidMetaHash(std::string_view s){return s.size()==32&&std::all_of(s.begin(),s.end(),[](char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f')||(c>='A'&&c<='F');});}
inline void sidMetaAppend(std::string& out,std::string_view s){if(s.empty())return;if(!out.empty())out+='\n';out.append(s);}
// HVSC and SIDId legacy text is ISO-8859-1; accept UTF-8 updates too.
inline std::string sidMetaUtf8(std::string_view s){
 bool valid=true;
 for(size_t i=0;i<s.size()&&valid;){unsigned c=static_cast<unsigned char>(s[i++]);if(c<128)continue;
  unsigned n=0,cp=0,min=0;if(c>=0xc2&&c<=0xdf){n=1;cp=c&31;min=0x80;}else if(c>=0xe0&&c<=0xef){n=2;cp=c&15;min=0x800;}else if(c>=0xf0&&c<=0xf4){n=3;cp=c&7;min=0x10000;}else{valid=false;break;}
  if(i+n>s.size()){valid=false;break;}while(n--){unsigned b=static_cast<unsigned char>(s[i++]);if((b&0xc0)!=0x80){valid=false;break;}cp=(cp<<6)|(b&63);}if(cp<min||cp>0x10ffff||(cp>=0xd800&&cp<=0xdfff))valid=false;
 }
 if(valid)return std::string(s);
 std::string result;result.reserve(s.size());for(unsigned char c:s){if(c<128)result+=char(c);else{result+=char(0xc0|(c>>6));result+=char(0x80|(c&63));}}return result;
}
struct SidIdMatch {std::string name, information;};
class SidIdDatabase {
 static constexpr int any=256, skip=257, end=258;
 struct Player {std::string name;std::vector<std::vector<int>> signatures;};
 std::vector<Player> players;
 std::map<std::string,std::string> information;
 static int hex(char c){return c>='0'&&c<='9'?c-'0':c>='A'&&c<='F'?c-'A'+10:c>='a'&&c<='f'?c-'a'+10:-1;}
 static bool match(const std::vector<int>& bytes,const std::vector<std::uint8_t>& data){
  if(data.empty()||bytes.empty()||bytes.front()>255)return false;
  // Same restart semantics as SIDId identifybytes(), including END at EOF.
  size_t c=0,d=0,rc=0,rd=0;
  while(c<data.size()){
   if(d==rd){
    const auto* p=static_cast<const std::uint8_t*>(std::memchr(data.data()+c,bytes[d],data.size()-c));
    if(!p)return false;
    c=size_t(p-data.data());rc=c+1;++d;++c;
   }else{
    if(bytes[d]==end)return true;
    if(bytes[d]==skip){++d;if(bytes[d]>255)return false;
     const auto* p=static_cast<const std::uint8_t*>(std::memchr(data.data()+c,bytes[d],data.size()-c));
     if(!p)return false;
     c=size_t(p-data.data());rc=c+1;rd=d;
    }
    if(bytes[d]!=any&&data[c]!=bytes[d]){c=rc;d=rd;}else{++c;++d;}
   }
  }
  return bytes[d]==end;
 }
public:
 SidIdDatabase(std::string cfg,std::string nfo){
  std::istringstream input(cfg);std::string token;std::vector<int> sig;
  while(input>>token){int v=-1;if(token=="??")v=any;else if(token=="AND"||token=="and")v=skip;else if(token=="END"||token=="end")v=end;else if(token.size()==2&&hex(token[0])>=0&&hex(token[1])>=0)v=hex(token[0])*16+hex(token[1]);
   if(v<0){players.push_back({token,{}});sig.clear();}
   else if(v==end){if(!players.empty()&&!sig.empty()){sig.push_back(end);players.back().signatures.push_back(sig);}sig.clear();}
   else sig.push_back(v);
  }
  std::istringstream notes(nfo);std::string line,key;
  while(std::getline(notes,line)){if(!line.empty()&&line.back()=='\r')line.pop_back();if(line.empty()){key.clear();continue;}
   // Fields are indented, except REFERENCE (and possible long field labels).
   if(line.front()!=' '&&line.front()!='\t'&&line.find(':')==line.npos){key=sidMetaTrim(line);continue;}
   if(!key.empty()){
    auto field=sidMetaTrim(line);
    if(field.rfind("AUTHOR:",0)==0)field="Player Author:"+field.substr(7);
    else if(field.rfind("RELEASED:",0)==0)field="Player Release:"+field.substr(9);
    else if(field.rfind("NAME:",0)==0)field="Player Name:"+field.substr(5);
    else if(field.rfind("COMMENT:",0)==0)field="Player Comment:"+field.substr(8);
    else if(field.rfind("REFERENCE:",0)==0)field="Player Reference:"+field.substr(10);
    sidMetaAppend(information[key],field);
   }
  }
 }
 size_t playerCount()const{return players.size();}
 std::vector<SidIdMatch> identify(const std::vector<std::uint8_t>& data)const{
  std::vector<SidIdMatch> out;
  for(const auto& p:players)if(std::any_of(p.signatures.begin(),p.signatures.end(),[&](const auto& s){return match(s,data);})){auto it=information.find(p.name);out.push_back({p.name,it==information.end()?std::string():it->second});}
  return out;
 }
 static const SidIdDatabase& bundled(){static const SidIdDatabase db(sidid_data::signatures(),sidid_data::information());return db;}
};

// The comments preceding new-format Songlengths.md5 entries carry the exact
// HVSC path, independent of the name of the user's copied/renamed SID file.
using SidHvscPaths=std::map<std::string,std::string>;
inline SidHvscPaths parseSidHvscPaths(std::string_view contents){
 SidHvscPaths out;std::istringstream stream{std::string(contents)};std::string line,path;
 while(std::getline(stream,line)){auto s=sidMetaTrim(line);if(s.empty()){path.clear();continue;}
  if(s[0]==';'){path=sidMetaTrim(std::string_view(s).substr(1));if(path.empty()||path[0]!='/')path.clear();continue;}
  const auto eq=s.find('=');if(eq!=s.npos&&!path.empty()&&sidMetaHash(std::string_view(s).substr(0,eq)))out.emplace(sidMetaLower(std::string_view(s).substr(0,eq)),path);
  path.clear();
 }return out;
}
struct SidStilEntry {std::string general;std::map<unsigned,std::string> songs;};
using SidStilIndex=std::map<std::string,SidStilEntry>;
inline SidStilIndex parseSidStil(std::string_view contents){
 SidStilIndex out;std::istringstream stream{std::string(contents)};std::string line;SidStilEntry* current=nullptr;unsigned song=0;
 while(std::getline(stream,line)){if(!line.empty()&&line.back()=='\r')line.pop_back();auto s=sidMetaTrim(line);if(s.empty()||s[0]=='#'){if(s.empty())current=nullptr;continue;}
  if(line[0]=='/'){current=&out[sidMetaLower(s)];song=0;continue;}if(!current)continue;
  if(s.size()>3&&s[0]=='('&&s[1]=='#'&&s.back()==')'){
   unsigned value=0;bool valid=true;for(size_t i=2;i+1<s.size();++i){if(s[i]<'0'||s[i]>'9'||value>256){valid=false;break;}value=value*10+unsigned(s[i]-'0');}
   if(valid&&value>0&&value<=256){song=value;continue;}
  }
  sidMetaAppend(song?current->songs[song]:current->general,s);
 }return out;
}
inline std::string sidStilNotes(const SidStilIndex& index,const std::string& path,unsigned song){
 auto it=index.find(sidMetaLower(path));if(it==index.end())return {};
 std::string out=it->second.general;auto sub=it->second.songs.find(song);
 if(sub!=it->second.songs.end())sidMetaAppend(out,"Subsong "+std::to_string(song)+":\n"+sub->second);
 return out;
}
// Match only exact normalized names in explicit table fields. Unknown or
// ambiguous records are omitted; preserve source text rather than infer a country.
inline std::string sidMusicianKey(std::string_view s){
 std::string out;for(unsigned char c:s){if(c=='_'||c==','||c==' '||c=='\t'){if(!out.empty()&&out.back()!=' ')out+=' ';}else out+=char(c);}
 return sidMetaLower(sidMetaTrim(out));
}
inline std::string sidHvscMusicianFolder(std::string_view path){
 if(sidMetaLower(path.substr(0,11))!="/musicians/")return {};
 path.remove_prefix(11);const auto first=path.find('/');if(first==path.npos)return {};path.remove_prefix(first+1);const auto end=path.find('/');return end==path.npos?std::string():std::string(path.substr(0,end));
}
inline std::vector<std::string> sidMusicianFields(std::string_view line){
 std::vector<std::string> fields;size_t start=0;
 const bool explicitDelimiter=line.find('|')!=line.npos||line.find('\t')!=line.npos;
 for(size_t i=0;i<line.size();){size_t end=i;
  if(explicitDelimiter){if(line[i]=='|'||line[i]=='\t')end=i+1;}
  else if(line[i]==' '){while(end<line.size()&&line[end]==' ')++end;if(end-i<2)end=i;}
  if(end>i){auto field=sidMetaTrim(line.substr(start,i-start));if(!field.empty())fields.push_back(field);start=end;i=end;}else ++i;
 }
 auto field=sidMetaTrim(line.substr(start));if(!field.empty())fields.push_back(field);return fields;
}
inline std::string sidHvscMusicianRecord(std::string_view contents,std::string_view path,std::string_view author){
 const auto folder=sidHvscMusicianFolder(path);const auto f=sidMusicianKey(folder),a=sidMusicianKey(author);
 std::string reversed;const auto split=folder.find('_');if(split!=folder.npos)reversed=sidMusicianKey(folder.substr(split+1)+" "+folder.substr(0,split));
 std::istringstream input{std::string(contents)};std::string line,match;
 while(std::getline(input,line)){const auto fields=sidMusicianFields(line);if(fields.size()<2)continue;
  bool found=false;for(size_t i=0;i<std::min<size_t>(2,fields.size());++i){auto k=sidMusicianKey(fields[i]);if(!k.empty()&&((!f.empty()&&k==f)||(!a.empty()&&k==a)||(!reversed.empty()&&k==reversed)))found=true;}
  if(found){auto record=sidMetaTrim(line);if(!match.empty()&&match!=record)return {};match=std::move(record);}
 }return match;
}

}
