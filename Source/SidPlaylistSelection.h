// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <algorithm>
#include <vector>
namespace biscot {
// Marks are independent of the focused/playing row. A Shift run keeps the
// previous marks and can be contracted by reversing the arrows.
class SidPlaylistSelection {
 std::vector<unsigned char> marks,base;
 int anchor=-1, cursor=-1;
public:
 void endRange(){anchor=cursor=-1;base.clear();}
 void resize(int n){if(int(marks.size())!=n){endRange();marks.resize(n,0);}}
 bool marked(int row)const{return row>=0&&row<int(marks.size())&&marks[row]!=0;}
 void clear(){endRange();std::fill(marks.begin(),marks.end(),0);}
 void all(){endRange();std::fill(marks.begin(),marks.end(),1);}
 void swapRows(int a,int b){endRange();if(a>=0&&b>=0&&a<int(marks.size())&&b<int(marks.size()))std::swap(marks[a],marks[b]);}
 void toggle(int row){endRange();if(row>=0&&row<int(marks.size()))marks[row]=!marks[row];}
 std::vector<int> rows()const{std::vector<int> result;for(int i=0;i<int(marks.size());++i)if(marked(i))result.push_back(i);return result;}
 int extend(int row,int direction,bool* changed=nullptr){
  if(changed)*changed=false;
  const int n=int(marks.size());if(row<0||row>=n||!direction)return row;
  if(anchor<0||std::clamp(cursor,0,n-1)!=row){anchor=cursor=row;base=marks;}
  // Virtual position n lets the last row be marked without moving focus.
  const int next=std::clamp(cursor+(direction>0?1:-1),-1,n);
  if(next==cursor)return std::clamp(cursor,0,n-1);
  cursor=next;const auto previous=changed?marks:std::vector<unsigned char>{};
  marks=base;
  if(cursor>anchor){for(int i=anchor;i<cursor;++i)marks[i]=1;}
  else if(cursor<anchor){for(int i=std::max(0,cursor);i<=anchor;++i)marks[i]=1;}
  if(changed)*changed=marks!=previous;
  return std::clamp(cursor,0,n-1);
 }
};
}
