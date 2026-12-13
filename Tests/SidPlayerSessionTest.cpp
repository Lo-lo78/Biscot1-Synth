#include "../Source/SidCaptureRegions.h"
#include "../Source/SidSynthMidiRouting.h"
#include "../Source/SidPlayerParameters.h"
#include "../Source/SidPlaylistTiming.h"
#include <array>
#include <iostream>
using namespace biscot;
int main(){
 // Cue-bank numbering, silent boundaries and per-song opt-in recall.
 static_assert(sidCueNumber(0,1)==1&&sidCueNumber(0,10)==10&&sidCueNumber(1,1)==11&&sidCueNumber(99,10)==1000);
 static_assert(sidCueNumber(-1,1)==0&&sidCueNumber(100,1)==0&&sidCueNumber(0,0)==0);
 static_assert(sidCueNextBank(0,-1)==0&&sidCueNextBank(0,1)==1&&sidCueNextBank(99,1)==99);
 static_assert(!sidRecallOnSelection(true,false,false)&&sidRecallOnSelection(true,true,false)&&sidRecallOnSelection(true,false,true)&&!sidRecallOnSelection(false,true,true));
 static_assert(sidPauseInfoKind(6,0,500)==2&&sidPauseInfoKind(7,0,500)==0&&sidPauseInfoKind(6,500,0)==1&&sidPauseInfoKind(7,500,0)==0&&sidPauseInfoKind(6,500,700)==1&&sidPauseInfoKind(7,500,700)==2&&sidPauseInfoKind(6,0,0)==0);
 if(!sidCuePositionValid(0.)||!sidCuePositionValid(28.125)||sidCuePositionValid(-1.)||sidCuePositionValid(INFINITY)||sidCuePositionValid(NAN))return 20;
 static_assert(sidPlaylistMidiChannelIndex==67&&sidPlaylistMidiExclusiveIndex==68);
 static_assert(!sidIsMixParameter(sidPlaylistMidiChannelIndex)&&!sidIsMixParameter(sidPlaylistMidiExclusiveIndex));
 for(int ch=1;ch<=16;++ch)if(sidSynthAcceptsChannel(0,ch)!=(ch==1)||sidSynthAcceptsChannel(1,ch)!=(ch==1)||sidSynthAcceptsChannel(2,ch)!=(ch<=3))return 1;
 // TEST32.16: fine cutoff editing, raw float storage, slice endpoints and Original on all chips.
 for(unsigned chip=0;chip<sidMaxChips;++chip)for(size_t base:{size_t(33),sidCutoffDepthIndex}){
  const size_t i=sidChipParameter(base,chip);const auto& d=sidPlayerParameters[i];
  if(!sidIsFineCutoff(i)||d.step!=.001f||!sidSliceEligible(i)||sidSliceDiscrete(i)||sidPlayerChoices(d)!=nullptr)return 21;
  if(d.initial!=(base==33?0.f:100.f)||d.min!=(base==33?-100.f:-200.f)||d.max!=(base==33?100.f:200.f))return 22;
  const double start=double(d.initial)+.001,end=double(d.initial)+.003;
  if(std::abs(sidGridQuantize(d,start)-start)>1.e-9||std::abs(sidGridQuantize(d,-.001)+.001)>1.e-9)return 23;
  if(!sidGridSame(d,sidGridQuantize(d,float(start)),start)||!sidGridSame(d,sidGridQuantize(d,float(start)+d.step),start+.001))return 24;
  std::vector<SidSliceLane> lanes;sidEditSliceLane(lanes,i,d.initial,float(start),1,false);sidEditSliceLane(lanes,i,d.initial,float(end),2,false);sidEditSliceLane(lanes,i,d.initial,1.f,1,true);
  if(lanes.size()!=1||lanes[0].start!=float(start)||lanes[0].end!=float(end)||!sidGridSame(d,sidSliceLaneValue(lanes[0],.5),start+.001))return 25;
  if(sidAuditionValue(i,float(start),true)!=d.initial||sidAuditionValue(i,float(start),false)!=float(start))return 26;
 }
 for(size_t i=0;i<sidPlayerParameters.size();++i){const auto& d=sidPlayerParameters[i];const std::string_view id=d.id;if(sidIsFineCutoff(i)!=(id=="sidCutoff"||id=="sidCutoffDepth"||id.starts_with("sidCutoff_sid")||id.starts_with("sidCutoffDepth_sid")))return 27;}
 // Test every parameter on all supported SID chips, signed and fractional ranges.
 for(const auto& d:sidPlayerParameters){const auto step=double(d.step);const auto initial=sidGridQuantize(d,d.initial);
  if(!sidGridSame(d,initial,d.initial)||sidGridQuantize(d,d.min-step)!=d.min||sidGridQuantize(d,d.max+step)!=d.max)return 15;
  for(double v=d.min;v<=double(d.max)+step*.01;v+=step){const auto now=sidGridQuantize(d,v),up=sidGridQuantize(d,now+step),down=sidGridQuantize(d,now-step);
   if(up<now||down>now||(now<d.max&&!sidGridSame(d,now,d.max)&&sidGridSame(d,up,now))||(now>d.min&&!sidGridSame(d,now,d.min)&&sidGridSame(d,down,now)))return 16;
  }
 }
 SidCaptureRegions a,b;
 if(a.scrubReturnFrame(48000.,0,4800000)!=-1)return 11;
 a.scrubAnchor=30.;if(a.scrubReturnFrame(48000.,0,4800000)!=1440000||a.scrubReturnFrame(96000.,0,9600000)!=2880000||b.scrubReturnFrame(48000.,0,4800000)!=-1)return 12;
 a.scrubAnchor=27.5;if(a.scrubReturnFrame(48000.,0,4800000)!=1320000||a.scrubReturnFrame(48000.,1400000,4800000)!=1400000||a.scrubReturnFrame(48000.,0,1200000)!=1200000)return 13;
 a.restoreMarkers({{1.,2.,true},{3.,4.,false},{5.,6.,false}},1,7.);
 b.restoreMarkers({{10.,11.,false}},0,-1.);
 if(a.scrubReturnFrame(48000.,0,4800000)!=-1)return 14;
 if(a.selected!=1||a.draft!=7.||a.loop||!a.pending()||a.regions.size()!=3||!a.regions[0].saved)return 2;
 if(!a.move(1)||a.selected!=2||a.move(1)||!a.move(-1)||a.selected!=1||b.selected!=0)return 3;
 const std::array<int,6> counts{{3,0,0,1,0,2}};
 auto row=[&](int i,int dir){return sidAdjacentCaptureRow(i,int(counts.size()),dir,[&](int j){return counts[j]>0;});};
 if(row(0,1)!=3||row(3,1)!=5||row(5,1)!=-1||row(5,-1)!=3||row(3,-1)!=0||row(0,-1)!=-1)return 4;
 a.restoreMarkers({{1.,2.,true},{1.5,3.,false},{4.,3.,false},{8.,9.,false}},99,1.5);
 if(a.regions.size()!=2||a.selected!=1||a.draft>=0||a.regions[1].start!=8.)return 5;
 // Compare is a read-only audition, not a rewrite of the row mix. Seek
 // Step belongs to each song but does not affect the sound of Original.
 static_assert(sidIsSongSetting(sidMasterVolumeIndex)&&sidIsSongSetting(sidSeekSecondsIndex));
 static_assert(!sidIsSongSetting(sidTriggerIndex)&&!sidIsSongSetting(sidSongStepIndex)&&!sidIsSongSetting(sidSeekStepIndex));
 static_assert(!sidIsSongSetting(sidPlayerParameters.size()));
 for(unsigned c=0;c<3;++c)for(unsigned op=0;op<3;++op)for(unsigned f=0;f<4;++f){const auto base=sidEventPanIndex(op,f),id=sidChipParameter(base,c);if(sidBaseParameter(id)!=base||!sidIsSongSetting(id)||sidPlayerParameters[id].page!=int(op+2)||sidPlayerParameters[id].initial!=0.f)return 10;}
 std::array<float,sidPlayerParameters.size()> first{},second{};
 for(size_t i=0;i<first.size();++i)first[i]=second[i]=sidPlayerParameters[i].initial;
 first[sidMasterVolumeIndex]=25.f;second[sidMasterVolumeIndex]=75.f;
 first[sidSeekSecondsIndex]=3.f;second[sidSeekSecondsIndex]=15.f;
 first[sidFilterEngineIndex]=0.f;const auto before=first;
 for(size_t i=0;i<first.size();++i){auto original=sidAuditionValue(i,first[i],true);if(sidIsMixParameter(i)&&original!=sidPlayerParameters[i].initial)return 6;if(sidAuditionValue(i,first[i],false)!=first[i])return 7;}
 if(first!=before||second[sidMasterVolumeIndex]!=75.f||sidAuditionValue(sidSeekSecondsIndex,first[sidSeekSecondsIndex],true)!=3.f)return 8;
 const int trimmed=sidTrackEnd(180000,4000);if(sidEditingEnd(trimmed,true)!=-1||sidEditingEnd(trimmed,false)!=4000||sidTrackDuration(0,trimmed)!=4000||sidEditingEnd(-1,false)!=-1)return 9;
 std::cout<<"OK: independent slice memories, song settings, Original audition, temporary Infinite, silent boundaries, synth MIDI routing\n";
}
