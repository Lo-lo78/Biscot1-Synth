// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "TrackerC64Program.h"
#include <memory>
#include "TrackerSongPlayback.h"
#include "SidLfoCore.h"
namespace biscot::c64tracker {
// Native project values use hardware units. Reuse tracker cell IDs only in a
// separate bank; extended Synth values must never be reinterpreted in place.
inline const std::vector<TrackerParam>& catalog(){
 static const auto list=[] {
  std::vector<TrackerParam> v;
  for(auto p:trackerCatalog){
   const int id=p.id;
   bool ok=trackerPolyCell(id)||(id>=1&&id<=9)||id==2004||id==2005||id==2006||id==2007||id==2008||id==2009||id==2010||id==2011||id==2012||id==2022||id==2023||id==2024||id==2025||id==2028||id==2029||id==2030||id==3033||id==1007||(id>=1108&&id<=1113);
   for(int l=0;l<3;++l){const int b=1122+23*l;ok=ok||(id>=b&&id<=b+11)||id==b+14||id==1231+l;}
   if(!ok)continue;
   if(id==2007){p.name="OP Pulse Width";p.min=0;p.max=4095;p.step=1;p.initial=2048;}
   if(id==2008||id==2009||id==2010||id==2011){p.min=0;p.max=15;p.step=1;p.initial=id==2009?5:id==2010?10:0;}
   if(id==1108){p.min=0;p.max=2047;p.step=1;}
   if(id==1109)p.step=1;
   if(id==1007){p.name="Master Volume";p.min=0;p.max=15;p.step=1;p.initial=15;}
   // Only the actually implemented modulation destinations and arp modes.
   if(id==2022)p.max=5;
   if(id==2028)p.name="OP Ring Modulation";
   if(id==2029)p.name="OP Hard Sync";
   v.push_back(p);
  }
  return v;
 }();return list;
}
inline const TrackerParam* parameter(int id){for(const auto& p:catalog())if(p.id==id)return &p;return nullptr;}
inline double clampValue(const TrackerParam& p,double v){if(!std::isfinite(v))return p.initial;return std::clamp(p.min+std::round((v-p.min)/p.step)*p.step,p.min,p.max);}
inline TrackerPattern initialPattern(){TrackerPattern p(false);return p;}
inline TrackerPatternBank initialBank(){TrackerPatternBank b;b.patterns[0]=initialPattern();return b;}
inline void sanitize(TrackerPatternBank& b){for(auto& [slot,p]:b.patterns)for(auto& [step,row]:p.steps)for(auto& tab:row.tabs){tab.erase(std::remove_if(tab.begin(),tab.end(),[](auto& c){return !parameter(c.id);}),tab.end());for(auto& c:tab)c.value=clampValue(*parameter(c.id),c.value);}}
inline bool songParameterAllowed(int id){return id<15||id>=21;}
inline void sanitize(TrackerSongBank& b){for(auto& [slot,s]:b.songs)for(auto& lane:s.lanes)for(auto& [row,step]:lane)step.order.erase(std::remove_if(step.order.begin(),step.order.end(),[](int id){return !songParameterAllowed(id);}),step.order.end());}
struct Event {double at=0,duration=0;const TrackerSongClip* clip=nullptr;int step=0,transpose=0;};
struct LaneTimeline {std::vector<Event> events,polyEvents;std::vector<std::pair<double,const TrackerSongRowFx*>> fx;double end=0,polyEnd=0;};
inline LaneTimeline timeline(const TrackerPlayableSong& song,int lane,double grid){
 LaneTimeline t;const auto k=size_t(lane);const auto& clips=song.clips[k];
 for(int cycle=0;cycle<song.repeats[k];++cycle){size_t ci=0;const double speed=cycle<int(song.laneSpeeds[k].size())?song.laneSpeeds[k][cycle]:1.;const double cycleStart=std::max(t.end,t.polyEnd);
  t.end=cycleStart;
  for(int row=0;row<song.lengths[k];++row){
   if(t.end>double(maxSongFrames-1))throw std::runtime_error("Song exceeds C64 frame capacity");
   if(auto it=song.fxRows[k].find(row);it!=song.fxRows[k].end())t.fx.emplace_back(t.end,&it->second);
   if(ci>=clips.size()||clips[ci].songRow!=row){t.end+=grid/speed;continue;}
   const auto& c=clips[ci++];const auto& p=*c.pattern;
   // A purely polyphonic clip is a logical overlay, located at its Song
   // row on the lane grid, even if a longer normal clip is already playing.
   const bool overlay=std::all_of(p.rows.begin()+c.patternStart,p.rows.begin()+c.patternStart+c.playLength,[](const TrackerPlayableRow& r){return r.poly;});
   double position=(overlay?cycleStart+row*grid/speed:t.end)+grid/speed*c.startOffset/32.;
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
struct Voice {
 std::array<double,trackerSynthSlots> v{};
 double gateEnd=-1.,age=0.,pitch=60.;int note=-1;bool gate=false;
 const Event* current=nullptr;size_t next=0,nextFx=0;bool pitchReady=false;
 Voice(){for(const auto& d:catalog())if(d.synthIndex>0)v[size_t(d.synthIndex)]=d.initial;v[22]=2;v[31]=2048;v[37]=5;v[40]=10;v[108]=1200;v[7]=15;}
};
// An overlay has its own Gate, pitch and age. The underlying lane keeps
// advancing even while its register output is masked by a chord.
struct PolyOverlay {
 const Event* event=nullptr; int note=-1; double gateEnd=-1.,age=0.,pitch=60.;
 bool gate=false,pitchReady=false,retrigger=false;
 void update(const Event* e,const TrackerPolyVoice* cell,const Voice& underlying,unsigned tick){
  retrigger=false;
  if(!e||!cell||!cell->claims()){event=nullptr;gate=false;return;}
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
inline Program compileSong(const Config& cfg,const std::array<const TrackerPatternBank*,2>& banks,const std::array<const TrackerSong*,2>& source){
 if(!std::isfinite(cfg.bpm)||cfg.bpm<20||cfg.bpm>400)throw std::invalid_argument("BPM must be 20 to 400");
 const unsigned chips=cfg.dual?2:1;const double rate=cfg.frameRate(),grid=rate*15./cfg.bpm;
 std::array<TrackerPlayableSong,2> song;
 std::array<LaneTimeline,6> lanes;std::array<Voice,6> voices;
 std::array<std::array<std::array<PolyOverlay,3>,3>,2> overlays{};
 std::array<size_t,6> nextPoly{};
 std::array<std::vector<const Event*>,6> activePoly;
 std::array<int,6> previousSource{-1,-1,-1,-1,-1,-1};
 std::array<int,6> previousNote{-1,-1,-1,-1,-1,-1};
 double length=0;
 for(unsigned c=0;c<chips;++c){if(!source[c]||!banks[c])throw std::invalid_argument("Missing Song or Pattern bank");
  if(source[c]->songEnd>=0||source[c]->chainLoop)throw std::invalid_argument("Native export supports one Song, not Song End chains");
  song[c]=compileTrackerSong(*source[c],0,*banks[c]);
  for(int op=0;op<3;++op){auto& t=lanes[c*3+op];t=timeline(song[c],op,grid);length=std::max({length,t.end,t.polyEnd});}
 }
 const unsigned count=std::max(1u,unsigned(std::ceil(length)))+1;
 if(count>maxSongFrames)throw std::runtime_error("Song exceeds C64 frame capacity");
 std::vector<Frame> frames(count);std::array<uint8_t,64> previous{};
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
   }
   // Maintain a small active set of grid-anchored overlays per lane. This
   // does not change the normal Pattern timeline, including its cursor.
   for(unsigned src=0;src<3;++src){const size_t index=c*3+src;const auto& timeline=lanes[index];auto& active=activePoly[index];
    while(nextPoly[index]<timeline.polyEvents.size()&&timeline.polyEvents[nextPoly[index]].at<=double(tick)+1e-8)active.push_back(&timeline.polyEvents[nextPoly[index]++]);
    active.erase(std::remove_if(active.begin(),active.end(),[tick](const Event* e){return double(tick)+1e-8>=e->at+e->duration;}),active.end());
   }
   std::array<int,3> selected{-1,-1,-1};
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
     if(ov.retrigger&&!(previousSource[c*3+op]!=selected[op]&&previousNote[c*3+op]==v.note&&(previous[base+op*7+4]&1)))forceGateOff(base+op*7+4);
     if(ov.retrigger)for(unsigned l=0;l<3;++l)if(lfoOwners[c][l]==int(op+1)){auto b=122+23*l;lfos[c][l].noteTrigger(v.v[b]>.5,v.v[b+7]>.5,v.v[b+9]);}
    }else if(baseRetrigger[op])forceGateOff(base+op*7+4);
    previousSource[c*3+op]=selected[op];previousNote[c*3+op]=v.note;
   }
   int filterClaim=0;std::array<int,3> lfoClaim{};
   for(unsigned op=0;op<3;++op){const auto& v=sounding[op];const auto& t=lanes[c*3+op];if(v.current&&(selected[op]>=0||tick<t.end)){const int flags=v.current->clip->resourceFlags;if(flags&1)filterClaim|=1<<op;for(unsigned l=0;l<3;++l)if(flags&(2<<l))lfoClaim[l]|=1<<op;}}
   const int filterSource=trackerSongResolveOwner(filterClaim,filterOwner[c]);
   std::array<double,3> lfo{};double cutoffDepth=0.;
   for(unsigned l=0;l<3;++l){const int b=122+23*l;const auto& owner=sounding[trackerSongResolveOwner(lfoClaim[l],lfoOwners[c][l])-1].v;
    lfo[l]=lfos[c][l].tick(cfg.bpm/240.*std::max(.125,owner[b+1])/rate,int(owner[b+2]),owner[b+5],owner[b+6],owner[b+7]>.5,owner[b+8],owner[b+3],owner[b+4],rate,owner[231+l]);
    cutoffDepth+=lfo[l]*owner[b+10]*2047.;
   }
   const auto calculatePitch=[&](Voice& v){const auto& x=v.v;
    double n=x[346]>.5?60.:double(v.note<0?60:v.note);n+=x[25]+x[28]/100.;
    if(v.current&&v.note>=0&&x[76]>.5){const auto& row=v.current->clip->pattern->rows[size_t(v.current->step)];std::vector<int> notes{v.note};for(auto sub:row.subNotes)notes.push_back(std::clamp(sub+v.current->transpose,0,127));
     const auto original=notes;for(int oct=1;oct<=int(x[82]);++oct)for(int a:original)notes.push_back(a+12*oct);for(int oct=-1;oct>=int(x[85]);--oct)for(int a:original)notes.push_back(a+12*oct);
     const int mode=int(x[76]);if(mode==1||mode==2||mode==3)std::sort(notes.begin(),notes.end());if(mode==2)std::reverse(notes.begin(),notes.end());if(mode==3&&notes.size()>2)for(int i=int(notes.size())-2;i>0;--i)notes.push_back(notes[size_t(i)]);
     auto pos=unsigned(v.age*cfg.bpm/240.*std::max(.125,x[79]));if(mode==5)pos=(pos*1664525u+1013904223u)>>16;n+=notes[pos%notes.size()]-v.note;
    }
    double pwm=x[31];for(unsigned l=0;l<3;++l){const int b=122+23*l;n+=lfo[l]*x[b+11];pwm+=lfo[l]*x[b+14]*2047.;}
    if(x[46]>0&&v.pitchReady){const double alpha=std::min(1.,1./(rate*x[46]));v.pitch+=(n-v.pitch)*alpha;}else v.pitch=n;v.pitchReady=true;
    return pwm;
   };
   for(unsigned op=0;op<3;++op){auto& v=sounding[op];const auto& x=v.v;const auto o=base+op*7;
    const double pwm=calculatePitch(v);
    const unsigned f=frequency(v.pitch,cfg),pw=quantize(pwm,4095);
    regs[o]=uint8_t(f);regs[o+1]=uint8_t(f>>8);regs[o+2]=uint8_t(pw);regs[o+3]=uint8_t(pw>>8);
    const bool audible=v.gate&&(selected[op]>=0||s.mixer[op]>0);
    regs[o+4]=uint8_t(waveform(x[22])*16+(x[100]>.5?8:0)+(x[94]>.5?4:0)+(x[97]>.5?2:0)+(audible?1:0));
    // Mute removes waveform bits; a gated-off voice otherwise retains its
    // waveform so the hardware Release is audible.
    if(s.mixer[op]<=0&&selected[op]<0)regs[o+4]&=15;
    regs[o+5]=uint8_t(quantize(x[34],15)*16+quantize(x[37],15));regs[o+6]=uint8_t(quantize(x[40],15)*16+quantize(x[43],15));v.age+=1./rate;
    auto& under=voices[c*3+op];
    if(selected[op]>=0){auto& ov=overlays[c][unsigned(selected[op])][op];ov.age=v.age;ov.pitch=v.pitch;ov.pitchReady=v.pitchReady;
     calculatePitch(under);under.age+=1./rate; // keep hidden pitch/glide timeline moving
    }else{under.age=v.age;under.pitch=v.pitch;under.pitchReady=v.pitchReady;}
   }
   const auto& fv=sounding[filterSource-1].v;
   const auto& ownerVoice=sounding[filterSource-1];
   const unsigned cutoff=quantize(fv[108]+cutoffDepth+(ownerVoice.note>=0?(ownerVoice.note-60)*fv[113]*2047./36.:0.),2047);
   regs[base+21]=uint8_t(cutoff&7);regs[base+22]=uint8_t(cutoff>>3);
   regs[base+23]=uint8_t(quantize(fv[109],15)*16+(filterMask[c]&7));
   regs[base+24]=uint8_t((fv[110]>.5?16:0)+(fv[111]>.5?32:0)+(fv[112]>.5?64:0)+quantize(fv[7],15));
   // ADSR and frequency must precede the new Gate edge.
   for(unsigned i=0;i<25;++i)if(i!=4&&i!=11&&i!=18&&regs[base+i]!=previous[base+i])frame.push_back({uint8_t(base+i),regs[base+i]});
   for(unsigned i:{4u,11u,18u})if(regs[base+i]!=previous[base+i])frame.push_back({uint8_t(base+i),regs[base+i]});
   for(unsigned i=0;i<25;++i)previous[base+i]=regs[base+i];
  }
 }
 return compile(cfg,frames);
}
// Shared-bank overload for historical tests and callers.
inline Program compileSong(const Config& cfg,const TrackerPatternBank& bank,const std::array<const TrackerSong*,2>& source){
 return compileSong(cfg,{&bank,&bank},source);
}
}
