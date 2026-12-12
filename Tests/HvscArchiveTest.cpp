#include "../Source/HvscArchive.h"
#include <iostream>
#include <chrono>
using namespace biscot::hvsc;
void makeArchive(const fs::path& p,bool bad=false){
 auto* a=archive_write_new();require(a,"writer");require(archive_write_set_format_7zip(a)==ARCHIVE_OK,"7z writer");
#ifdef _WIN32
 require(archive_write_open_filename_w(a,p.c_str())==ARCHIVE_OK,"open archive");
#else
 require(archive_write_open_filename(a,p.c_str())==ARCHIVE_OK,"open archive");
#endif
 for(const auto* name:{"C64Music/MUSICIANS/a.sid","C64Music/GAMES/a.sid","C64Music/DEMOS/a.sid","C64Music/DOCUMENTS/Songlengths.md5","C64Music/DOCUMENTS/STIL.txt",bad?"../escape":"C64Music/DOCUMENTS/Musicians.txt"}){
  auto* e=archive_entry_new();archive_entry_set_pathname(e,name);archive_entry_set_filetype(e,AE_IFREG);archive_entry_set_perm(e,0644);const std::string contents=std::string(name).ends_with("Songlengths.md5")?"[Database]\n":std::string(name).ends_with("STIL.txt")?"SID Tune Information List\n":"test";archive_entry_set_size(e,contents.size());require(archive_write_header(a,e)==ARCHIVE_OK,"header");require(archive_write_data(a,contents.data(),contents.size())==static_cast<la_ssize_t>(contents.size()),"data");archive_entry_free(e);
 }require(archive_write_close(a)==ARCHIVE_OK,"close");archive_write_free(a);
}
int main(){try{
 auto release=findRelease(R"({"full":"https:\/\/hvsc.brona.dk\/HVSC\/HVSC_85-all-of-them.7z","update":"https://hvsc.brona.dk/HVSC/HVSC_Update_86.7z"})");require(release.version==85,"manifest");require(findRelease("https://example.com/HVSC_86-all-of-them.rar").version==0,"unsupported format");
 for(auto s:{"../escape","a/../b","/absolute","C:/a","a\\b","a/CON.txt","a/x.","a//b"})require(!safeRelative(s),"unsafe path accepted");
 auto base=fs::temp_directory_path()/("biscot-hvsc-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));fs::create_directory(base);struct Cleanup{fs::path p;~Cleanup(){removeStage(p);}} cleanup{base};
 makeArchive(base/"test.7z");int extracted=0;auto source=unpack(base/"test.7z",base/"stage",[]{},[&](int count){require(count>=extracted,"extraction progress reversed");extracted=count;});require(extracted==6,"extraction progress count");auto root=base/"HVSC";publish(source,root,85);require(installed(root)==85,"first install");require((fs::status(root/"GAMES/a.sid").permissions()&fs::perms::owner_write)==fs::perms::none,"read-only SID");
 source=unpack(base/"test.7z",base/"stage2",[]{});publish(source,root,86);require(installed(root)==86,"update");
 fs::rename(root,base/".hvsc-previous");recover(root);require(installed(root)==86,"recovery");
 makeArchive(base/"bad.7z",true);bool rejected=false;try{unpack(base/"bad.7z",base/"bad",[]{});}catch(...){rejected=true;}require(rejected&&!fs::exists(base/"escape")&&installed(root)==86,"unsafe archive rejection");
 std::cout<<"HVSC archive tests passed\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
