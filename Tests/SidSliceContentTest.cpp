// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../Source/SidCaptureRegions.h"
#include <iostream>
#include <stdexcept>
using namespace biscot;
void check(bool v){if(!v)throw std::runtime_error("slice content regression");}
int main(){
 SidCaptureRegions r;
 check(r.begin(1)&&r.finish(2)&&r.begin(3)&&r.finish(4)&&r.begin(5)&&r.finish(6));
 check(r.setContent(0,1,2,SidSliceContent::silence));check(r.editMode==1&&r.loop&&r.editPinned);check(r.current()->content==SidSliceContent::normal);const auto* mute=sidFindSliceLane(r.current()->lanes,sidMasterVolumeIndex);check(mute&&mute->start==0&&mute->end==0);r.leaveSlice();check(r.selected==0&&!r.loop&&r.editMode<0);check(r.setContent(1,3,4,SidSliceContent::ripple));
 check(!r.setContent(1,3,5,SidSliceContent::ripple));check(!r.editRange(0,1,2,7,8));check(!r.editRange(0,1,2,1,3.1));
 check(r.editRange(0,1,2,1.1,2.1));check(r.regions[0].content==SidSliceContent::normal);check(sidFindSliceLane(r.regions[0].lanes,sidMasterVolumeIndex)!=nullptr);check(r.containing(1.05)==-1);
 std::vector<SidCaptureMarker> saved;for(auto& x:r.regions)saved.push_back({x.start,x.end,x.saved,x.lanes,x.content});
 SidCaptureRegions copy;copy.restoreMarkers(saved,1,-1);check(copy.regions.size()==3&&copy.regions[1].content==SidSliceContent::ripple);
 check(copy.erase(1,3,4));check(sidRippleSeconds(copy.regions,0,9)==0);check(copy.begin(7));check(copy.editRange(-2,7,8,7.1,8.1));
 // Legacy silent regions are restored as ordinary editable volume lanes.
 SidCaptureRegions legacy;legacy.restoreMarkers({{1.,2.,false,{},SidSliceContent::silence}},0,-1);
 check(legacy.current()->content==SidSliceContent::normal);check(sidFindSliceLane(legacy.current()->lanes,sidMasterVolumeIndex)->end==0.f);
 check(legacy.editRange(0,1.,2.,1.,2.5));sidEditSliceLane(legacy.current()->lanes,sidMasterVolumeIndex,100,100,2,false);
 check(sidFindSliceLane(legacy.current()->lanes,sidMasterVolumeIndex)->end==100.f);
 int cases=0;
 for(double fps:{100.,44100.,48000.,96000.,192000.,44100./1.5}){
  const auto end=sidContentFrame(7.,fps);auto cuts=sidContentFrameRanges(r.regions,fps,end);
  check(cuts.size()==1);check(sidRippleFrames(cuts,0,end)==cuts[0].end-cuts[0].start);check(sidRippleFrames(cuts,cuts[0].start+1,cuts[0].end-1)==cuts[0].end-cuts[0].start-2);
  int64_t pos=0,kept=0;while(pos<end){int n=int(std::min<int64_t>(127,end-pos));auto mode=sidContentBlock(cuts,pos,n);check(n>0);if(mode!=SidSliceContent::ripple)kept+=n;pos+=n;}check(kept==end-sidRippleFrames(cuts,0,end));++cases;
 }
 for(int latency:{0,1,7,64,127,256})for(int block:{1,3,16,63,128}){
  SidContentGate g;g.prepare(latency);int pos=0;while(pos<1024){const bool muted=pos>=200&&pos<400;int n=std::min(block,1024-pos);if(pos<200)n=std::min(n,200-pos);else if(pos<400)n=std::min(n,400-pos);std::vector<float> l(n,1),rr(n,2);check(g.apply(l.data(),rr.data(),n,latency,muted));for(int i=0;i<n;++i){const int src=pos+i-latency;const bool zero=src>=200&&src<400;check(l[i]==(zero?0.f:1.f)&&rr[i]==(zero?0.f:2.f));}pos+=n;}g.reset();float l=1,rr=1;check(g.apply(&l,&rr,1,latency,false)&&l==1);++cases;
 }
 std::cout<<"OK: "<<cases<<" slice content timing and latency configurations, marker restoration and range editing\n";
}
