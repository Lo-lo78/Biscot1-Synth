// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../Source/SidPlaylistSelection.h"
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
 std::cout<<"Playlist mark/range reversal, independent toggles, all/clear and silent boundaries OK\n";
}
