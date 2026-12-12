// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <cstdint>
#include <archive.h>
#include <archive_entry.h>
#include <filesystem>
#include <fstream>
#include <regex>
#include <set>
#include <stdexcept>
#include <string>
#include <functional>
#include <memory>
#include <algorithm>
namespace biscot::hvsc {
namespace fs=std::filesystem;
struct Release { int version=0; std::string url; };
// The version endpoint supplies download URLs. Never manufacture a mirror URL
// from a version alone, and never run an executable from a downloaded archive.
inline Release findRelease(std::string text){
 for(size_t p=0;(p=text.find("\\/",p))!=std::string::npos;)text.replace(p,2,"/");
 static const std::regex full(R"((https://[A-Za-z0-9.-]+(?::443)?/[A-Za-z0-9_./%+~()-]*HVSC_([0-9]{1,4})-all-of-them\.7z))",std::regex::icase);
 Release result;
 for(std::sregex_iterator i(text.begin(),text.end(),full),end;i!=end;++i){const int v=std::stoi((*i)[2]);if(v>result.version)result={v,(*i)[1]};}
 return result;
}
inline std::string lower(std::string s){for(auto& c:s)if(c>='A'&&c<='Z')c=char(c+32);return s;}
inline bool safeRelative(std::string path){
 if(path.empty()||path.size()>1024||path.front()=='/'||path.find('\\')!=path.npos||path.find(':')!=path.npos)return false;
 if(path.back()=='/')path.pop_back();
 for(size_t start=0;;){const auto end=path.find('/',start);const auto part=path.substr(start,end-start);
  if(part.empty()||part=="."||part==".."||part.back()=='.'||part.back()==' '||part.find_first_of("<>\"|?*")!=part.npos)return false;
  for(unsigned char c:part)if(c<32||c==127)return false;
  const auto base=lower(part.substr(0,part.find('.')));
  if(base=="con"||base=="prn"||base=="aux"||base=="nul"||base=="conin$"||base=="conout$"||(base.size()==4&&(base.rfind("com",0)==0||base.rfind("lpt",0)==0)&&base[3]>='0'&&base[3]<='9'))return false;
  if(end==path.npos)break;start=end+1;
 }return true;
}
inline void require(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
inline fs::path document(const fs::path& root,const std::string& name){
 const auto dir=root/"DOCUMENTS";std::error_code ec;
 if(!fs::is_directory(dir,ec))return {};
 for(const auto& item:fs::directory_iterator(dir,ec))if(item.is_regular_file()&&lower(item.path().filename().string())==lower(name))return item.path();
 return {};
}
inline bool validCorpus(const fs::path& p){
 std::error_code ec;return fs::is_directory(p/"MUSICIANS",ec)&&fs::is_directory(p/"GAMES",ec)&&fs::is_directory(p/"DEMOS",ec)&&!document(p,"Songlengths.md5").empty()&&!document(p,"STIL.txt").empty();
}
inline int installed(const fs::path& root){std::ifstream in(root/".biscot-hvsc-version");int v=0;if(in>>v&&v>0&&v<10000&&validCorpus(root))return v;return 0;}
inline void removeStage(const fs::path& path) noexcept {
 try{std::error_code ec;if(!fs::exists(path,ec))return;
  for(fs::recursive_directory_iterator it(path,fs::directory_options::skip_permission_denied,ec),end;it!=end&&!ec;it.increment(ec)){std::error_code fileError;if(fs::is_regular_file(it->symlink_status(fileError)))fs::permissions(it->path(),fs::perms::owner_write,fs::perm_options::add,fileError);}
  fs::remove_all(path,ec);
 }catch(...){}
}
// The native Windows file chooser cannot enforce an immutable browser. Mark
// managed archive files read-only as a best-effort OS-level safeguard. The
// updater can still replace the whole directory and remove its old backup.
inline void protectFiles(const fs::path& root){
 for(const auto& entry:fs::recursive_directory_iterator(root)){
  const auto status=entry.symlink_status();
  require(!fs::is_symlink(status),"Unexpected link in HVSC collection");
  if(fs::is_regular_file(status))fs::permissions(entry.path(),fs::perms::owner_write|fs::perms::group_write|fs::perms::others_write,fs::perm_options::remove);
 }
}
inline bool headerContains(const fs::path& file,const char* text){
 std::ifstream in(file,std::ios::binary);char buf[8192];in.read(buf,sizeof buf);return std::string(buf,static_cast<size_t>(in.gcount())).find(text)!=std::string::npos;
}
inline fs::path unpack(const fs::path& archiveFile,const fs::path& stage,const std::function<void()>& check,const std::function<void(int)>& report={}){
 require(fs::create_directory(stage),"Cannot create HVSC extraction directory");
 std::unique_ptr<archive,decltype(&archive_read_free)> reader(archive_read_new(),archive_read_free);
 require(bool(reader),"Cannot initialize archive reader");
 require(archive_read_support_format_7zip(reader.get())==ARCHIVE_OK,"7z decoder unavailable");
#ifdef _WIN32
 require(archive_read_open_filename_w(reader.get(),archiveFile.c_str(),65536)==ARCHIVE_OK,"Invalid HVSC 7z archive");
#else
 require(archive_read_open_filename(reader.get(),archiveFile.c_str(),65536)==ARCHIVE_OK,"Invalid HVSC 7z archive");
#endif
 std::set<std::string> paths;archive_entry* e=nullptr;int entries=0, sidCount=0;std::uint64_t total=0;char buf[65536];
 for(;;){check();const auto result=archive_read_next_header(reader.get(),&e);if(result==ARCHIVE_EOF)break;require(result==ARCHIVE_OK,"Damaged HVSC archive");
  require(++entries<=150000,"HVSC archive has too many entries");
  if(report)report(entries-1);
  const auto* name=archive_entry_pathname_utf8(e);if(!name)name=archive_entry_pathname(e);require(name!=nullptr,"Invalid HVSC filename");
  std::string path(name);require(safeRelative(path),"Unsafe HVSC filename");if(path.back()=='/')path.pop_back();
  require(paths.insert(lower(path)).second,"Duplicate HVSC archive path");
  require(!archive_entry_symlink(e)&&!archive_entry_hardlink(e),"Links are not allowed in HVSC");
  const auto type=archive_entry_filetype(e);require(type==AE_IFREG||type==AE_IFDIR,"Unsupported HVSC archive entry");
  const auto dest=stage/fs::u8path(path);if(type==AE_IFDIR){fs::create_directories(dest);continue;}
  const auto size=archive_entry_size(e);require(size>=0&&size<=64ll*1024*1024,"HVSC entry exceeds size limit");
  total+=std::uint64_t(size);require(total<=1024ull*1024*1024,"HVSC expanded size exceeds limit");
  fs::create_directories(dest.parent_path());require(!fs::exists(dest),"Duplicate HVSC file");std::ofstream out(dest,std::ios::binary);require(bool(out),"Cannot create HVSC file");
  std::uint64_t written=0;for(;;){check();const auto n=archive_read_data(reader.get(),buf,sizeof buf);require(n>=0,"HVSC archive CRC or data error");if(!n)break;written+=std::uint64_t(n);require(written<=std::uint64_t(size),"HVSC entry size mismatch");out.write(buf,n);require(bool(out),"Cannot write HVSC file");}
  out.close();require(bool(out)&&written==std::uint64_t(size),"Incomplete HVSC file");if(lower(dest.extension().string())==".sid")++sidCount;
 }
 if(report)report(entries);
 require(sidCount>0,"HVSC contains no SID files");
 if(validCorpus(stage))return stage;
 fs::path root;for(const auto& item:fs::directory_iterator(stage))if(item.is_directory()&&validCorpus(item.path())){require(root.empty(),"Multiple HVSC collections in archive");root=item.path();}
 require(!root.empty(),"HVSC collection layout or databases missing");return root;
}
// Only a previously managed collection may be replaced. The backup survives
// a process interruption between the two renames; next check can restore it.
inline void recover(const fs::path& root){const auto backup=root.parent_path()/".hvsc-previous";if(!fs::exists(root)&&installed(backup)>0)fs::rename(backup,root);}
inline void publish(const fs::path& source,const fs::path& root,int version){
 require(validCorpus(source)&&version>0,"Invalid HVSC collection");
 {std::ofstream marker(source/".biscot-hvsc-version");marker<<version<<'\n';marker.close();require(bool(marker),"Cannot record HVSC version");}
 require(headerContains(document(source,"Songlengths.md5"),"[Database]")&&headerContains(document(source,"STIL.txt"),"SID Tune Information List"),"Invalid HVSC database headers");
 protectFiles(source);
 const auto backup=root.parent_path()/".hvsc-previous";
 recover(root);require(!fs::exists(root)||installed(root)>0,"Existing HVSC folder is not managed by Biscot; move it before installing");
 if(fs::exists(backup)){require(installed(root)>0&&installed(backup)>0,"Unexpected HVSC backup folder");removeStage(backup);require(!fs::exists(backup),"Cannot remove old HVSC backup");}
 if(fs::exists(root))fs::rename(root,backup);
 try{fs::rename(source,root);}catch(...){if(!fs::exists(root)&&fs::exists(backup))fs::rename(backup,root);throw;}
 if(fs::exists(backup))removeStage(backup);
}
}
