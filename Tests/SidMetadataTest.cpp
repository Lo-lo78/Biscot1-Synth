// JUCE-free regressions for SIDId and HVSC metadata (including MSVC Release).
#include "../Source/SidMetadata.h"
#include <iostream>
using namespace biscot;
int main(){
 int failures=0;
 const auto check=[&](bool ok,const char* desc){if(!ok){++failures;std::cerr<<desc<<'\n';}};
 const SidIdDatabase db("First\n11 ?? 33 AND 44 55 END\nSecond\n44 55 END\nThird\n01 02 END\nCC DD END\n", "First\n   AUTHOR: Test\n RELEASED: 2005\nREFERENCE: example\n\nSecond\n NAME: Extra\n");
 const auto hits=db.identify({0x11,0,0x33,0,0x44,0,0x44,0x55});
 check(hits.size()==2&&hits[0].name=="First"&&hits[1].name=="Second","wildcard, AND retry and multi-signature priority");
 check(!hits.empty()&&hits[0].information.find("Player Author: Test")!=std::string::npos&&hits[0].information.find("Player Release: 2005")!=std::string::npos,"player info fields");
 check(db.identify({0x11,0,0x33,0x44}).empty(),"reject truncated signature");
 const auto eof=db.identify({0xcc,0xdd});check(eof.size()==1&&eof[0].name=="Third","last byte match and alternate signature");
 check(db.identify({0,0,0}).empty(),"unknown file");
 check(SidIdDatabase::bundled().playerCount()>300,"bundled SIDId catalog");
 const std::string hash="0123456789abcdef0123456789abcdef";
 const auto paths=parseSidHvscPaths("[Database]\r\n; /MUSICIANS/A/Test.sid\r\n"+hash+"=1:23 2:34\n; unrelated comment\n11111111111111111111111111111111=2:00\n");
 check(paths.size()==1&&paths.at(hash)=="/MUSICIANS/A/Test.sid","MD5 to original HVSC path, not renamed local filename");
 const auto stil=parseSidStil("# STIL\r\n/MUSICIANS/A/Test.sid\r\nCOMMENT: Global comment\r\n(#1)\r\n  TITLE: First song\r\n(#2)\r\n  TITLE: Second song\r\n         /continuation\r\n\r\n/MUSICIANS/A/Other.sid\nCOMMENT: Other file\n");
 auto notes=sidStilNotes(stil,"/musicians/a/test.sid",2);
 check(notes.find("Global comment")!=std::string::npos&&notes.find("Second song")!=std::string::npos&&notes.find("First song")==std::string::npos&&notes.find("Other file")==std::string::npos&&notes.find("/continuation")!=std::string::npos,"file-level and current-subsong comments only");
 check(sidStilNotes(stil,"/MUSICIANS/A/Test.sid",3)=="COMMENT: Global comment","no comment for current subsong");
 check(sidStilNotes(stil,"/absent.sid",1).empty(),"no invented STIL entry");
 check(sidMetaUtf8("\xf6")=="\xc3\xb6"&&sidMetaUtf8("\xc3\xb6")=="\xc3\xb6","ISO-8859-1 and UTF-8 conversion");
 check(sidHvscMusicianRecord("Hubbard | Rob Hubbard | United Kingdom\nOther | Other Name | Germany\n","/MUSICIANS/H/Hubbard_Rob/Commando.sid","Rob Hubbard").find("United Kingdom")!=std::string::npos,"exact musician record");
 check(sidHvscMusicianRecord("Test | Rob Hubbard | UK\nTest2 | Rob Hubbard | Germany\n","/MUSICIANS/H/Hubbard_Rob/Commando.sid","Rob Hubbard").empty(),"ambiguous musician omitted");
 std::cout<<"SID metadata failures: "<<failures<<'\n';return failures?1:0;
}
