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
 std::cout<<"Slice fade scope, clipboard, source time, overlap and crop OK\n";
 std::cout<<cases<<" fade curve/timing cases passed\n";
}
