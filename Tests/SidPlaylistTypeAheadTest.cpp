#include "../Source/SidPlaylistTypeAhead.h"
#include <array>
#include <cstdlib>
#include <iostream>
#include <vector>
using namespace biscot;
static void check(bool b){if(!b)std::abort();}
int main(){
 std::array<std::u32string,6> titles{U"cougar",U"leopard",U"lemur",U"lion",U"llama",U"tiger"};
 SidPlaylistTypeAhead search;
 auto hit=[&](char32_t c,int row,unsigned t){return search.next(c,row,int(titles.size()),t,[&](int i,const auto& prefix){return titles[i].starts_with(prefix);});};
 check(hit(U'l',0,100)==1);check(hit(U'l',1,200)==2);check(hit(U'a',2,300)==4);
 check(hit(U'l',4,1400)==1);check(hit(U'e',1,1500)==1);check(hit(U'm',1,1600)==2);check(hit(U'z',2,1700)==-1);check(hit(U't',2,2800)==5);
 search.reset();check(hit(U'l',4,0xfffffff0u)==1);check(hit(U'e',1,10)==1);
 for(int n=1;n<12;++n)for(int active=0;active<n;++active){
  check(sidPlaylistAdjacentTab(active,n,-1)==(active?active-1:-1));check(sidPlaylistAdjacentTab(active,n,1)==(active+1<n?active+1:-1));
  for(int target=0;target<n;++target)if(target!=active){
   std::vector<int> parked;for(int i=0;i<n;++i)if(i!=active)parked.push_back(i);
   const auto index=sidPlaylistInactiveIndex(active,target);check(parked[index]==target);parked.erase(parked.begin()+index);
   auto copy=parked;copy.insert(copy.begin()+sidPlaylistParkIndex(active,target),active);copy.insert(copy.begin()+target,target);
   for(int i=0;i<n;++i)check(copy[i]==i);
   parked.insert(parked.begin()+sidPlaylistAfterClose(active,target),target);for(int i=0;i<n-1;++i)check(parked[i]==i+(i>=active));
  }
 }
 std::cout<<"Type-ahead and non-cyclic tab order checks passed\n";
}
