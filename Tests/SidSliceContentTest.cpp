// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../Source/SidCaptureRegions.h"
#include "../Source/SidPlayerControlMemo.h"
#include "../Source/ParameterCatalog.h"
#include "../Source/TrackerParameterCatalog.h"
#include <iostream>
#include <stdexcept>
using namespace biscot;
void check(bool v){if(!v)throw std::runtime_error("slice content regression");}
int main(){
 // New slice lanes are Square; explicit curves survive all endpoint edits.
 static_assert(sidSliceDefaultCurve==0);
 check(SidSliceLane{}.curve==0);
 for(size_t i=0;i<sidPlayerParameters.size();++i)if(sidSliceEligible(i)){
  const auto& d=sidPlayerParameters[i];std::vector<SidSliceLane> lanes;
  sidEditSliceLane(lanes,i,d.min,d.max,2,false);
  check(lanes.size()==1&&lanes[0].curve==0&&sidSliceLaneValue(lanes[0],.5)==d.min);
  if(!sidSliceDiscrete(i)){
   sidEditSliceLane(lanes,i,d.min,1,1,true);
   sidEditSliceLane(lanes,i,d.min,d.max,2,false);
   check(lanes[0].curve==1&&sidSliceLaneValue(lanes[0],.5)==d.min+(d.max-d.min)*.5f);
   sidPutSliceLane(lanes,{i,d.min,d.max,4});
   sidEditSliceLane(lanes,i,d.min,d.max,1,false);check(lanes[0].curve==4);
  }
 }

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
 // Settings clipboard: a new interval over native material, not a copied trace.
 SidCaptureRegions source;check(source.begin(0.)&&source.finish(2.));source.editMode=1;
 sidPutSliceLane(source.current()->lanes,{4,-100,100,4});sidPutSliceLane(source.current()->lanes,{sidMasterVolumeIndex,0,100,0});
 SidSliceClipboard settings;check(source.copySelected(settings)&&settings.duration==2.);
 // Copy a completed explicitly selected interval even when another Start
 // is pending, as can happen after restoring a portable session.
 SidCaptureRegions portable;portable.restoreMarkers({{2.,4.,false,source.current()->lanes}},0,8.);
 SidSliceClipboard savedClip;check(!portable.copySelected(savedClip)&&!portable.clipboardRegion());
 check(portable.navigate(0.,1)&&portable.editPinned&&portable.clipboardRegion());
 check(portable.copySelected(savedClip)&&savedClip.duration==2.&&savedClip.lanes.size()==2);
 check(portable.clipboardRegion()->start==2.&&portable.clipboardRegion()->end==4.&&portable.draft==8.);
 portable.leaveSlice();check(!portable.copySelected(savedClip)&&!portable.clipboardRegion()&&portable.draft==8.);
 // The marker dispatcher must resolve existing slices even in Global, at
 // a stopped/pending playhead, and with an unrelated unfinished Start.
 SidCaptureRegions bounds;bounds.restoreMarkers({{2.,4.,false,source.current()->lanes},{6.,8.,false,{}}},0,-1.);
 bounds.leaveSlice();check(bounds.markerBoundaryTarget(3.,false)==0&&bounds.markerBoundaryTarget(3.,true)==0);
 check(bounds.markerBoundaryTarget(5.,false)==-1&&bounds.markerBoundaryTarget(5.,true)==-1);
 check(bounds.markerBoundaryTarget(4.,false)==-1&&bounds.markerBoundaryTarget(4.,true)==0);
 check(bounds.navigate(0.,1)&&bounds.markerBoundaryTarget(6.5,false)==0&&bounds.markerBoundaryTarget(6.5,true)==0);
 check(bounds.editRange(0,2.,4.,1.,5.));check(bounds.regions[0].lanes.size()==2&&bounds.regions[0].lanes[0].curve==4);
 check(bounds.editRange(0,1.,5.,2.5,4.5));check(bounds.current()->start==2.5&&bounds.current()->end==4.5);
 check(!bounds.editRange(0,2.5,4.5,2.5,6.1)&&bounds.current()->end==4.5);
 check(bounds.begin(9.)&&bounds.navigate(5.,1));check(bounds.selected==1);
 check(bounds.markerBoundaryTarget(6.5,false)==1&&bounds.markerBoundaryTarget(6.5,true)==1);
 check(bounds.editRange(1,6.,8.,5.5,8.5)&&bounds.draft==9.);
 check(!bounds.editRange(1,5.5,8.5,4.,9.5)&&bounds.draft==9.);
 check(bounds.editRange(1,5.5,8.5,5.5,9.5)&&bounds.draft<0);
 // The older adjacent-creation workflow is still exact, even for legacy
 // boundaries that do not align with the millisecond grid.
 SidCaptureRegions pending;pending.restoreMarkers({{3.0004,4.,false,{}}},0,-1.);
 check(pending.begin(1.)&&pending.navigate(1.,1));
 check(pending.markerBoundaryTarget(3.0004,true)==-2&&pending.markerBoundaryTarget(3.0004,false)==0);
 check(pending.finish(pending.adjacentEnd(3.0004))&&pending.regions[0].end==pending.regions[1].start);
 check(pending.editRange(1,3.0004,4.,3.,4.5)&&pending.regions[1].start==3.0004);
 SidCaptureRegions dest;check(dest.paste(settings,10.)==SidCaptureRegions::PasteResult::ok);
 check(dest.current()->start==10.&&dest.current()->end==12.&&!dest.current()->trace&&dest.current()->lanes.size()==2);
 check(dest.paste(settings,11.)==SidCaptureRegions::PasteResult::overlap&&dest.regions.size()==1);
 // An unfinished Start in the target song must not block a settings paste.
 SidCaptureRegions unfinished;check(unfinished.begin(1.)&&unfinished.finish(2.)&&unfinished.begin(10.));
 check(unfinished.paste(settings,1.5)==SidCaptureRegions::PasteResult::overlap&&unfinished.draft==10.&&unfinished.regions.size()==1);
 check(unfinished.paste(settings,10.)==SidCaptureRegions::PasteResult::ok&&unfinished.draft<0&&unfinished.current()->start==10.&&unfinished.current()->end==12.);
 // Sample rounding at a non-millisecond exclusive End must not create
 // an artificial overlap with the previous interval or a micro-gap.
 for(double rate:{44100.,48000.,96000.}){
  const double boundary=3.1234;
  SidCaptureRegions adjacent;adjacent.restoreMarkers({{1.,boundary,false,{}}},0,-1.);
  const double frame=std::round(boundary*rate)/rate;
  check(adjacent.settingsPasteStart(frame,rate)==boundary);
  check(adjacent.settingsPasteStart(28.125,rate)==28.125);
  check(adjacent.paste(settings,adjacent.settingsPasteStart(frame,rate))==SidCaptureRegions::PasteResult::ok);
  check(adjacent.current()->start==boundary&&adjacent.current()->end==boundary+settings.duration);
  SidCaptureRegions mixed;mixed.restoreMarkers({{0.,boundary,false,{}},{boundary,8.,false,{}}},0,-1.);
  check(mixed.pasteMixSettings(settings,mixed.settingsPasteStart(frame,rate))==SidCaptureRegions::PasteResult::ok);
  check(mixed.current()->start==boundary&&mixed.regions.back().end==8.);
  check(mixed.pasteMixSettings(settings,8.)==SidCaptureRegions::PasteResult::noMixSlice);
  check(mixed.pasteMixSettings(settings,0.0005)==SidCaptureRegions::PasteResult::shortRemainder);
 }
 // TEST32.05: marker navigation never turns on a listening loop by itself.
 SidCaptureRegions listen;listen.restoreMarkers({{1.,2.,false,source.current()->lanes},{3.,4.,false,{}},{5.,6.,false,{}}},-1,-1.);
 check(listen.navigate(0.,1)&&listen.selected==0&&!listen.loop&&listen.editPinned);
 check(listen.navigate(0.,1)&&listen.selected==1&&!listen.loop);
 listen.loop=true;check(listen.navigate(0.,1)&&listen.selected==2&&listen.loop);
 check(listen.navigate(0.,-1)&&listen.selected==1&&listen.loop);
 listen.loop=false;check(listen.navigate(0.,-1)&&listen.selected==0&&!listen.loop);
 check(!listen.navigate(0.,-1)&&listen.selected==0);check(listen.regions[0].lanes.size()==source.current()->lanes.size());
 listen.leaveSlice();check(!listen.loop&&listen.editMode<0);
 // TEST32.06: contiguous selection and merge retain only the left-hand
 // automation, no matter which direction the user selects.
 for(int direction:{-1,1}){
  SidCaptureRegions m;
  m.restoreMarkers({{0.,1.,true,{{4,-100,100,4}}},{1.,2.,true,{{4,0,0,0}}},{2.,3.,true,{{sidMasterVolumeIndex,0,0,0}}},{4.,5.,true,{}}},direction>0?0:2,-1.);
  m.editMode=1;m.editPinned=true;m.loop=false;
  check(m.extendMergeSelection(direction));check(m.extendMergeSelection(direction));
  check(m.mergeRange()==std::make_pair(0,2));
  if(direction>0)check(!m.extendMergeSelection(1));else check(!m.extendMergeSelection(-1));
  check(m.mergeSelected()&&m.regions.size()==2&&m.selected==0);
  check(m.current()->start==0.&&m.current()->end==3.&&!m.current()->saved&&!m.loop);
  check(m.current()->lanes.size()==1&&m.current()->lanes[0].start==-100&&m.current()->lanes[0].end==100&&m.current()->lanes[0].curve==4);
  check(!m.mergeSelected()&&!m.extendMergeSelection(1));
 }
 SidCaptureRegions mergeGuard;mergeGuard.restoreMarkers({{0.,1.,false,{}},{1.,2.,false,{},SidSliceContent::ripple},{2.,3.,false,{}}},0,-1.);
 mergeGuard.editMode=1;check(mergeGuard.extendMergeSelection(1));check(!mergeGuard.mergeSelected()&&mergeGuard.regions.size()==3);
 check(mergeGuard.extendMergeSelection(-1));check(mergeGuard.mergeRange()==std::make_pair(0,0));check(!mergeGuard.mergeSelected());
 check(mergeGuard.extendMergeSelection(1));check(mergeGuard.navigate(0.,1));check(!mergeGuard.mergeSelected());
 // The synth, tracker and each player chip share the extended gain range.
 for(const auto& d:catalog)if(d.index==6||d.index==7)check(d.low==-36.f&&d.high==36.f&&d.initial==0.f);
 for(const auto& d:trackerCatalog)if(d.id==1006||d.id==1007)check(d.min==-36.&&d.max==36.&&d.initial==0.);
 for(unsigned chip=0;chip<sidMaxChips;++chip)for(auto base:{sidFilterInputGainIndex,sidFilterOutputGainIndex}){
  const auto i=sidChipParameter(base,chip);const auto& d=sidPlayerParameters[i];check(d.min==-36.f&&d.max==36.f&&d.initial==0.f);
  std::vector<SidSliceLane> gains;sidPutSliceLane(gains,{i,-36.f,36.f,1});check(sidValidSliceLane(gains.front()));check(sidSliceLaneValue(gains.front(),.5)==0.f);
 }
 SidExactMemo<double,1> gainMemo;for(double db:{-48.,-36.,-30.,-24.,0.,24.,30.,36.,48.})check(sidPlayerFilterGain(gainMemo,db)==std::pow(10.,std::clamp(db,-36.,36.)/20.));
 // Repeated navigation while the audio cursor is still at zero or stale.
 SidCaptureRegions nav;check(nav.begin(0.)&&nav.finish(1.)&&nav.begin(1.)&&nav.finish(2.)&&nav.begin(4.)&&nav.finish(5.));
 nav.leaveSlice();check(nav.navigate(0.,1)&&nav.selected==0);check(nav.navigate(0.,1,true)&&nav.selected==1);check(nav.navigate(0.,1)&&nav.selected==2);check(!nav.navigate(0.,1));
 check(nav.navigate(0.,-1)&&nav.selected==1);check(nav.navigate(0.,-1)&&nav.selected==0);check(!nav.navigate(0.,-1));
 nav.leaveSlice();check(nav.navigate(3.,1)&&nav.selected==2);nav.leaveSlice();check(nav.navigate(3.,-1)&&nav.selected==1);
 // Large restored playlist: many densely automated slices and adjacent
 // boundaries, independent of host sample rate and the current playhead.
 std::vector<SidCaptureMarker> playlistMarkers;
 for(int i=0;i<30;++i){SidCaptureMarker marker{double(i)*2.,double(i)*2.+(i%2?2.:.25),false,{}};
  for(size_t k=0;k<sidPlayerParameters.size();++k)if(sidSliceEligible(k))sidPutSliceLane(marker.lanes,{k,sidPlayerParameters[k].initial,sidPlayerParameters[k].initial,0});
  playlistMarkers.push_back(std::move(marker));}
 for(double rate:{44100.,48000.,96000.}){
  SidCaptureRegions loaded;loaded.restoreMarkers(playlistMarkers,28,-1.);loaded.restoreRecall({-1,0,false});loaded.leaveSlice();
  check(loaded.regions.size()==30);
  for(size_t i=0;i<playlistMarkers.size();++i){check(loaded.regions[i].start==playlistMarkers[i].start&&loaded.regions[i].end==playlistMarkers[i].end&&loaded.regions[i].lanes.size()==playlistMarkers[i].lanes.size());}
  for(int i=0;i<30;++i)check(loaded.navigate(0./rate,1)&&loaded.selected==i);
  check(!loaded.navigate(0.,1));
  for(int i=28;i>=0;--i)check(loaded.navigate(0.,-1)&&loaded.selected==i);
  check(!loaded.navigate(0.,-1));
 }
 // A Mix edit preserves the original timeline length and both outside ramps.
 SidCaptureRegions mix;mix.restoreMarkers({{0.,8.,false,{{4,-100,100,4}}},{8.,10.,false,{{4,30,30,0}}}},0,-1);
 const auto prior=mix.regions[0].lanes[0];check(mix.pasteMixSettings(settings,3.)==SidCaptureRegions::PasteResult::ok);
 check(mix.regions.size()==4&&mix.selected==1&&mix.current()->start==3.&&mix.current()->end==5.&&mix.regions.back().end==10.);
 check(mix.regions[0].end==3.&&mix.regions[2].start==5.&&mix.regions[2].end==8.&&mix.regions[3].start==8.);
 check(std::abs(sidSliceLaneValue(mix.regions[0].lanes[0],.5)-sidSliceLaneValue(prior,1.5/8.))<1.e-4);
 check(std::abs(sidSliceLaneValue(mix.regions[2].lanes[0],.5)-sidSliceLaneValue(prior,6.5/8.))<1.e-4);
 check(mix.pasteMixSettings(settings,7.)==SidCaptureRegions::PasteResult::overlap&&mix.regions.size()==4);
 check(mix.pasteMixSettings(settings,3.)==SidCaptureRegions::PasteResult::ok&&mix.regions.size()==4);
 mix.selectMixPosition(8.);check(!mix.loop&&!mix.editPinned);check(mix.navigate(8.,-1,true)&&mix.selected==2);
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
