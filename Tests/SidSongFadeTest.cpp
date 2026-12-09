#include "../Source/SidCaptureRegions.h"
#include <iostream>
#include <cmath>
using namespace biscot;
int main(){
 int cases=0;
 for(int curve=0;curve<5;++curve)for(double start:{0.,1500.,100000.})for(double duration:{500.,5000.,10000.}){
  const double end=start+duration;
  SidSongFade fade{100,200,curve,curve};
  if(sidSongFadeGain(fade,start,start,end)!=0||sidSongFadeGain(fade,end,start,end)!=0)return 1;
  if(std::abs(sidSongFadeGain(fade,start+250,start,end)-1.f)>1e-6)return 2;
  float previous=0;
  for(int i=0;i<=100;++i){auto gain=sidSongFadeGain(fade,start+i,start,end);if(gain<previous||gain>1)return 3;previous=gain;}
  previous=1;
  for(int i=200;i>=0;--i){auto gain=sidSongFadeGain(fade,end-i,start,end);if(gain>previous||gain<0)return 4;previous=gain;}
  if(sidSongFadeGain({},start,start,end)!=1.f||sidSongFadeGain({},end,start,end)!=1.f)return 5;
  if(sidSongFadeGain(fade,start+250,start,-1)!=1.f)return 6;
  ++cases;
 }
 // Independent local fades on original source coordinates, including adjacent slices.
 std::vector<SidCaptureMarker> markers{{1.,2.,false,{},SidSliceContent::normal,{200,400,0,0}},{2.,3.,false,{},SidSliceContent::normal,{100,100,1,2}},{4.,5.,false,{}}};
 auto near=[](float a,float b){return std::abs(a-b)<1.e-6f;};
 if(!sidHasSliceFades(markers)||!near(sidSliceFadeGain(markers,.5),1)||!near(sidSliceFadeGain(markers,1.),0)||!near(sidSliceFadeGain(markers,1.1),.5)||!near(sidSliceFadeGain(markers,1.8),.5)||!near(sidSliceFadeGain(markers,2.),0)||!near(sidSliceFadeGain(markers,2.05),.25)||!near(sidSliceFadeGain(markers,3.),1)||!near(sidSliceFadeGain(markers,4.5),1))return 7;
 SidCaptureRegions live;live.restoreMarkers(markers,0,-1);live.editMode=1;
 if(!near(sidSliceFadeGain(live.regions,1.1),.5)||!live.clipboardRegion()||live.current()->fade.outMs!=400)return 8;
 SidSliceClipboard clip;if(!live.copySelected(clip)||clip.fade.inMs!=200)return 9;
 SidCaptureRegions dest;if(dest.paste(clip,10.)!=SidCaptureRegions::PasteResult::ok||!near(sidSliceFadeGain(dest.regions,10.1),.5))return 10;
 live.leaveSlice();if(live.clipboardRegion())return 11;
 // A split must not introduce a new fade at the artificial boundary.
 auto cropped=markers[0];cropped.start=1.1;cropped.end=1.8;cropped.fade=sidCropSliceFade(cropped.fade,.1,.2);
 std::vector<SidCaptureMarker> crop{cropped};
 for(double pos:{1.1,1.15,1.25,1.7,1.79})if(!near(sidSliceFadeGain(crop,pos),sidSliceFadeGain(markers,pos)))return 12;
 // Overlapping in/out fade ramps multiply, as do the local and global envelopes.
 std::vector<SidCaptureMarker> overlap{{0.,1.,false,{},SidSliceContent::normal,{1000,1000,0,0}}};
 if(!near(sidSliceFadeGain(overlap,.5),.25)||!near(sidSliceFadeGain(overlap,.5)*sidSongFadeGain({1000,0,0,0},500.,0.,1000.),.125))return 13;
 // Shift+A structural split: both automation and overlapping fades keep
 // the original sound; no source is moved and the right slice is selected.
 for(int curve=0;curve<sidSliceCurveCount;++curve){
  SidCaptureRegions split;
  SidCaptureMarker source{1.,3.,true,{},SidSliceContent::normal,{1600,1800,3,4}};
  sidPutSliceLane(source.lanes,{4,-80.f,90.f,curve});
  sidPutSliceLane(source.lanes,{2,0.f,1.f,0});
  split.restoreMarkers({source,{3.,4.,false,{}}},0,-1.);
  if(split.splitSelected(2.))return 14; // no explicit selection
  split.editMode=2;split.editPinned=true;split.loop=true;
  if(split.splitSelected(1.)||split.splitSelected(3.)||split.splitSelected(1.0001)||split.splitSelected(4.)||split.regions.size()!=2)return 15;
  split.draft=.5;if(split.splitSelected(2.))return 16;split.draft=-1.;
  split.sliceScrubCursor=1.723;
  if(!split.splitSelected(split.scrubPosition(2.9)))return 17;
  if(split.selected!=1||split.editMode!=1||!split.loop||!split.editPinned||split.scrubAnchor!=1.723||split.sliceScrubCursor!=1.723||split.regions.size()!=3)return 18;
  const auto& left=split.regions[0];const auto& right=split.regions[1];
  if(left.start!=1.||left.end!=1.723||right.start!=left.end||right.end!=3.||split.regions[2].start!=3.||left.saved||right.saved)return 19;
  for(int n=0;n<2000;++n){const double at=1.+n/1000.;const auto* region=sidAutomationAt(split.regions,at);if(!region)return 20;
   const double t=(at-region->start)/(region->end-region->start);
   for(const auto& lane:source.lanes){const auto* cropped=sidFindSliceLane(region->lanes,lane.parameter);if(!cropped||std::abs(sidSliceLaneValue(*cropped,t)-sidSliceLaneValue(lane,(at-1.)/2.))>1.e-4f)return 21;}
   if(!near(sidSliceFadeGain(split.regions,at),sidSongFadeGain(source.fade,at*1000.,1000.,3000.)))return 22;
  }
  if(!split.splitSelected(2.1)||split.regions.size()!=4||split.selected!=2)return 23;
 }
 {SidCaptureRegions s;s.restoreMarkers({{0.,1.,false,{},SidSliceContent::ripple}},0,-1.);s.editMode=1;
  if(!s.splitSelected(.5)||s.loop||sidRippleSeconds(s.regions,0.,1.)!=1.)return 24;}
 std::cout<<"Split: seven automation curves, discrete lane, overlapping fades, cursor, boundaries and ripple passed\n";
 std::cout<<"Slice fade scope, clipboard, source time, overlap and crop OK\n";
 std::cout<<cases<<" fade curve/timing cases passed\n";
}
