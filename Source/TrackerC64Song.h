// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "TrackerC64Program.h"
#include <memory>
#include <iterator>
#include "TrackerSongPlayback.h"
#include "SidLfoCore.h"
#include "SidLfoLace.h"
namespace biscot::c64tracker {
// Native project values use hardware units. Reuse tracker cell IDs only in a
// separate bank; extended Synth values must never be reinterpreted in place.
inline const std::vector<TrackerParam>& catalog(){
 static const auto list=[] {
  std::vector<TrackerParam> v;
  for(auto p:trackerCatalog){
   const int id=p.id;
   bool ok=trackerPolyCell(id)||(id>=1&&id<=9)||id==2004||id==2005||id==2006||id==2007||id==2008||id==2009||id==2010||id==2011||id==2012||id==2022||id==2023||id==2024||id==2025||id==2028||id==2029||id==2030||id==3033||id==1007||(id>=2014&&id<=2021)||id==2026||(id>=1114&&id<=1121)||(id>=3000&&id<=3014)||(id>=1108&&id<=1113);
   for(int l=0;l<3;++l){const int b=1122+23*l;ok=ok||(id>=b&&id<=b+11)||id==b+14||id==1231+l;}
   if(!ok)continue;
   if(id==2004)p.max=15;
   if(id==2007){p.name="OP Pulse Width";p.min=0;p.max=4095;p.step=1;p.initial=2048;}
   if(id==2008||id==2009||id==2010||id==2011){p.min=0;p.max=15;p.step=1;p.initial=id==2009?5:id==2010?10:0;}
   if(id==1108){p.min=0;p.max=2047;p.step=1;}
   if(id==1109)p.step=1;
   if(id==1117){p.min=-2047;p.max=2047;}
   if(id==1007){p.name="Master Volume";p.min=0;p.max=15;p.step=1;p.initial=15;}
   // Only the actually implemented modulation destinations and arp modes.
   if(id==2022)p.max=5;
   if(id==2028)p.name="OP Ring Modulation";
   if(id==2029)p.name="OP Hard Sync";
   v.push_back(p);
  }
  for(auto p:trackerNativeCatalog)v.push_back(p);
  return v;
 }();return list;
}
inline const TrackerParam* parameter(int id){for(const auto& p:catalog())if(p.id==id)return &p;return nullptr;}
inline double clampValue(const TrackerParam& p,double v){if(!std::isfinite(v))return p.initial;return std::clamp(p.min+std::round((v-p.min)/p.step)*p.step,p.min,p.max);}
inline std::vector<TrackerCell> defaultNativeStep(){return {{1,60},{2,.92},{2004,2},{2008,0},{2009,5},{2010,10},{2011,0}};}
inline TrackerPattern initialPattern(){TrackerPattern p(false);return p;}
inline TrackerPatternBank initialBank(){TrackerPatternBank b;b.patterns[0]=initialPattern();return b;}
inline void sanitize(TrackerPatternBank& b){for(auto& [slot,p]:b.patterns)for(auto& [step,row]:p.steps)for(auto& tab:row.tabs){tab.erase(std::remove_if(tab.begin(),tab.end(),[](auto& c){return !parameter(c.id);}),tab.end());for(auto& c:tab)c.value=clampValue(*parameter(c.id),c.value);}}
inline bool songParameterAllowed(int id){return id<15||id>=21;}
inline void sanitize(TrackerSongBank& b){for(auto& [slot,s]:b.songs)for(auto& lane:s.lanes)for(auto& [row,step]:lane)step.order.erase(std::remove_if(step.order.begin(),step.order.end(),[](int id){return !songParameterAllowed(id);}),step.order.end());}
// Source voice register snapshots at the target video-frame rate. The native
// SID has no PCM or independent analog state injection. Shared filter/volume
// are applied only by the chosen filter owner, not copied onto other voices.
struct NativeFragmentVoice {
 unsigned sourceOperator=0;
 double sourceClock=985248.;
 std::vector<std::array<uint8_t,25>> frames;
};
using NativeFragmentBank=std::map<int,NativeFragmentVoice>;
struct NativeFragmentEvent {double at=0,duration=0,speed=1.;int transpose=0;const NativeFragmentVoice* voice=nullptr;};
struct Event {double at=0,duration=0;const TrackerSongClip* clip=nullptr;int step=0,transpose=0;};
struct LaneTimeline {std::vector<Event> events,polyEvents;std::vector<NativeFragmentEvent> fragments;std::vector<std::pair<double,const TrackerSongRowFx*>> fx;double end=0,polyEnd=0;std::vector<double> rowFrames;};
inline LaneTimeline timeline(const TrackerPlayableSong& song,int lane,double grid,const TrackerSong* source=nullptr,const NativeFragmentBank* fragments=nullptr){
 LaneTimeline t;const auto k=size_t(lane);const auto& clips=song.clips[k];
 for(int cycle=0;cycle<song.repeats[k];++cycle){size_t ci=0;const double speed=cycle<int(song.laneSpeeds[k].size())?song.laneSpeeds[k][cycle]:1.;const double cycleStart=std::max(t.end,t.polyEnd);
  t.end=cycleStart;
  for(int row=0;row<song.lengths[k];++row){
   if(cycle==0)t.rowFrames.push_back(t.end);
   if(t.end>double(maxSongFrames-1))throw std::runtime_error("Song exceeds C64 frame capacity");
   if(auto it=song.fxRows[k].find(row);it!=song.fxRows[k].end())t.fx.emplace_back(t.end,&it->second);
   if(source){if(const auto* step=source->findStep(lane,row);step&&step->contains(24)&&step->values[24]>=0){
    const int id=int(step->values[24]);if(!fragments||!fragments->count(id))throw std::runtime_error("Missing SID Fragment voice");
    const auto& fragment=fragments->at(id);if(fragment.frames.empty())throw std::runtime_error("Empty SID Fragment voice");
    if(ci<clips.size()&&clips[ci].songRow==row)++ci;
    const double fragmentSpeed=speed*std::clamp(step->values[2],.25,16.);
    double position=t.end+grid/speed*std::clamp(step->values[22],0.,31.)/32.;if(cycle==0)t.rowFrames.back()=position;
    const double duration=fragment.frames.size()/fragmentSpeed;
    if(duration<1.)throw std::runtime_error("SID Fragment shorter than one video frame");
    for(int repeat=0;repeat<std::clamp(int(step->values[4]),1,16);++repeat){if(position+duration>maxSongFrames-1)throw std::runtime_error("SID Fragment exceeds C64 frame capacity");t.fragments.push_back({position,duration,fragmentSpeed,std::clamp(int(step->values[3]),-96,96),&fragment});position+=duration;}
    t.end=position;continue;
   }}
   if(ci>=clips.size()||clips[ci].songRow!=row){t.end+=grid/speed;continue;}
   const auto& c=clips[ci++];const auto& p=*c.pattern;
   // A purely polyphonic clip is a logical overlay, located at its Song
   // row on the lane grid, even if a longer normal clip is already playing.
   const bool overlay=std::all_of(p.rows.begin()+c.patternStart,p.rows.begin()+c.patternStart+c.playLength,[](const TrackerPlayableRow& r){return r.poly;});
   double position=(overlay?cycleStart+row*grid/speed:t.end)+grid/speed*c.startOffset/32.;
   if(cycle==0)t.rowFrames.back()=position;
   auto& events=overlay?t.polyEvents:t.events;
   for(int entry=0;entry<c.repeat;++entry)for(int repeat=0;repeat<p.repeat;++repeat){
    const double ps=repeat<int(p.repeatSpeeds.size())?p.repeatSpeeds[repeat]:1.;const int tr=repeat<int(p.repeatTransposes.size())?p.repeatTransposes[repeat]:0;
    const double d=grid/(speed*c.speed*ps);
    if(d<1.)throw std::runtime_error("Pattern step faster than one video frame; reduce speed");
    for(int step=0;step<c.playLength;++step){if(position>double(maxSongFrames-1)||events.size()>=maxSongFrames)throw std::runtime_error("Song exceeds C64 frame capacity");events.push_back({position,d,&c,c.patternStart+step,c.transpose+tr});position+=d;}
   }
   if(overlay){t.polyEnd=std::max(t.polyEnd,position);t.end+=grid/speed;}else t.end=position;
  }
 }
 std::stable_sort(t.polyEvents.begin(),t.polyEvents.end(),[](const Event& a,const Event& b){return a.at<b.at;});
 return t;
}
// Video-frame software envelopes for modulation only (hardware amp ADSR stays intact).
struct ModEnvelope {
 double level=0.;bool oldGate=false;int stage=0;
 double tick(bool gate,bool retrigger,double a,double d,double sustain,double r,double rate){
  if(gate&&(!oldGate||retrigger)){stage=1;level=0.;}else if(!gate&&oldGate)stage=3;
  oldGate=gate;
  if(stage==1){level=a<=0?1.:std::min(1.,level+1./(a*rate));if(level>=1.)stage=2;}
  else if(stage==2){level=d<=0?sustain:std::max(sustain,level-(1.-sustain)/(d*rate));}
  else if(stage==3){level=r<=0?0.:std::max(0.,level-1./(r*rate));if(level<=0.)stage=0;}
  return level;
 }
};
// The pre-roll is placed on the actual winning voice timeline, not on the
// individual backing Pattern. Consecutive tied gates never schedule a restart.
struct Restart {unsigned tick,reg,lead,mode;uint8_t ad,sr;};
inline void applyRestarts(std::vector<Frame>& frames,const std::vector<Restart>& restarts){
 if(restarts.empty())return;
 unsigned pre=0;for(auto r:restarts)if(r.lead>r.tick)pre=std::max(pre,r.lead-r.tick);
 std::vector<Frame> out(frames.size()+pre);std::array<uint8_t,64> desired{},actual{};
 std::array<std::vector<Restart>,6> byVoice;
 for(auto r:restarts){r.tick+=pre;byVoice[(r.reg/32)*3+(r.reg%32)/7].push_back(r);}
 std::array<size_t,6> next{};
 for(unsigned t=0;t<out.size();++t){
  auto& dst=out[t];const Frame empty;const auto& src=t<pre?empty:frames[t-pre];
  std::array<const Restart*,6> preparing{};std::array<bool,6> ending{};
  for(unsigned i=0;i<6;++i){auto& list=byVoice[i];auto& n=next[i];while(n<list.size()&&list[n].tick<t)++n;
   if(n<list.size()){const auto& r=list[n];if(t==r.tick)ending[i]=true;else if(t+r.lead>=r.tick&&(n==0||t>list[n-1].tick))preparing[i]=&r;}}
  auto write=[&](unsigned reg,uint8_t v){dst.push_back({uint8_t(reg),v});actual[reg]=v;};
  for(auto w:src){desired[w.reg]=w.value;const unsigned chip=w.reg/32,local=w.reg%32,op=local/7,part=local%7;
   if(op<3&&part>=4&&(preparing[chip*3+op]||ending[chip*3+op]))continue;
   write(w.reg,w.value);
  }
  for(unsigned i=0;i<6;++i){const unsigned o=(i/3)*32+(i%3)*7;
   if(auto r=preparing[i]){const auto ctrl=uint8_t(r->mode>=4?(r->mode==5?9:1):((desired[o+4]&0xfe)|(r->mode==3?8:0)));
    if(r->mode<4&&actual[o+4]!=ctrl)write(o+4,ctrl);
    if(r->mode>=2){if(actual[o+5]!=r->ad)write(o+5,r->ad);if(actual[o+6]!=r->sr)write(o+6,r->sr);}
    if(r->mode>=4&&actual[o+4]!=ctrl)write(o+4,ctrl);
   }else if(ending[i]){
    const auto& r=byVoice[i][next[i]];
    if(r.mode<=3&&(actual[o+4]&1)&&(desired[o+4]&1))write(o+4,actual[o+4]&0xfe);
    for(unsigned part:{5u,6u,4u})if(actual[o+part]!=desired[o+part])write(o+part,desired[o+part]);
   }
  }
 }
 frames=std::move(out);
}
struct Voice {
 ModEnvelope modEnv;
 std::array<double,trackerSynthSlots> v{};
 double gateEnd=-1.,age=0.,pitch=60.;int note=-1;bool gate=false;
 const Event* current=nullptr;size_t next=0,nextFx=0;bool pitchReady=false;
 Voice(){for(const auto& d:catalog())if(d.synthIndex>0)v[size_t(d.synthIndex)]=d.initial;v[22]=2;v[31]=2048;v[37]=5;v[40]=10;v[108]=1200;v[7]=15;v[114]=v[115]=v[116]=-1;}
};
// An overlay has its own Gate, pitch and age. The underlying lane keeps
// advancing even while its register output is masked by a chord.
struct PolyOverlay {
 ModEnvelope modEnv;
 const Event* event=nullptr; int note=-1; double gateEnd=-1.,age=0.,pitch=60.;
 bool gate=false,pitchReady=false,retrigger=false;
 void update(const Event* e,const TrackerPolyVoice* cell,const Voice& underlying,unsigned tick){
  retrigger=false;
  if(!e||!cell||!cell->claims()){event=nullptr;gate=false;modEnv=ModEnvelope{};return;}
  if(event!=e){
   const bool contiguous=event&&std::abs(event->at+event->duration-e->at)<1e-7;
   const bool held=contiguous&&gate&&gateEnd+1e-7>=e->at;
   const int old=note;
   if(cell->note>=0)note=std::clamp(cell->note+e->transpose,0,127);
   else if(!held)note=underlying.note;
   const bool newGate=cell->gate>0&&note>=0;
   retrigger=newGate&&(!held||(old!=note&&!e->clip->legato));
   if(retrigger)age=0.;
   gate=newGate;gateEnd=e->at+e->duration*cell->gate;event=e;
  }
  if(double(tick)+1e-8>=gateEnd)gate=false;
 }
};
inline Program compileSong(const Config& cfg,const std::array<const TrackerPatternBank*,2>& banks,const std::array<const TrackerSong*,2>& source,const NativeFragmentBank* fragments=nullptr,std::vector<Frame>* rendered=nullptr){
 if(!std::isfinite(cfg.bpm)||cfg.bpm<20||cfg.bpm>400)throw std::invalid_argument("BPM must be 20 to 400");
 const unsigned chips=cfg.dual?2:1;const double rate=cfg.frameRate(),grid=rate*15./cfg.bpm;
 std::array<TrackerPlayableSong,2> song;
 std::array<LaneTimeline,6> lanes;std::array<Voice,6> voices;
 std::array<std::array<std::array<PolyOverlay,3>,3>,2> overlays{};
 std::array<size_t,6> nextPoly{},nextFragment{};std::array<const NativeFragmentEvent*,6> previousFragment{};
 std::array<std::vector<const Event*>,6> activePoly;
 std::array<int,6> previousSource{-1,-1,-1,-1,-1,-1};
 std::array<int,6> previousNote{-1,-1,-1,-1,-1,-1};
 double length=0;
 for(unsigned c=0;c<chips;++c){if(!source[c]||!banks[c])throw std::invalid_argument("Missing Song or Pattern bank");
  if(!rendered&&(source[c]->songEnd>=0||source[c]->chainLoop||source[c]->songRepeat!=1))throw std::invalid_argument("Use native arrangement compiler for Song End / Repeat");
  song[c]=compileTrackerSong(*source[c],0,*banks[c]);
  // Native Filter routing belongs to the selected shared filter owner;
  // native LFO extras claim the same owner as their corresponding LFO.
  for(auto& lane:song[c].clips)for(auto& clip:lane)for(const auto& row:clip.pattern->rows)for(const auto& a:row.automation){
   const int id=a.synthIndex;if((id>=114&&id<=116)||id==355||id==356)clip.resourceFlags|=1;
   if(id>=231&&id<=233)clip.resourceFlags|=2<<(id-231);
   if(id>=234&&id<=248)clip.resourceFlags|=2<<((id-234)/5);
  }
  for(int op=0;op<3;++op){auto& t=lanes[c*3+op];t=timeline(song[c],op,grid,source[c],fragments);length=std::max({length,t.end,t.polyEnd});}
 }
 const unsigned count=std::max(1u,unsigned(std::ceil(length)))+1;
 if(count>maxSongFrames)throw std::runtime_error("Song exceeds C64 frame capacity");
 std::vector<Frame> frames(count);std::array<uint8_t,64> previous{};
 std::vector<Restart> restarts;std::array<unsigned,6> previousMode{};std::array<ModEnvelope,2> filterEnvs{};std::array<double,6> arpPitches{};std::array<bool,6> arpReady{};
 std::array<std::array<SidLfoCore,3>,2> lfos{};
 std::array<int,2> filterOwner{},filterMask{};std::array<std::array<int,3>,2> lfoOwners{};
 for(unsigned c=0;c<chips;++c){filterOwner[c]=song[c].filterOwner;filterMask[c]=song[c].filterMask;lfoOwners[c]=song[c].lfoOwners;}
 for(auto& c:lfos)for(int l=0;l<3;++l)c[l].reset(l);
 for(unsigned tick=0;tick<count;++tick){
  auto& frame=frames[tick];std::array<uint8_t,64> regs{};
  auto forceGateOff=[&](unsigned reg){if(previous[reg]&1){previous[reg]&=0xfe;frame.push_back({uint8_t(reg),previous[reg]});}};
  for(unsigned c=0;c<chips;++c){const unsigned base=c*32;const auto& s=song[c];
   for(unsigned op=0;op<3;++op){auto& v=voices[c*3+op];const auto& t=lanes[c*3+op];
    while(v.nextFx<t.fx.size()&&t.fx[v.nextFx].first<=double(tick)+1e-8){const auto& fx=*t.fx[v.nextFx++].second;
     if(fx.present[10])filterOwner[c]=std::clamp(int(fx.value[10]),1,3);
     if(fx.present[11])filterMask[c]=std::clamp(int(fx.value[11]),0,7);
     for(unsigned l=0;l<3;++l)if(fx.present[12+l])lfoOwners[c][l]=std::clamp(int(fx.value[12+l]),1,3);
    }
   }
   std::array<bool,3> baseRetrigger{};
   for(unsigned op=0;op<3;++op){auto& v=voices[c*3+op];const auto& t=lanes[c*3+op];
    if(v.gateEnd>=0&&double(tick)+1e-8>=v.gateEnd){v.gate=false;v.gateEnd=-1;}
    while(v.next<t.events.size()&&t.events[v.next].at<=double(tick)+1e-8){
     const auto& e=t.events[v.next++];v.current=&e;const auto& r=e.clip->pattern->rows[size_t(e.step)];
     if(!r.poly&&e.step==e.clip->patternStart)for(auto [id,value]:e.clip->initialParams)if(id>0&&id<trackerSynthSlots)v.v[size_t(id)]=value;
     if(!r.poly)for(const auto& a:r.automation)if(a.synthIndex>0&&a.synthIndex<trackerSynthSlots)v.v[size_t(a.synthIndex)]=trackerCurveAt(a,e.step,0.);
     if(r.poly)continue;
     if(r.pause){v.gate=false;v.gateEnd=-1;}
     else if(r.note>=0){const bool retrigger=!v.gate||!e.clip->legato;
      if(retrigger)baseRetrigger[op]=true;
      v.note=std::clamp(r.note+e.transpose,0,127);v.gate=true;v.age=0;
      if(retrigger)for(unsigned l=0;l<3;++l)if(lfoOwners[c][l]==int(op+1)){auto b=122+23*l;lfos[c][l].noteTrigger(v.v[b]>.5,v.v[b+7]>.5,v.v[b+9]);}
     }
     if(v.gate&&(r.note>=0||r.gateExplicit))v.gateEnd=r.holdIntoNext?-1:e.at+e.duration*r.gate;
    }
    if(v.current){const auto& e=*v.current;const auto& r=e.clip->pattern->rows[size_t(e.step)];
     if(!r.poly&&double(tick)<e.at+e.duration)for(const auto& a:r.automation)if(a.active()&&a.synthIndex>0&&a.synthIndex<trackerSynthSlots){const int seg=std::clamp(int((double(tick)-e.at)/e.duration*a.segments()),0,a.segments());v.v[size_t(a.synthIndex)]=trackerCurveEventValue(a,e.step,seg);}
    }
    if(double(tick)>=t.end)v.gate=false;
    auto& next=nextFragment[c*3+op];while(next<t.fragments.size()&&tick+1.e-8>=t.fragments[next].at+t.fragments[next].duration)++next;
    if(next<t.fragments.size()&&tick+1.e-8>=t.fragments[next].at){v.gate=false;v.gateEnd=-1;v.current=nullptr;baseRetrigger[op]=false;}
   }
   // Maintain a small active set of grid-anchored overlays per lane. This
   // does not change the normal Pattern timeline, including its cursor.
   for(unsigned src=0;src<3;++src){const size_t index=c*3+src;const auto& timeline=lanes[index];auto& active=activePoly[index];
    while(nextPoly[index]<timeline.polyEvents.size()&&timeline.polyEvents[nextPoly[index]].at<=double(tick)+1e-8)active.push_back(&timeline.polyEvents[nextPoly[index]++]);
    active.erase(std::remove_if(active.begin(),active.end(),[tick](const Event* e){return double(tick)+1e-8>=e->at+e->duration;}),active.end());
   }
   std::array<int,3> selected{-1,-1,-1};std::array<bool,3> retrigger{};
   std::array<Voice,3> sounding;
   for(unsigned op=0;op<3;++op){
    auto& underlying=voices[c*3+op];
    for(unsigned src=0;src<3;++src){
     auto& ov=overlays[c][src][op];const auto* e=voices[c*3+src].current;
     const TrackerPolyVoice* cell=nullptr;
     if(e&&double(tick)+1e-8<e->at+e->duration&&double(tick)<lanes[c*3+src].end&&s.mixer[src]>0){
      const auto& row=e->clip->pattern->rows[size_t(e->step)];if(row.poly&&row.polyVoices[op].claims())cell=&row.polyVoices[op];
     }
     if(s.mixer[src]>0)for(const auto* candidate:activePoly[c*3+src]){
      const auto& row=candidate->clip->pattern->rows[size_t(candidate->step)];
      if(row.polyVoices[op].claims()&&(!cell||candidate->at>=e->at)){e=candidate;cell=&row.polyVoices[op];}
     }
     ov.update(e,cell,underlying,tick);
     if(cell&&(selected[op]<0||e->at>overlays[c][unsigned(selected[op])][op].event->at+1e-8))selected[op]=int(src);
    }
    auto& v=sounding[op];v=underlying;
    if(selected[op]>=0){
     auto& ov=overlays[c][unsigned(selected[op])][op];const auto& e=*ov.event;
     const auto& row=e.clip->pattern->rows[size_t(e.step)];
     v.note=ov.note;v.gate=ov.gate;v.age=ov.age;v.pitch=ov.pitch;v.pitchReady=ov.pitchReady;v.current=&e;
     for(const auto& a:row.automation)if(a.synthIndex>0&&a.synthIndex<trackerSynthSlots){
      const int seg=a.active()?std::clamp(int((double(tick)-e.at)/e.duration*a.segments()),0,a.segments()):0;
      v.v[size_t(a.synthIndex)]=a.active()?trackerCurveEventValue(a,e.step,seg):trackerCurveAt(a,e.step,0.);
     }
     v.v[76]=0; // Subnotes / arpeggiation are a different step mode.
     if(ov.retrigger&&!(previousSource[c*3+op]!=selected[op]&&previousNote[c*3+op]==v.note&&(previous[base+op*7+4]&1)))retrigger[op]=true;
     if(ov.retrigger)for(unsigned l=0;l<3;++l)if(lfoOwners[c][l]==int(op+1)){auto b=122+23*l;lfos[c][l].noteTrigger(v.v[b]>.5,v.v[b+7]>.5,v.v[b+9]);}
    }else if(baseRetrigger[op])retrigger[op]=true;
    previousSource[c*3+op]=selected[op];previousNote[c*3+op]=v.note;
   }
   int filterClaim=0;std::array<int,3> lfoClaim{};
   for(unsigned op=0;op<3;++op){const auto& v=sounding[op];const auto& t=lanes[c*3+op];if(v.current&&(selected[op]>=0||tick<t.end)){const int flags=v.current->clip->resourceFlags;if(flags&1)filterClaim|=1<<op;for(unsigned l=0;l<3;++l)if(flags&(2<<l))lfoClaim[l]|=1<<op;}}
   const int filterSource=trackerSongResolveOwner(filterClaim,filterOwner[c]);
   std::array<double,3> mod{};std::array<double,3> rateMod{};
   for(unsigned op=0;op<3;++op){const auto& v=sounding[op];const auto& x=v.v;auto& underlying=voices[c*3+op];const auto& ux=underlying.v;
    const auto under=underlying.modEnv.tick(underlying.gate,baseRetrigger[op],ux[64],ux[67],ux[70],ux[73],rate);
    mod[op]=selected[op]<0?under:overlays[c][unsigned(selected[op])][op].modEnv.tick(v.gate,retrigger[op],x[64],x[67],x[70],x[73],rate);const int target=int(x[58]);if(target>=1&&target<=3)rateMod[target-1]+=mod[op]*x[61];}
   std::array<double,3> lfo{},prior{};for(unsigned l=0;l<3;++l)prior[l]=lfos[c][l].output;double cutoffDepth=0.;
   for(unsigned l=0;l<3;++l){const int b=122+23*l;const auto& owner=sounding[trackerSongResolveOwner(lfoClaim[l],lfoOwners[c][l])-1].v;
    lfo[l]=lfos[c][l].tick(cfg.bpm/240.*std::max(.125,owner[b+1])*std::pow(2.,std::clamp(rateMod[l],-8.,8.))/rate,int(owner[b+2]),owner[b+5],owner[b+6],owner[b+7]>.5,owner[b+8],owner[b+3],owner[b+4],rate,owner[231+l],owner[234+5*l],int(owner[235+5*l]));
    const int lace=int(owner[236+5*l]);if(lace>=1&&lace<=3&&lace!=int(l+1))lfo[l]=sidLfoLace(lfo[l],prior[lace-1],lfos[c][l].phase,int(owner[237+5*l]),owner[238+5*l]);lfos[c][l].output=float(lfo[l]);
    cutoffDepth+=lfo[l]*owner[b+10]*2047.;
   }
   std::array<const NativeFragmentEvent*,3> activeFragment{};
   std::array<const std::array<uint8_t,25>*,3> fragmentRegs{};
   for(unsigned op=0;op<3;++op){const unsigned index=c*3+op;const auto& events=lanes[index].fragments;auto& next=nextFragment[index];
    while(next<events.size()&&tick+1.e-8>=events[next].at+events[next].duration)++next;
    if(next<events.size()&&tick+1.e-8>=events[next].at&&selected[op]<0&&s.mixer[op]>0){const auto& e=events[next];activeFragment[op]=&e;
     const auto k=std::min(e.voice->frames.size()-1,size_t(std::max(0.,(tick-e.at)*e.speed)));fragmentRegs[op]=&e.voice->frames[k];}
   }
   const auto calculatePitch=[&](Voice& v,unsigned op,bool audible){const auto& x=v.v;
    double n=x[346]>.5?60.:double(v.note<0?60:v.note);n+=x[25]+x[28]/100.;double arpOffset=0.;
    if(v.current&&v.note>=0&&x[76]>.5){const auto& row=v.current->clip->pattern->rows[size_t(v.current->step)];std::vector<int> notes{v.note};for(auto sub:row.subNotes)notes.push_back(std::clamp(sub+v.current->transpose,0,127));
     const auto original=notes;for(int oct=1;oct<=int(x[82]);++oct)for(int a:original)notes.push_back(a+12*oct);for(int oct=-1;oct>=int(x[85]);--oct)for(int a:original)notes.push_back(a+12*oct);
     const int mode=int(x[76]);if(mode==1||mode==2||mode==3)std::sort(notes.begin(),notes.end());if(mode==2)std::reverse(notes.begin(),notes.end());if(mode==3&&notes.size()>2)for(int i=int(notes.size())-2;i>0;--i)notes.push_back(notes[size_t(i)]);
     auto pos=unsigned(v.age*cfg.bpm/240.*std::max(.125,x[79]));if(mode==5)pos=(pos*1664525u+1013904223u)>>16;arpOffset=notes[pos%notes.size()]-v.note;
    }
    if(audible){auto& ap=arpPitches[c*3+op];auto& ready=arpReady[c*3+op];if(x[88]>0&&x[76]>.5&&ready&&!retrigger[op])arpOffset=ap+(arpOffset-ap)*std::clamp(1./(rate*(.002+x[88]*.3)),.0001,1.);ap=arpOffset;ready=true;}n+=arpOffset;
    if(audible)n+=mod[op]*x[52];
    double pwm=x[31]+(audible?mod[op]*x[55]*2047.:0.);for(unsigned l=0;l<3;++l){const int b=122+23*l;n+=lfo[l]*x[b+11];pwm+=lfo[l]*x[b+14]*2047.;}
    if(x[46]>0&&v.pitchReady){const double alpha=std::min(1.,1./(rate*x[46]));v.pitch+=(n-v.pitch)*alpha;}else v.pitch=n;v.pitchReady=true;
    return pwm;
   };
   for(unsigned op=0;op<3;++op){auto& v=sounding[op];const auto& x=v.v;const auto o=base+op*7;
    const double pwm=calculatePitch(v,op,true);
    const unsigned f=frequency(v.pitch,cfg),pw=quantize(pwm,4095);
    regs[o]=uint8_t(f);regs[o+1]=uint8_t(f>>8);regs[o+2]=uint8_t(pw);regs[o+3]=uint8_t(pw>>8);
    const bool audible=v.gate&&(selected[op]>=0||s.mixer[op]>0);
    regs[o+4]=uint8_t(waveform(x[22])*16+(x[100]>.5?8:0)+(x[94]>.5?4:0)+(x[97]>.5?2:0)+(audible?1:0));
    // Mute removes waveform bits; a gated-off voice otherwise retains its
    // waveform so the hardware Release is audible.
    if(s.mixer[op]<=0&&selected[op]<0)regs[o+4]&=15;
    regs[o+5]=uint8_t(quantize(x[34],15)*16+quantize(x[37],15));regs[o+6]=uint8_t(quantize(x[40],15)*16+quantize(x[43],15));
    const unsigned mode=quantize(x[349],5);
    if(const auto* e=activeFragment[op]){const auto& raw=*fragmentRegs[op];const unsigned src=e->voice->sourceOperator*7;
     for(unsigned k=0;k<7;++k)regs[o+k]=raw[src+k];
     const unsigned rawFreq=unsigned(raw[src])|(unsigned(raw[src+1])<<8);
     const unsigned f=quantize(rawFreq*e->voice->sourceClock/cfg.clock()*std::exp2(e->transpose/12.),65535);
     regs[o]=uint8_t(f);regs[o+1]=uint8_t(f>>8);
     if(previousFragment[c*3+op]!=e&&(regs[o+4]&1))forceGateOff(o+4);
    }else if(mode>=4){ // Precharged envelope; waveform articulation, not an electrical bypass.
     regs[o+5]=0;regs[o+6]=uint8_t(quantize(x[40],15)*16);regs[o+4]|=1;
     if(!audible){regs[o+4]&=15;if(mode==5)regs[o+4]|=8;}
     if(tick+1==count)regs[o+4]&=0x0e; // stop without exposing a spurious waveform during release
     if(audible&&previousMode[c*3+op]<4)restarts.push_back({tick,o,std::max(1u,quantize(x[350],4)),mode,0,regs[o+6]});
    }else if(retrigger[op]&&audible){
     if(mode==0)forceGateOff(o+4);
     else if(mode<=3)restarts.push_back({tick,o,std::max(1u,quantize(x[350],4)),mode,uint8_t(quantize(x[351],15)*16+quantize(x[352],15)),uint8_t(quantize(x[353],15)*16+quantize(x[354],15))});
    }
    previousFragment[c*3+op]=activeFragment[op];previousMode[c*3+op]=activeFragment[op]?0:mode;v.age+=1./rate;
    auto& under=voices[c*3+op];
    if(selected[op]>=0){auto& ov=overlays[c][unsigned(selected[op])][op];ov.age=v.age;ov.pitch=v.pitch;ov.pitchReady=v.pitchReady;
     calculatePitch(under,op,false);under.age+=1./rate; // keep hidden pitch/glide timeline moving
    }else{under.age=v.age;under.pitch=v.pitch;under.pitchReady=v.pitchReady;}
   }
   const auto& fv=sounding[filterSource-1].v;
   const auto& ownerVoice=sounding[filterSource-1];
   const auto env=filterEnvs[c].tick(ownerVoice.gate,retrigger[filterSource-1],fv[118],fv[119],fv[120],fv[121],rate);
   const unsigned cutoff=quantize(fv[108]+env*fv[117]+cutoffDepth+(ownerVoice.note>=0?(ownerVoice.note-60)*fv[113]*2047./36.:0.),2047);
   regs[base+21]=uint8_t(cutoff&7);regs[base+22]=uint8_t(cutoff>>3);
   int mask=(filterMask[c]&7)+(fv[356]>.5?8:0);for(int op=0;op<3;++op)if(fv[114+op]>=0){if(fv[114+op]>.5)mask|=1<<op;else mask&=~(1<<op);}
   regs[base+23]=uint8_t(quantize(fv[109],15)*16+mask);
   regs[base+24]=uint8_t((fv[110]>.5?16:0)+(fv[111]>.5?32:0)+(fv[112]>.5?64:0)+(fv[355]>.5?128:0)+quantize(fv[7],15));
   // Each imported voice owns only its own routing bit. The shared filter
   // and master volume follow the selected Song filter owner, if imported.
   for(unsigned op=0;op<3;++op)if(auto e=activeFragment[op]){
    const auto& raw=*fragmentRegs[op];const unsigned bit=1u<<op;
    regs[base+23]=uint8_t((regs[base+23]&~bit)|((raw[23]&(1u<<e->voice->sourceOperator))?bit:0));
    if(int(op+1)==filterOwner[c]){regs[base+21]=raw[21];regs[base+22]=raw[22];regs[base+23]=uint8_t((regs[base+23]&7)|(raw[23]&0xf8));regs[base+24]=uint8_t((raw[24]&0x7f)|((op==2&&e->voice->sourceOperator==2)?raw[24]&0x80:regs[base+24]&0x80));}
   }
   // ADSR and frequency must precede the new Gate edge.
   for(unsigned i=0;i<25;++i)if(i!=4&&i!=11&&i!=18&&regs[base+i]!=previous[base+i])frame.push_back({uint8_t(base+i),regs[base+i]});
   for(unsigned i:{4u,11u,18u})if(regs[base+i]!=previous[base+i])frame.push_back({uint8_t(base+i),regs[base+i]});
   for(unsigned i=0;i<25;++i)previous[base+i]=regs[base+i];
  }
 }
 applyRestarts(frames,restarts);
 const auto preroll=frames.size()-count;
 Program result;
 if(rendered){
  // Each compiled section has an explicit initial register state. In the
  // existing cold-start compiler missing first writes mean zero. Materialize
  // those zeroes so a jump from another section cannot inherit stale values.
  // Do not clear the chip or reset its internal oscillator/envelope phase.
  std::array<bool,64> written{};for(auto w:frames.front())written[w.reg]=true;
  Frame init;for(unsigned c=0;c<chips;++c)for(unsigned r=0;r<25;++r)if(!written[c*32+r])init.push_back({uint8_t(c*32+r),0});
  init.insert(init.end(),frames.front().begin(),frames.front().end());frames.front()=std::move(init);
  *rendered=std::move(frames);
 }else result=compile(cfg,frames);
 for(unsigned i=0;i<chips*3;++i){result.rowFrames[i]=std::move(lanes[i].rowFrames);for(auto& t:result.rowFrames[i])t=std::ceil(t-1e-8)+preroll;
  auto& steps=result.patternFrames[i];auto collect=[&](const auto& events){for(const auto& e:events){if(e.clip->songRow!=0)continue;if(size_t(e.step)>=steps.size())steps.resize(size_t(e.step)+1,-1.);if(steps[size_t(e.step)]<0.)steps[size_t(e.step)]=std::ceil(e.at-1e-8)+preroll;}};collect(lanes[i].events);collect(lanes[i].polyEvents);
 }
 // Pattern preview is a single clip on row zero; its individual event times
 // are available separately to the host transport.
 return result;
}
// A single deterministic traversal is sufficient for a functional graph:
// the first repeated Song is the loop target, not a second copy of its data.
struct ArrangementPlan {std::vector<int> songs;int loopSection=-1;};
inline ArrangementPlan planArrangement(const TrackerSongBank& global,int start){
 if(start<0||start>=100)throw std::invalid_argument("Invalid starting Song");
 ArrangementPlan plan;std::array<int,100> visited{};visited.fill(-1);
 for(int slot=start;slot>=0;){
  if(slot>=100)throw std::invalid_argument("Invalid Next Song");
  if(visited[slot]>=0){plan.loopSection=visited[slot];break;}
  const auto* song=global.find(slot);if(!song)throw std::invalid_argument("Missing Next Song "+std::to_string(slot));
  visited[slot]=int(plan.songs.size());plan.songs.push_back(slot);
  slot=song->songEnd;
 }
 return plan;
}
inline Program compileArrangement(const Config& cfg,const std::array<const TrackerPatternBank*,2>& banks,
 const std::array<const TrackerSongBank*,2>& songBanks,int start,const NativeFragmentBank* fragments=nullptr){
 if(!songBanks[0]||(cfg.dual&&!songBanks[1]))throw std::invalid_argument("Missing Song bank");
 const auto plan=planArrangement(*songBanks[0],start);
 TrackerSong empty;empty.laneLengths={1,1,1};
 auto get=[&](unsigned chip,int slot)->const TrackerSong*{const auto* b=songBanks[chip];const auto* s=b?b->find(slot):nullptr;return s?s:&empty;};
 if(plan.songs.size()==1&&plan.loopSection<0&&get(0,start)->songRepeat==1){
  // Preserve the established single-Song byte stream and audition timing.
  auto a=*get(0,start),b=*get(1,start);b.songEnd=-1;b.chainLoop=false;b.songRepeat=1;a.chainLoop=false;
  return compileSong(cfg,banks,{&a,&b},fragments);
 }
 std::vector<Frame> frames;std::vector<Section> sections;Program first;uint64_t total=0;
 for(int slot:plan.songs){
  std::vector<Frame> block;auto info=compileSong(cfg,banks,{get(0,slot),get(1,slot)},fragments,&block);
  const unsigned repeat=unsigned(std::clamp(get(0,slot)->songRepeat,1,256));
  total+=uint64_t(block.size())*repeat;if(total>maxArrangementFrames)throw std::runtime_error("C64 arrangement exceeds host timeline capacity");
  if(sections.empty())first=std::move(info);
  frames.insert(frames.end(),std::make_move_iterator(block.begin()),std::make_move_iterator(block.end()));
  sections.push_back({unsigned(frames.size()),repeat});
 }
 auto result=compile(cfg,frames,sections,plan.loopSection);
 result.rowFrames=std::move(first.rowFrames);result.patternFrames=std::move(first.patternFrames);
 return result;
}
// Shared-bank overload for historical tests and callers.
inline Program compileSong(const Config& cfg,const TrackerPatternBank& bank,const std::array<const TrackerSong*,2>& source){
 return compileSong(cfg,{&bank,&bank},source);
}
}
