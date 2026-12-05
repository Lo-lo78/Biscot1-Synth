// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../Source/SidFxLatency.h"
#include <stdexcept>
#define CHECK(x) do { if(!(x)) throw std::runtime_error("FX latency check failed: " #x); } while(false)
#include <iostream>
#include <vector>
using namespace biscot;
int main(){
 for(int start:{0,1,123,8192})for(int duration:{1,7,256,257,20001})for(int latency:{0,1,127,256,1024,32768})for(int block:{1,17,256,512}){
  const int end=start+duration;std::vector<int> out;
  for(int p=0;p<end+latency;){const int n=std::min(block,end+latency-p);const auto cut=sidFxCrop(p,n,start,end,latency);CHECK(cut.offset>=0&&cut.count>=0&&cut.offset+cut.count<=n);for(int i=0;i<cut.count;++i)out.push_back(p+cut.offset+i-latency);p+=n;}
  CHECK(int(out.size())==duration);for(int i=0;i<duration;++i)CHECK(out[size_t(i)]==start+i);
 }
 std::cout<<"FX export latency compensation: exact first/last frame and frame count across 480 configurations\n";
}
