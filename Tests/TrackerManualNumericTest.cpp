// SPDX-License-Identifier: AGPL-3.0-or-later
// Standalone Release-compatible numeric dialog input regression.
#include "../Source/TrackerManualNumeric.h"
#include <cmath>
#include <iostream>
#include <string_view>
using namespace biscot;
int main(){
 const auto check=[](std::string_view text,bool expected,double v=0.0){
  double found=999.0;
  const bool ok=parseTrackerManualNumeric(text,found);
  if(ok!=expected || (ok && std::abs(found-v)>1e-9)){
   std::cerr<<"BAD numeric input: "<<text<<"\n";
   return false;
  }
  return true;
 };
 bool all=true;
 all &= check("16",true,16);
 all &= check("-1",true,-1);
 all &= check("1000",true,1000);
 all &= check(".125",true,.125);
 all &= check("0,75",true,.75);
 all &= check("  +1,25  ",true,1.25);
 all &= check("-96.25",true,-96.25);
 all &= check("",false);
 all &= check("Speed",false);
 all &= check("1..5",false);
 all &= check("NaN",false);
 all &= check("infinity",false);
 all &= check("1 2",false);
 all &= check("99999999999999999999999999999999999999e+999",false);
 const auto near=[](double a,double b){return std::abs(a-b)<1e-8;};
 all &= near(trackerNumericAdjust(1,1,1024,1,1,NumericKey::up),2);
 all &= near(trackerNumericAdjust(16,1,1000,1,1,NumericKey::pageUp),21);
 all &= near(trackerNumericAdjust(3,-96,96,.01,1,NumericKey::up),3.01);
 all &= near(trackerNumericAdjust(.75,.25,16,.25,1,NumericKey::pageDown),.25);
 all &= near(trackerNumericAdjust(10,-2047,2047,1,1,NumericKey::minimum),-2047);
 all &= near(trackerNumericAdjust(10,0,15,1,1,NumericKey::maximum),15);
 all &= near(trackerNumericAdjust(1.03,.25,16,.25,1,NumericKey::up),1.25);
 all &= near(trackerNumericChoice(-1,{-1,2,9,99},1,NumericKey::up),2);
 all &= near(trackerNumericChoice(3,{-1,2,9,99},1,NumericKey::down),2);
 all &= near(trackerNumericChoice(3,{-1,2,9,99},1,NumericKey::up),9);
 all &= near(trackerNumericSentinelRange(-2,-2,4095999,2000000,1,NumericKey::up),-1);
 all &= near(trackerNumericSentinelRange(-1,-2,4095999,2000000,1,NumericKey::up),2000000);
 all &= near(trackerNumericSentinelRange(2000000,-2,4095999,2000000,1,NumericKey::down),-1);
 all &= near(trackerNumericSentinelRange(2000000,-2,4095999,2000000,1,NumericKey::pageUp),2000005);
 if(!all){std::cerr<<"Numeric editor navigation regression\n";return 1;}
 std::cout<<"TrackerManualNumericTest passed\n";
 return 0;
}
