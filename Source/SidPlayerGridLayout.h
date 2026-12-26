#pragma once
#include <algorithm>
#include <vector>
#include <utility>
#include "SidPlayerParameters.h"
namespace biscot {
inline constexpr bool sidOperatorPage(int page) noexcept {return page>=2&&page<=4;}
// All operator pages have the same ordering, including slice curve rows.
inline constexpr int sidPageSelection(int oldPage,int newPage,int oldRow,int savedRow) noexcept {
 return sidOperatorPage(oldPage)&&sidOperatorPage(newPage)?oldRow:savedRow;
}
// SID operators are one linear sequence of 3 voices per physical chip.
inline constexpr int sidAdjacentOperator(int chip,int page,int chips,int direction) noexcept {
 const int current=chip*3+page-2,next=current+(direction<0?-1:1);
 return chips<=0||chip<0||chip>=chips||!sidOperatorPage(page)||next<0||next>=chips*3?-1:next;
}
inline constexpr int sidAdjacentPhysicalChip(int chip,int chips,int direction) noexcept {
 const int next=chip+(direction<0?-1:1);return next>=0&&next<chips?next:-1;
}
struct SidPlayerGridLayout {
 std::vector<int> starts;
 explicit SidPlayerGridLayout(const std::vector<size_t>& entries,int page,int rowsPerColumn,size_t curveFirst){
  const int count=int(entries.size());if(!count)return;
  starts.push_back(0);
  if(page==7){
   // Delay, then one column per FX slot. Curve rows stay with their parameter.
   for(int i=1;i<count;++i){const auto id=entries[size_t(i)];
    if(id<curveFirst&&sidIsFxRouting(id)&&(id-sidFxRoutingFirst)%sidFxRoutingStride==0)starts.push_back(i);}
  }else for(int i=rowsPerColumn;i<count;i+=rowsPerColumn)starts.push_back(i);
  starts.push_back(count);
 }
 int columns()const noexcept{return std::max(0,int(starts.size())-1);}
 int column(int row)const noexcept {return std::clamp(int(std::upper_bound(starts.begin(),starts.end(),row)-starts.begin())-1,0,std::max(0,columns()-1));}
 std::pair<int,int> bounds(int row)const noexcept {if(!columns())return {0,0};const int c=column(row);return {starts[size_t(c)],starts[size_t(c+1)]-1};}
 int maxRows()const noexcept{int n=0;for(int c=0;c<columns();++c)n=std::max(n,starts[size_t(c+1)]-starts[size_t(c)]);return n;}
 int at(int col,int row)const noexcept {if(col<0||col>=columns()||row<0||starts[size_t(col)]+row>=starts[size_t(col+1)])return -1;return starts[size_t(col)]+row;}
 int move(int selected,int row,int col)const noexcept {
  if(!columns())return selected;const int old=column(selected),c=old+col;if(c<0||c>=columns())return selected;
  return std::clamp(starts[size_t(c)]+selected-starts[size_t(old)]+row,starts[size_t(c)],starts[size_t(c+1)]-1);
 }
};
}
