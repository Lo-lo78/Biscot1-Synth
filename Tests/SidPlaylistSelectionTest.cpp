// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../Source/SidPlaylistSelection.h"
#include "../Source/SidExportSelection.h"
#include <iostream>
using namespace biscot;
int main(){
 SidPlaylistSelection m;m.resize(10);int r=4;
 for(int i=0;i<3;++i)r=m.extend(r,1);
 if(r!=7||m.rows()!=std::vector<int>{4,5,6})return 1;
 r=m.extend(r,-1);if(r!=6||m.rows()!=std::vector<int>{4,5})return 2;
 for(int i=0;i<3;++i)r=m.extend(r,-1);
 if(r!=3||m.rows()!=std::vector<int>{3,4})return 3;
 m.endRange();m.toggle(8);if(m.rows()!=std::vector<int>{3,4,8})return 4;
 r=m.extend(8,1);r=m.extend(r,1);if(r!=9||m.rows()!=std::vector<int>{3,4,8,9})return 5;
 r=m.extend(r,-1);if(r!=9||m.rows()!=std::vector<int>{3,4,8})return 6;
 m.endRange();m.toggle(8);if(m.rows()!=std::vector<int>{3,4})return 7;
 m.all();if(m.rows().size()!=10)return 8;m.clear();if(!m.rows().empty())return 9;
 m.toggle(0);m.resize(12);if(m.rows()!=std::vector<int>{0})return 10;
 m.clear();r=m.extend(0,-1);if(r!=0||m.rows()!=std::vector<int>{0})return 11;
 r=m.extend(r,1);if(r!=0||!m.rows().empty())return 12;
 // At the last row, the first Shift+Down marks it; repeated presses
 // must not be reported as a selection change. Reversal unmarks it.
 m.clear();bool changed=false;r=m.extend(11,1,&changed);if(r!=11||!changed||!m.marked(11))return 13;
 r=m.extend(r,1,&changed);if(r!=11||changed||!m.marked(11))return 14;
 r=m.extend(r,-1,&changed);if(r!=11||!changed||m.marked(11))return 15;
 m.clear();r=m.extend(0,-1,&changed);if(r!=0||!changed||!m.marked(0))return 16;
 r=m.extend(r,-1,&changed);if(r!=0||changed||!m.marked(0))return 17;
 r=m.extend(r,1,&changed);if(r!=0||!changed||m.marked(0))return 18;
 if(sidExportRows({},2,12)!=std::vector<int>{2})return 19;
 if(sidExportRows({8,2,6,2},6,12)!=std::vector<int>{2,6,8})return 20;
 if(sidExportRows({8,2,6},4,12)!=std::vector<int>{2,4,6,8})return 21;
 if(sidExportRows({-1,12,2},-1,12)!=std::vector<int>{2})return 22;
 if(!sidExportRows({},-1,0).empty())return 23;
 m.resize(12);m.all();if(sidExportRows(m.rows(),4,12).size()!=12)return 24;
 for(int f=1;f<=5;++f){for(int rate:{44100,48000,88200,96000,176400,192000})if(sidExportRateValid(f,rate)!=(f<=3||rate<=48000))return 25;
 if(sidExportRateValid(f,22050))return 26;}
 if(sidExportRateValid(0,44100)||sidExportRateValid(6,48000))return 27;
 m.clear();m.toggle(2);m.toggle(5);m.swapRows(2,3);if(m.rows()!=std::vector<int>{3,5})return 28;
 m.swapRows(5,4);if(m.rows()!=std::vector<int>{3,4})return 29;
 m.swapRows(3,4);if(m.rows()!=std::vector<int>{3,4})return 30;
 m.swapRows(-1,0);m.swapRows(11,12);if(m.rows()!=std::vector<int>{3,4})return 31;
 std::cout<<"Playlist mark/range reversal, independent toggles, all/clear, silent boundaries, export selection and sample rate validation OK\n";
}
