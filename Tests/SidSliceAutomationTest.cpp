// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../Source/SidCaptureRegions.h"
#include "../Source/SidLoopPreparation.h"
#include <fstream>
#include <iostream>
using namespace biscot;
int main(int argc,char** argv)try{
 if(argc!=2)return 1;
 // Independent endpoint creation and edits, including discrete controls.
 for(size_t i=0;i<sidPlayerParameters.size();++i)if(sidSliceEligible(i)){
  const auto& d=sidPlayerParameters[i];std::vector<SidSliceLane> lanes;
  sidEditSliceLane(lanes,i,d.min,d.max,1,false);
  if(lanes.size()!=1||lanes[0].start!=d.max||lanes[0].end!=d.min||lanes[0].curve!=sidSliceDefaultCurve)return 90;
  sidEditSliceLane(lanes,i,d.min,d.min,1,false);
  if(lanes[0].start!=d.min||lanes[0].end!=d.min)return 91;
  sidEditSliceLane(lanes,i,d.min,d.max,2,false);
  if(lanes[0].start!=d.min||lanes[0].end!=d.max||lanes[0].curve!=0||sidSliceLaneValue(lanes[0],.5)!=d.min)return 92;
  if(!sidSliceDiscrete(i)){
   sidEditSliceLane(lanes,i,d.min,1,1,true);
   sidEditSliceLane(lanes,i,d.min,d.max,2,false);
   if(lanes[0].curve!=1||sidSliceLaneValue(lanes[0],.5)!=(d.min+(d.max-d.min)*.5f))return 93;
  }
 }
 // No local curve or endpoint writes in Global, even with remembered slice.
 for(int mode:{-1,0,1,2}){
  if(sidSliceCurveRowsVisible(0)||sidSliceCanEdit(0,mode,true)||!sidSliceCurveRowsVisible(1)||sidSliceCanEdit(1,mode,true)!=(mode>0)||sidSliceCanEdit(1,mode,false)!=(mode>0))return 43;
 }
 // Every audio page has an adjacent curve row for each eligible parameter.
 for(unsigned chip=0;chip<3;++chip)for(int page=2;page<=8;++page){std::vector<size_t> base;for(size_t i=0;i<sidPlayerParameters.size();++i)if(sidPlayerParameters[i].page==page&&sidChipParameter(i,chip)==i&&sidSliceEligible(i))base.push_back(i);const auto rows=sidSliceGridRows(base,sidPlayerParameters.size()+1);if(base.empty()||rows.size()!=base.size()*2)return 34;for(size_t i=0;i<base.size();++i)if(rows[2*i]!=base[i]||rows[2*i+1]!=sidPlayerParameters.size()+1+base[i])return 35;}
 for(unsigned chip=0;chip<3;++chip)for(size_t i:{size_t(33),size_t(34),size_t(35),size_t(36),size_t(37),size_t(38),size_t(47),size_t(48),size_t(49),sidFilterEngineIndex,sidFilterInputGainIndex,sidFilterOutputGainIndex})if(!sidSliceEligible(sidChipParameter(i,chip)))return 36;
 // Exercise actual Digi and Filter parameter IDs, including every physical chip.
 for(unsigned chip=0;chip<3;++chip){
  std::vector<SidCaptureMarker> regions{{1.,2.,false,{}}};
  const auto digi=sidChipParameter(28,chip),pan=sidChipParameter(31,chip),cut=sidChipParameter(33,chip),res=sidChipParameter(34,chip),bypass=sidChipParameter(38,chip);
  sidPutSliceLane(regions[0].lanes,{digi,0,200,1});sidPutSliceLane(regions[0].lanes,{pan,-100,100,1});sidPutSliceLane(regions[0].lanes,{cut,-80,80,1});sidPutSliceLane(regions[0].lanes,{res,0,100,2});sidPutSliceLane(regions[0].lanes,{bypass,0,1,1});
  SidMixSnapshot global{};for(size_t i=0;i<global.size();++i)global[i]=sidPlayerParameters[i].initial;
  auto mix=global;sidApplySlice(regions,1.25,mix);if(mix[digi]!=50||mix[pan]!=-50||mix[cut]!=-40||mix[res]!=6.25f||mix[bypass]!=0)return 44;
  mix=global;sidApplySlice(regions,1.75,mix);if(mix[digi]!=150||mix[pan]!=50||mix[cut]!=40||mix[res]!=56.25f||mix[bypass]!=0)return 45;
  mix=global;sidApplySlice(regions,2.,mix);if(mix!=global)return 46;
 }
 for(double speed:{.25,1.,1.5,2.})for(double rate:{44100.,48000.,96000.}){const double start=2.127*rate,end=3.349*rate;double p=start;int total=0;while(!sidLoopAtEnd(p,end,speed)){int n=sidLoopBlock(p,end,speed,1+total%257);if(n<=0)return 37;total+=n;p+=n*speed;}if(total!=int(std::ceil((end-start)/speed-1.e-7))||sidLoopBlock(p,end,speed,256)!=0)return 38;}
 // Slice scrub: 200 ms moves on the source timeline, bounded by the last
 // frame strictly before End. Outside the slice the panel selects a directional entry.
 static_assert(sidSliceScrubStepMs==200);
 static_assert(!sidValidSliceScrubStep(99)&&sidValidSliceScrubStep(100)&&sidValidSliceScrubStep(200)&&sidValidSliceScrubStep(5000)&&!sidValidSliceScrubStep(5001));
 for(double rate:{44100.,48000.,96000.})for(int ms:{100,200,1250,5000}){
  const auto first=std::int64_t(rate),last=std::int64_t(13*rate)-1;const auto step=std::llround(rate*ms/1000.);
  if(sidSliceScrubFrame(1.,13.,first,ms,rate)!=first+step||sidSliceScrubFrame(1.,13.,first+step,-ms,rate)!=first||sidSliceScrubFrame(1.,13.,last,ms,rate)!=last||sidSliceScrubFrame(1.,13.,first,-ms,rate)!=first)return 204;
  if(ms>=200&&sidSliceScrubFrame(1.,1.15,first,ms,rate)!=std::int64_t(std::ceil(1.15*rate-1.e-7))-1)return 205;
 }
 for(double rate:{44100.,48000.,96000.}){
  const double start=1.127,end=1.349;
  const auto first=std::int64_t(std::ceil(start*rate-1.e-7)),last=std::int64_t(std::ceil(end*rate-1.e-7))-1;
  if(sidSliceRetainedFrame(start,end,end,rate)!=last||sidSliceRetainedFrame(start,end,start-.5,rate)!=first||sidSliceRetainedFrame(start,end,start+.1,rate)!=std::llround((start+.1)*rate))return 69;
  const auto step=std::int64_t(std::llround(rate*sidSliceScrubStepMs/1000.));
  const auto seek=[&](std::int64_t frame,int dir){return sidSliceScrubFrame(start,end,frame,dir*sidSliceScrubStepMs,rate);};
  if(seek(first,1)!=first+step||seek(first,-1)!=first||seek(last,1)!=last||seek(last,-1)!=last-step)return 60;
  if(seek(first-1,1)!=-1||seek(last+1,-1)!=-1||seek(first+step,-1)!=first)return 61;
  auto cursor=first;for(int n=0;n<10;++n)cursor=seek(cursor,1);if(cursor!=last)return 62;
  for(int n=0;n<10;++n)cursor=seek(cursor,-1);if(cursor!=first)return 63;
 }
 // The logical End stays exact; the audible entry includes 120 ms of tail.
 for(double rate:{44100.,48000.,96000.}){
  const auto first=std::int64_t(rate),last=std::int64_t(2*rate)-1;
  const auto audition=sidSliceAuditionFrame(first,last,last,-1,rate);
  if(last-audition!=std::llround(rate*.12)||sidSliceAuditionFrame(first,last,first,1,rate)!=first||sidSliceAuditionFrame(first,last,last-100,-1,rate)!=last-100)return 201;
  if(sidSliceAuditionFrame(last-10,last,last,-1,rate)!=last-10)return 202;
  if(sidLoopBlock(double(audition),double(last+1),1.,int(rate))<int(rate*.12))return 203;
 }
 // Directional entry across gaps, skipped ripple cuts and a stable cursor
 // even if the audible loop wraps between successive key presses.
 SidCaptureRegions scrub;
 if(!scrub.begin(1.)||!scrub.finish(2.)||!scrub.begin(3.)||!scrub.finish(4.)||!scrub.begin(5.)||!scrub.finish(6.))return 64;
 if(scrub.scrubEntry(2.5,-1)!=0||scrub.scrubEntry(2.5,1)!=1||scrub.scrubEntry(0.,-1)!=-1||scrub.scrubEntry(7.,1)!=-1||scrub.scrubEntry(2.,-1)!=0)return 65;
 scrub.regions[1].content=SidSliceContent::ripple;
 if(scrub.scrubEntry(2.5,1)!=2||scrub.scrubEntry(4.5,-1)!=0||scrub.scrubEntry(3.5,1)!=2||scrub.scrubEntry(3.5,-1)!=0)return 66;
 scrub.selected=0;scrub.loop=true;scrub.sliceScrubCursor=1.999;
 if(scrub.scrubPosition(1.05)!=1.999||scrub.scrubPosition(1.5)!=1.999)return 67;
 scrub.seek(2.5);if(scrub.sliceScrubCursor>=0||scrub.loop||scrub.scrubPosition(2.5)!=2.5)return 68;
 // Per-song recall is independent of the marker list and old selected index.
 std::vector<SidCaptureMarker> recalledMarkers{{1.,2.,false,{}},{3.,4.,false,{}}};
 SidCaptureRegions firstSong,secondSong;
 firstSong.restoreMarkers(recalledMarkers,1,-1.);firstSong.editMode=2;firstSong.loop=true;
 auto savedRecall=firstSong.recall();secondSong.restoreMarkers(recalledMarkers,0,-1.);
 secondSong.restoreRecall({});if(secondSong.recall().mode!=0||secondSong.loop)return 80;
 secondSong.restoreRecall(savedRecall);if(secondSong.selected!=1||secondSong.editMode!=2||!secondSong.loop||!secondSong.editPinned)return 81;
 secondSong.editMode=-1;if(secondSong.recall().selection!=-1)return 82;
 secondSong.restoreRecall({99,1,true});if(secondSong.loop||secondSong.editMode!=0)return 83;
 secondSong.regions[1].content=SidSliceContent::ripple;secondSong.restoreRecall(savedRecall);if(secondSong.loop||secondSong.selected!=1)return 84;
 // Single-key boundary edits retain the selected slice, its automation and
 // content mode, even when playback has wrapped away from the scrub cursor.
 SidCaptureRegions edit;
 if(!edit.begin(1.)||!edit.finish(2.)||!edit.begin(3.)||!edit.finish(4.))return 70;
 edit.selected=0;edit.loop=true;edit.sliceScrubCursor=1.6;
 sidPutSliceLane(edit.regions[0].lanes,{4,-100,100,4});edit.regions[0].content=SidSliceContent::silence;
 if(edit.boundaryRegion(edit.scrubPosition(3.2))!=0||edit.boundaryRegion(3.2)!=0)return 71;
 if(!edit.changeBoundary(false,1.6)||!edit.changeBoundary(true,2.4)||edit.regions.size()!=2||edit.regions[0].start!=1.6||edit.regions[0].end!=2.4||edit.regions[0].lanes.size()!=1||edit.regions[0].lanes[0].curve!=4||edit.regions[0].content!=SidSliceContent::silence)return 72;
 if(edit.changeBoundary(true,3.1)||edit.changeBoundary(false,2.4)||edit.regions[0].start!=1.6||edit.regions[0].end!=2.4)return 73;
 edit.loop=false;edit.editPinned=true;edit.editMode=2;if(edit.boundaryRegion(2.8)!=0)return 74;
 edit.seek(2.8);if(edit.boundaryRegion(2.8)!=-1||edit.boundaryRegion(3.2)!=1)return 75;
 if(!edit.begin(2.8)||edit.boundaryRegion(3.2)!=-1)return 76;
 edit.draft=-1;edit.selected=0;if(edit.jumpEnd()!=2.4||edit.boundaryRegion(2.4)!=-1)return 77;
 // TEST31.45: explicit selection is independent of the stopped/pending playhead.
 {SidCaptureRegions n;if(!n.begin(0.)||!n.finish(1.)||!n.begin(1.)||!n.finish(2.)||!n.begin(4.)||!n.finish(5.))return 151;
  n.selected=0;n.editMode=1;n.editPinned=true;n.loop=false;
  if(!n.moveFromPlayhead(0.,1)||n.selected!=1)return 152;
  if(!n.moveFromPlayhead(0.,1)||n.selected!=2||n.moveFromPlayhead(0.,1))return 153;
  n.editMode=2;if(!n.moveFromPlayhead(0.,-1)||n.selected!=1||!n.moveFromPlayhead(0.,-1)||n.selected!=0||n.moveFromPlayhead(0.,-1))return 154;
  n.loop=true;if(!n.moveFromPlayhead(0.,1)||n.selected!=1)return 155;
  n.leaveSlice();if(!n.moveFromPlayhead(0.,1)||n.selected!=0)return 156;
  n.editMode=1;if(n.jumpEnd()!=1.||!n.moveFromPlayhead(1.,1,true)||n.selected!=1)return 157;
 }
 // A single selected region must be reachable relative to the real playhead.
 SidCaptureRegions single;if(!single.begin(2.)||!single.finish(3.))return 23;
 single.loop=false;if(!single.moveFromPlayhead(0.,1)||single.selected!=0||!single.moveFromPlayhead(4.,-1)||single.moveFromPlayhead(4.,1)||single.moveFromPlayhead(0.,-1))return 24;
 if(single.moveFromPlayhead(2.5,1)||single.moveFromPlayhead(2.5,-1)||!single.moveFromPlayhead(2.,1))return 25;
 sidPutSliceLane(single.regions[0].lanes,{4,-100,100,4});
 single.editMode=1;single.editPinned=true; // explicit clipboard selection
 SidSliceClipboard clip;if(!single.copySelected(clip)||clip.duration!=1.||clip.lanes.size()!=1)return 26;
 if(single.paste(clip,2.5)!=SidCaptureRegions::PasteResult::overlap||single.regions.size()!=1||single.paste(clip,1.5)!=SidCaptureRegions::PasteResult::overlap)return 27;
 if(single.paste(clip,3.)!=SidCaptureRegions::PasteResult::ok||single.regions.size()!=2||single.regions[1].start!=3.||single.regions[1].end!=4.||single.regions[1].lanes[0].curve!=4||single.regions[1].lanes[0].start!=-100||single.regions[1].lanes[0].end!=100||single.regions[1].trace)return 28;
 single.selected=0;if(!single.erase(0,2.,3.)||single.regions.size()!=1||single.paste(clip,2.)!=SidCaptureRegions::PasteResult::ok)return 29;
 single.selected=0;if(single.jumpEnd()!=3.||!single.moveFromPlayhead(3.,1,true)||single.selected!=1)return 30;
 SidCaptureRegions other;if(other.paste(clip,10.)!=SidCaptureRegions::PasteResult::ok||other.regions[0].end!=11.||other.regions[0].lanes[0].curve!=4)return 31;
 if(other.paste(clip,3600.)!=SidCaptureRegions::PasteResult::invalid||other.regions.size()!=1)return 32;
 SidSliceClipboard empty;if(other.paste(empty,0.)!=SidCaptureRegions::PasteResult::empty)return 33;
 // End is exclusive, with no artificial millisecond or audio-frame gap.
 SidCaptureRegions adjacent;if(!adjacent.begin(.125)||!adjacent.finish(.251))return 16;
 sidPutSliceLane(adjacent.regions[0].lanes,{4,-100,100,1});
 const double boundary=adjacent.jumpEnd();if(boundary!=.251||adjacent.loop||adjacent.editMode||adjacent.containing(boundary)>=0||adjacent.endCursor!=boundary)return 17;
 if(!adjacent.begin(adjacent.adjacentStart(boundary,boundary))||!adjacent.finish(.5)||adjacent.regions[1].start!=adjacent.regions[0].end||adjacent.containing(boundary)!=1||adjacent.regions[0].lanes.size()!=1)return 18;
 {SidCaptureRegions a;if(!a.begin(1.)||!a.finish(2.)||!a.begin(3.)||!a.finish(4.))return 85;
 a.loop=false;a.editPinned=false;if(a.boundaryRegion(3.,true)!=0||a.boundaryRegion(3.,false)!=1)return 86;
 a.selected=a.boundaryRegion(3.,true);if(!a.changeBoundary(true,3.)||a.regions[0].end!=a.regions[1].start)return 87;
 if(a.changeBoundary(true,3.01))return 88;
 SidCaptureRegions b;if(!b.begin(3.)||!b.finish(4.)||!b.begin(1.)||!b.finish(b.adjacentEnd(3.)))return 89;
 if(b.regions[0].end!=b.regions[1].start)return 90;}
 // TEST31.40: pending Start must survive navigation to an existing slice.
 // Ctrl+Q in a gap, Ctrl+Alt+Right, then Ctrl+W at the destination Start.
 for(double nextStart:{3.,3.0004}){
  SidCaptureRegions pending;
  if(!pending.begin(nextStart)||!pending.finish(4.))return 91;
  sidPutSliceLane(pending.regions[0].lanes,{4,-100,100,4});
  if(!pending.begin(1.)||!pending.moveFromPlayhead(1.,1)||pending.draft!=1.)return 92;
  pending.loop=true;
  const double end=pending.scrubPosition(3.8); // audible loop already advanced
  if(end!=nextStart||pending.boundaryRegion(end,true)!=-1)return 93;
  if(pending.finish(3.9)||pending.draft!=1.||pending.regions.size()!=1)return 94;
  if(!pending.finish(pending.adjacentEnd(end))||pending.draft>=0||pending.selected!=0||pending.regions.size()!=2)return 95;
  if(pending.regions[0].start!=1.||pending.regions[0].end!=nextStart||pending.regions[1].start!=nextStart||pending.regions[1].end!=4.||pending.regions[1].lanes.size()!=1||pending.regions[1].lanes[0].curve!=4)return 96;
 }
 {SidCaptureRegions pending;
  if(!pending.begin(1.)||!pending.finish(2.)||!pending.begin(4.)||!pending.finish(5.)||!pending.begin(3.))return 97;
  if(!pending.moveNearest(3.,1)||pending.draft!=3.||pending.scrubPosition(4.7)!=4.)return 98;
  pending.loop=true;if(!pending.move(-1)||pending.draft!=3.||!pending.move(1)||pending.draft!=3.)return 99;
  if(!pending.moveFromPlayhead(4.,1,true)||pending.draft!=3.||pending.scrubPosition(4.9)!=4.)return 100;
  if(!pending.finish(4.)||pending.regions[1].end!=pending.regions[2].start)return 101;
 }
 // Deleting a region leaves its neighbours and their automation untouched.
 adjacent.scrubAnchor=.251;adjacent.selected=0;
 if(adjacent.erase(0,.1,.251)||!adjacent.erase(0,.125,.251)||adjacent.regions.size()!=1||adjacent.regions[0].start!=.251||adjacent.loop||adjacent.editMode!=-1||adjacent.scrubAnchor!=.251)return 21;
 adjacent.clear();if(adjacent.scrubAnchor>=0||adjacent.current())return 22;
 SidCaptureRegions legacy;if(!legacy.begin(.1)||!legacy.finish(.2504))return 19;
 const auto exact=legacy.jumpEnd();if(!legacy.begin(legacy.adjacentStart(exact,exact))||!legacy.finish(.7)||legacy.regions[1].start!=exact)return 20;
 SidCaptureRegions markers;if(!markers.begin(.25)||!markers.finish(.75)||!markers.begin(1.)||!markers.finish(1.25))return 2;
 auto& a=markers.regions[0];auto& b=markers.regions[1];
 const size_t pan=4,mute=2,master=45,op2=sidChipParameter(13,1);
 sidPutSliceLane(a.lanes,{pan,-100,100,1});sidPutSliceLane(a.lanes,{master,0,100,0});sidPutSliceLane(a.lanes,{mute,0,1,1});sidPutSliceLane(a.lanes,{op2,-50,50,4});sidPutSliceLane(b.lanes,{pan,20,20,1});
 SidMixSnapshot base{};for(size_t i=0;i<base.size();++i)base[i]=sidPlayerParameters[i].initial;base[pan]=5;base[master]=80;base[op2]=15;
 const auto at=[&](double t){auto mix=base;sidApplySlice(markers.regions,t,mix);return mix;};
 if(at(.249)!=base||at(.75)!=base||at(.99)!=base||at(1.25)!=base)return 3;
 if(at(.25)[pan]!=-100||at(.375)[pan]!=-50||at(.5)[pan]!=0||at(.625)[pan]!=50||at(.749)[pan]<99)return 4;
 if(at(.49)[master]!=0||at(.5)[master]!=0||at(.749999)[master]!=0||at(.49)[mute]!=0||at(.5)[mute]!=0||at(.749999)[mute]!=0||at(1.1)[pan]!=20||at(.5)[op2]!=0)return 5;
 // A Square endpoint is reached only at t=1; the half-open slice then
 // hands ownership to the next slice or the global mix, not a lingering override.
 for(unsigned chip=0;chip<3;++chip){
  for(size_t parameter:{sidChipParameter(1,chip),sidChipParameter(2,chip),sidChipParameter(3,chip)}){
   const SidSliceLane up{parameter,0,1,0},down{parameter,1,0,0};
   for(double t:{0.,.25,.5,.75,std::nextafter(1.,0.)})if(sidSliceLaneValue(up,t)!=0||sidSliceLaneValue(down,t)!=1)return 102;
   if(sidSliceLaneValue(up,1.)!=1||sidSliceLaneValue(down,1.)!=0)return 103;
  }
 }
 std::vector<SidCaptureMarker> contiguous{{1.,2.,false,{{master,0,100,0}}},{2.,3.,false,{{master,30,60,1}}}};
 auto joined=base;sidApplySlice(contiguous,std::nextafter(2.,0.),joined);if(joined[master]!=0)return 104;
 joined=base;sidApplySlice(contiguous,2.,joined);if(joined[master]!=30)return 105;
 joined=base;sidApplySlice(contiguous,3.,joined);if(joined!=base)return 106;
 if(sidSliceBlock(markers.regions,.249,1./1000.,256)!=1||sidSliceBlock(markers.regions,.49,1./1000.,256)!=32||sidSliceBlock(markers.regions,.749,1./1000.,256)!=1)return 6;
 for(int curve=0;curve<sidSliceCurveCount;++curve){if(sidSliceCurve(0,curve)!=0||std::abs(sidSliceCurve(1,curve)-1)>1.e-6)return 7;float prev=0;for(int n=0;n<100;++n){const float x=sidSliceCurve(n/100.,curve);if(x<prev||x>1)return 8;prev=x;}}
 const auto saved=a.lanes;markers.selected=0;if(!markers.changeBoundary(false,.125)||!markers.changeBoundary(true,.625)||markers.changeBoundary(true,1.1)||markers.regions[0].lanes.size()!=saved.size())return 9;
 if(at(.1)!=base||at(.125)[pan]!=-100||at(.375)[pan]!=0||at(.625)!=base)return 10;
 SidCaptureRegions restored;std::vector<SidCaptureMarker> snapshot;for(const auto& r:markers.regions)snapshot.push_back({r.start,r.end,r.saved,r.lanes});restored.restoreMarkers(snapshot,0,-1);auto mix=base;sidApplySlice(restored.regions,.375,mix);if(mix!=at(.375))return 11;
 // A real SID render: mute the master in the middle, return to global outside.
 std::ifstream in(argv[1],std::ios::binary);std::vector<uint8_t> data((std::istreambuf_iterator<char>(in)),{});if(data.empty())return 12;
 std::vector<SidCaptureMarker> automation{{.2,.4,false,{{master,0,100,0}}},{.5,.7,false,{{master,0,100,1}}}};
 for(double rate:{44100.,48000.,96000.}){
  base[master]=100;auto render=std::make_unique<SidOfflineRender>(data,rate,0,base,120,false);double source=0,energy[3]{};int total=int(rate*.9);SidOfflineRender::AudioBlock audio{};
  for(int pos=0;pos<total;){const double seconds=source/rate;const int n=sidSliceBlock(automation,seconds,render->playbackRate()/rate,std::min(256,total-pos));auto p=base;sidApplySlice(automation,seconds,p);render->applyMix(p,120);double advanced=0;if(!render->renderBuses(audio,n,&advanced)||advanced<=0)return 13;
   for(int i=0;i<n;++i){const double t=(pos+i)/rate;float x=audio[0][i],y=audio[1][i];if(t>.21&&t<.39)energy[1]+=x*x+y*y;else if(t>.1&&t<.18)energy[0]+=x*x+y*y;else if(t>.75&&t<.85)energy[2]+=x*x+y*y;}pos+=n;source+=advanced;}
  if(energy[0]<.0001||energy[1]>1.e-12||energy[2]<.0001)return 14;
  std::cout<<rate<<" Hz: real SID local mute and global restore OK\n";
 }
 // Actual audio, not just eligibility: isolate the low-pass output and a
 // genuine C64 volume-DAC tune, mute locally using their own automation lanes.
 std::vector<uint8_t> digiSid(124,0);digiSid[0]='P';digiSid[1]='S';digiSid[2]='I';digiSid[3]='D';digiSid[5]=2;digiSid[7]=124;digiSid[8]=digiSid[10]=digiSid[12]=0x10;digiSid[13]=digiSid[15]=digiSid[17]=1;digiSid[119]=0x14;
 std::vector<uint8_t> code{0x60,0xa2,0x00,0xbd,0x20,0x10,0x8d,0x18,0xd4,0xa0,0x10,0x88,0xd0,0xfd,0xe8,0xe0,0x40,0xd0,0xf0,0x60};
 code.resize(32,0);for(int i=0;i<64;++i)code.push_back(uint8_t(std::lround(7.5+7.5*std::sin(i*.28))));digiSid.insert(digiSid.end(),code.begin(),code.end());
 for(double rate:{44100.,48000.,96000.})for(bool digi:{false,true}){
  SidMixSnapshot global{};for(size_t i=0;i<global.size();++i)global[i]=sidPlayerParameters[i].initial;
  if(digi){global[28]=1000;global[1]=global[10]=global[19]=0;}else{global[35]=2;global[36]=2;global[33]=70;global[28]=0;global[sidFilterEngineIndex]=0;}
  const size_t parameter=digi?28:47;
  std::vector<SidCaptureMarker> regions{{.2,.9,false,{{parameter,0,0,1}}}};
  auto render=std::make_unique<SidOfflineRender>(digi?digiSid:data,rate,0,global,120,false);
  SidOfflineRender::AudioBlock audio{};double energy[3]{},source=0;
  for(int pos=0,total=int(rate*1.35);pos<total;){const double seconds=source/rate;const int n=sidSliceBlock(regions,seconds,1./rate,std::min(256,total-pos));auto mix=global;sidApplySlice(regions,seconds,mix);render->applyMix(mix,120);double advanced=0;if(!render->renderBuses(audio,n,&advanced)||advanced<=0)return 47;
   for(int i=0;i<n;++i){const double t=(pos+i)/rate;const float x=audio[0][i],y=audio[1][i];if(t>.73&&t<.84)energy[1]+=x*x+y*y;else if(t>.07&&t<.18)energy[0]+=x*x+y*y;else if(t>1.17&&t<1.28)energy[2]+=x*x+y*y;}pos+=n;source+=advanced;
  }
  std::cout<<rate<<" Hz: "<<(digi?"Digi Volume":"Filter Low Pass Volume")<<" energy "<<energy[0]<<", "<<energy[1]<<", "<<energy[2]<<'\n';
  if(energy[0]<.0001||energy[2]<.0001||energy[1]>.01*std::min(energy[0],energy[2]))return 48;
 }
 std::cout<<"Slice curves, boundaries, independent lane settings, restore and actual SID render: OK\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 15;}
