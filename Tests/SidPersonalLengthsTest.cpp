// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../Source/SidPersonalLengths.h"
#include "../Source/SidPlaylistTiming.h"
#include <iostream>
using namespace biscot;
int main(){
 if(parseSidManualLength("5.23")!=323000||parseSidManualLength("5:23")!=323000||parseSidManualLength("4:33.108")!=273108||parseSidManualLength("4.33.108")!=273108||parseSidManualLength("0.01.5")!=1500)return 1;
 for(auto invalid:{"", "5", "5.60", "-1.10", "1.1", "0.00", "1.01.1234", "999999999.59", "1.10x", "1..01"})if(parseSidManualLength(invalid)!=-1)return 2;
 if(sidLengthLabel(323000)!="5.23"||sidLengthLabel(273108,true)!="4.33.108"||sidLengthLabel(-1)!="Length unknown")return 3;
 const std::string hash="0abd3403504a324100ac70168a2e8d3c";
 SidPersonalLengths records;records[{hash,1}].database=5108;records[{hash,6}].database=17255;records[{hash,6}].manual=32000;records[{hash,7}].manual=180000;
 std::istringstream input(writeSidPersonalLengths(records));auto restored=readSidPersonalLengths(input);
 if(restored.size()!=3||effectiveSidLength(restored,hash,1,SidLengthMode::manual)!=5108||effectiveSidLength(restored,hash,6,SidLengthMode::manual)!=32000||effectiveSidLength(restored,hash,6,SidLengthMode::database)!=17255||effectiveSidLength(restored,hash,6,SidLengthMode::infinite)!=-1||effectiveSidLength(restored,hash,7,SidLengthMode::manual)!=180000||effectiveSidLength(restored,hash,7,SidLengthMode::database)!=-1)return 4;
 restored[{hash,6}].database=17000;if(effectiveSidLength(restored,hash,6,SidLengthMode::manual)!=32000)return 5;
 std::istringstream invalid("junk 1 4 5\n"+hash+" 0 42 100\n"+hash+" 257 30 10\n");if(!readSidPersonalLengths(invalid).empty())return 6;
 // Row-local trims override all global modes without modifying sibling records.
 if(sidTrackEnd(5108,32000)!=32000||sidTrackEnd(-1,32000)!=32000||sidTrackEnd(5108,-1)!=5108||sidTrackEnd(-1,-1)!=-1)return 7;
 if(!sidValidTrim(1000,32000,5108)||!sidValidTrim(1000,-1,-1)||!sidValidTrim(-1,-1,5108)||!sidValidTrim(0,32000,-1))return 8;
 if(sidValidTrim(32000,32000,-1)||sidValidTrim(6000,-1,5108)||sidValidTrim(0,0,-1)||sidValidTrim(-2,1000,-1))return 9;
 if(sidTrackDuration(1000,32000)!=31000||sidTrackDuration(-1,5108)!=5108||sidTrackDuration(1000,-1)!=-1||sidLengthFrames(1000,48000)!=48000)return 10;
 if(effectiveSidLength(restored,hash,1,SidLengthMode::database)!=5108||effectiveSidLength(restored,hash,6,SidLengthMode::manual)!=32000)return 11;
 // The exact decimal text from Ctrl+J must round-trip in both trim fields.
 for(const auto& [text,expected]:std::map<std::string,int>{{"253.720",253720},{"4.13.720",253720},{"4:13.720",253720},{"7.57",477000},{"7:57",477000},{"7.570",7570},{"253,72",253720},{"253",253000},{"0",0},{"0.000",0},{"0.00",0},{"0:00.000",0},{" 253.720 ",253720},{"",-1},{"  ",-1},{"2147483.647",2147483647}})if(parseSidTrimMilliseconds(text)!=expected)return 12;
 for(auto invalid:{"-1", "7.60", "1.01.1234", "1..01", "253.7200", "1:60", "1:23x", "2147483.648", "999999999999999999999999", "abc", "."})if(parseSidTrimMilliseconds(invalid)!=-2)return 13;
 if(!sidValidTrim(parseSidTrimMilliseconds("253.720"),parseSidTrimMilliseconds("7.57"),-1)||sidValidTrim(parseSidTrimMilliseconds("253.720"),parseSidTrimMilliseconds("253.720"),-1))return 14;
 std::cout<<"OK: manual duration syntax, subsong records, modes, round trip and HVSC refresh preserving manual edits, independent track trim and duration\n";
}
