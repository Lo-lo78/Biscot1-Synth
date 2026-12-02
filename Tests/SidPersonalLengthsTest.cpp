// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../Source/SidPersonalLengths.h"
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
 std::cout<<"OK: manual duration syntax, subsong records, modes, round trip and HVSC refresh preserving manual edits\n";
}
