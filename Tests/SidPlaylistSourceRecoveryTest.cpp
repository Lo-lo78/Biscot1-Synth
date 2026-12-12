// Real libsidplayfp MD5, not a filename-only mock.
#include "../Source/SidPlaylistSourceRecovery.h"
#include <iostream>
#include <chrono>
#include <cstdlib>
using namespace biscot;
namespace fs=std::filesystem;
static void require(bool b,const char* msg){if(!b){std::cerr<<msg<<'\n';std::exit(1);}}
static void put(const fs::path& path,const std::vector<std::uint8_t>& bytes){fs::create_directories(path.parent_path());std::ofstream out(path,std::ios::binary);out.write(reinterpret_cast<const char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));require(bool(out),"write fixture");}
int main(int argc,char** argv){
 require(argc==2,"pass TestTone.sid");std::ifstream input(sidRecoveryPath(argv[1]),std::ios::binary);std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(input)),{});require(bytes.size()>128,"fixture");
 SidTune tune(bytes.data(),static_cast<uint_least32_t>(bytes.size()));char md5[SidTune::MD5_LENGTH+1]{};require(tune.getStatus()&&tune.createMD5New(md5),"real fixture MD5");
 const std::string hash(md5);require(sidRecoveryMatches(bytes,hash,1),"real SID identity");require(!sidRecoveryMatches(bytes,"00000000000000000000000000000000",1),"wrong MD5 rejected");require(!sidRecoveryMatches(bytes,hash,257),"invalid subsong rejected");
 for(const auto* path:{"/../Other.sid","/GAMES/../Other.sid","//server/Other.sid","/C:/Other.sid","/GAMES\\Other.sid","/GAMES/CON.sid","/GAMES/Other.sid/","/GAMES/Other.txt"})require(!sidRecoveryHvscRelative(path),"unsafe path rejected");
 require(sidRecoveryHvscRelative("/MUSICIANS/A/Test.sid").value_or("")=="MUSICIANS/A/Test.sid","root-relative HVSC path");
 require(sidRecoveryRelatedName("On_the_Road_Again2.sid","On_the_Road_Again.sid","On_the_Road_Again.sid"),"numbered collision");
 require(sidRecoveryRelatedName("Test (2).SID","Test3.sid","Test.sid"),"original title recovers collision");
 require(!sidRecoveryRelatedName("Test_remix.sid","Test.sid","Test.sid"),"unrelated name");
 const auto temp=fs::temp_directory_path()/("biscot-recovery-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
 struct Cleanup{fs::path p;~Cleanup(){std::error_code e;fs::remove_all(p,e);}} cleanup{temp};
 const auto portable=temp/"portable",vst=temp/"vst";fs::create_directories(portable/"SID");
 const std::string name="On_the_Road_Again.sid";
 put(vst/"SID"/name,bytes);
 require(sidRecoverPlaylistSource(portable,name,name,hash,1).empty(),"never borrow from another product root");
 auto wrong=bytes;wrong.back()^=0x40;
 put(portable/"SID"/"On_the_Road_Again2.sid",wrong);
 require(sidRecoverPlaylistSource(portable,name,name,hash,1).empty(),"same title different bytes rejected by MD5");
 put(portable/"SID"/"On_the_Road_Again3.sid",bytes);
 require(sidRecoverPlaylistSource(portable,name,name,hash,1)==bytes,"local numbered copy recovered");
 fs::remove(portable/"SID"/"On_the_Road_Again3.sid");
 const auto docs=portable/"HVSC"/"DOCUMENTS";fs::create_directories(docs);
 const auto song=portable/"HVSC"/"MUSICIANS"/"T"/"Different_Name.sid";put(song,bytes);
 auto index=[&](const std::string& p){std::ofstream out(docs/"Songlengths.md5");out<<"[Database]\n; "<<p<<'\n'<<hash<<"=1:00\n";};
 index("/MUSICIANS/T/Different_Name.sid");
 require(sidRecoverPlaylistSource(portable,name,name,hash,1)==bytes,"HVSC path via verified MD5 despite rename");
 require(!fs::exists(portable/"SID"/name),"lookup itself does not mutate library");
 put(song,wrong);require(sidRecoverPlaylistSource(portable,name,name,hash,1).empty(),"stale HVSC index rejected");
 put(portable/"outside.sid",bytes);index("/../outside.sid");require(sidRecoverPlaylistSource(portable,name,name,hash,1).empty(),"index traversal rejected");
 std::cout<<"OK SID playlist source recovery (real SID MD5, independent roots, numbered names, stale index, unsafe path)\n";
}
