#include "../Source/SidPlayerGridLayout.h"
#include "../Source/SidSliceAutomation.h"
#include <cassert>
#include <iostream>
#include <set>
using namespace biscot;
int main(){
 static_assert(sidAdjacentOperator(0,2,15,-1)==-1);
 static_assert(sidAdjacentOperator(0,4,15,1)==3);
 static_assert(sidAdjacentOperator(1,2,15,-1)==2);
 static_assert(sidAdjacentOperator(14,3,15,1)==44);
 static_assert(sidAdjacentOperator(14,4,15,1)==-1);
 static_assert(sidAdjacentPhysicalChip(0,15,1)==1);
 static_assert(sidAdjacentPhysicalChip(14,15,1)==-1);
 static_assert(sidAdjacentPhysicalChip(14,15,-1)==13);

 std::set<std::string_view> ids;for(const auto& d:sidPlayerParameters)assert(ids.insert(d.id).second);
 for(unsigned c=0;c<sidMaxChips;++c)for(unsigned op=0;op<3;++op)for(unsigned f=0;f<sidNoiseFieldCount;++f){
  const auto base=sidNoiseSynthesisIndex(op,f),i=sidChipParameter(base,c);
  assert(sidBaseParameter(i)==base&&sidSliceEligible(i)&&sidPlayerParameters[i].initial==0.f);
  assert(sidPlayerParameters[i].page==int(op)+2&&sidAuditionValue(i,sidPlayerParameters[i].max,true)==0.f);
  assert(sidSliceDiscrete(i)==(f>=4&&f<=7));
 }

 for(unsigned chip=0;chip<3;++chip){for(unsigned op=0;op<3;++op){const auto& p=sidPlayerParameters[sidChipParameter(sidVoiceIndex(op),chip)];if(p.max!=400||p.initial!=100)return 1;}}
 if(sidPageSelection(2,4,9,0)!=9||sidPageSelection(4,3,7,0)!=7||sidPageSelection(4,5,9,2)!=2||sidPageSelection(5,2,9,3)!=3)return 2;
 std::vector<size_t> rows{39,40,41,42,43,44,55,168,169,170,171};for(size_t i=sidFxRoutingFirst;i<sidFxRoutingEnd;++i)rows.push_back(i);
 const size_t curveFirst=sidPlayerParameters.size()+1;
 for(bool slice:{false,true}){auto r=slice?sidSliceGridRows(rows,curveFirst):rows;SidPlayerGridLayout layout(r,7,8,curveFirst);int factor=slice?2:1;if(layout.columns()!=5||layout.maxRows()!=11*factor)return 3;
 for(int col=0;col<5;++col){const int start=layout.at(col,0);if(start<0||r[size_t(start)]!=(col==0?39:sidFxModeIndex(size_t(col-1))))return 4;auto b=layout.bounds(start);if(layout.move(b.second,1,0)!=b.second||layout.move(start,-1,0)!=start)return 5;if(col<4&&layout.move(start,0,1)!=layout.at(col+1,0))return 6;}
 if(layout.move(0,0,-1)!=0||layout.move(layout.at(4,0),0,1)!=layout.at(4,0))return 7;}
 for(unsigned e=0;e<=6;++e){if(sidPlayerDigiLevel(0,e)!=0||sidPlayerDigiLevel(100,e)!=(sidUsesResidFilter(e)?1.:20.))return 8;}
 if(sidPlayerDigiLevel(10000,0)!=2000.)return 9;
 std::cout<<"OK: all nine operator volume ranges, operator focus, five FX columns and Digi calibration\n";
}
