// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "SidFragment.h"
#include <unordered_set>
namespace biscot {
// Work on immutable trace data, never on PCM or a live C64 instance.
inline bool fragmentDivisionMemoryFits(const SidFragment& f){
 size_t total=0;std::unordered_set<const SidTrace*> seen;
 const auto add=[&](const SidTraceSet& traces){for(const auto& t:traces)if(t&&seen.insert(t.get()).second){const size_t bytes=encodeSidTrace(*t).size();if(bytes>SidTrace::maxBytes-total)return false;total+=bytes;}return true;};
 if(!add(f.traces()))return false;if(f.divisionBank)for(const auto& m:*f.divisionBank)if(!add(m.traces))return false;return true;
}
inline bool fragmentSelectDivision(SidFragment& f,int index){
 if(!f.trace||index<0||index>256||index==f.division)return false;
 auto bank=f.divisionBank?std::make_shared<SidFragment::DivisionBank>(*f.divisionBank):std::make_shared<SidFragment::DivisionBank>();
 (*bank)[size_t(f.division)]={f.subslices,f.traces(),f.traceStart,f.startSeconds,f.endSeconds,f.loopStart,f.loopEnd};
 const auto& saved=(*bank)[size_t(index)];
 if(saved.slices){f.subslices=saved.slices;f.trace=saved.traces.front();f.extraTraces.assign(saved.traces.begin()+1,saved.traces.end());f.traceStart=saved.traceStart;f.startSeconds=saved.start;f.endSeconds=saved.end;f.loopStart=saved.loopStart;f.loopEnd=saved.loopEnd;}
 else {auto sub=std::make_shared<SidFragmentSubslices>();if(index&&!sub->divide(index*2,f.startSeconds,f.endSeconds))return false;f.subslices=sub;}
 (*bank)[size_t(index)]={};f.division=index;f.divisionBank=bank;return true;
}
inline std::uint64_t fragmentCycle(const SidFragment& f,double seconds) noexcept {return std::uint64_t(std::llround(std::clamp(seconds-f.traceStart,0.,double(f.trace->cycles)/f.trace->initial.clock)*f.trace->initial.clock));}
// Restore the nearest source checkpoint and replay original writes up to (but
// not including) the boundary. Do this only on the editor thread, never RT.
inline SidTracePtr fragmentCropTrace(const SidTrace& t,std::uint64_t from,std::uint64_t to){
 if(from>=to||to>t.cycles)throw std::invalid_argument("Invalid fragment interval");
 auto out=std::make_shared<SidTrace>();out->initial=fragmentStateAt(t,from);out->cycles=to-from;out->authorPosition=t.authorPosition;
 for(auto it=std::lower_bound(t.events.begin(),t.events.end(),from,[](const auto& e,auto x){return e.cycle<x;});it!=t.events.end()&&it->cycle<to;++it)out->events.push_back({it->cycle-from,it->address,it->value});
 for(const auto& r:t.resets)if(r.cycle>from&&r.cycle<to)out->resets.push_back({r.cycle-from,r.state});return out;
}
inline SidTracePtr fragmentSilentTrace(const SidTrace& t,std::uint64_t cycles){auto out=std::make_shared<SidTrace>();auto chip=std::make_unique<SidRegisterSynth>();chip->prepare(t.initial.clock,t.initial.rate);chip->setModel(t.initial.model);chip->setFilterEngine(t.initial.filterEngine);out->initial=chip->snapshot();out->cycles=cycles;out->authorPosition=t.authorPosition;return out;}
inline SidTracePtr fragmentJoinTrace(const std::vector<SidTracePtr>& parts){
 if(parts.empty())throw std::invalid_argument("Empty fragment");auto out=std::make_shared<SidTrace>();out->initial=parts.front()->initial;out->authorPosition=parts.front()->authorPosition;
 for(const auto& part:parts){if(part->initial.clock!=out->initial.clock)throw std::invalid_argument("Different SID clocks");const auto at=out->cycles;if(at)out->resets.push_back({at,part->initial});for(const auto& e:part->events)out->events.push_back({at+e.cycle,e.address,e.value});for(const auto& r:part->resets)out->resets.push_back({at+r.cycle,r.state});out->cycles+=part->cycles;if(out->resets.size()>4096||out->events.size()>(SidTrace::maxBytes-1024)/10||out->cycles>std::uint64_t(out->initial.clock*3600.))throw std::length_error("Fragment size limit");}
 return out;
}
struct FragmentSubsliceClip {SidTraceSet traces;SidFragmentSubslice marker;double seconds=0.;};
inline FragmentSubsliceClip fragmentCopySubslice(const SidFragment& f){
 const auto* r=f.subslices->current();if(!f.trace||!r||r->start<f.startSeconds-1.e-9||r->end>f.endSeconds+1.e-9)throw std::invalid_argument("No completed subslice");
 FragmentSubsliceClip clip;const auto from=fragmentCycle(f,r->start),to=fragmentCycle(f,r->end);for(const auto& t:f.traces())clip.traces.push_back(fragmentCropTrace(*t,from,to));clip.seconds=double(to-from)/f.trace->initial.clock;clip.marker=*r;return clip;
}
inline SidFragmentSubslice fragmentCropMarker(const SidFragmentSubslice& r,double from,double to,double dest){
 auto out=r;const double span=r.end-r.start, a=std::clamp((from-r.start)/span,0.,1.),b=std::clamp((to-r.start)/span,0.,1.);
 for(auto& lane:out.lanes){const auto old=lane;lane.start=fragmentSubsliceLaneValue(old,a);lane.end=fragmentSubsliceLaneValue(old,b);lane.curveFrom=old.curveFrom+(old.curveTo-old.curveFrom)*a;lane.curveTo=old.curveFrom+(old.curveTo-old.curveFrom)*b;}
 out.start=dest;out.end=dest+(to-from);if(out.loopStart>=0.)out.loopStart=dest+std::clamp(out.loopStart,from,to)-from;if(out.loopEnd>=0.)out.loopEnd=dest+std::clamp(out.loopEnd,from,to)-from;return out;
}
// replace [from,to) with silence, clipboard traces, or nothing. The backing
// material outside the active fragment remains available after the edit.
inline bool fragmentReplaceRange(SidFragment& f,double from,double to,const FragmentSubsliceClip* insert,bool silence){
 if(!f.trace||from<f.startSeconds-1.e-8||to>f.endSeconds+1.e-8||to<from)return false;
 const auto a=fragmentCycle(f,from),b=fragmentCycle(f,to);const double clock=f.trace->initial.clock;
 if(insert&&(insert->traces.size()!=f.chipCount()||insert->traces.empty()||!insert->traces.front()||insert->traces.front()->initial.clock!=clock))return false;
 const auto add=silence?b-a:insert?insert->traces.front()->cycles:0;
 if(insert)for(const auto& t:insert->traces)if(!t||t->cycles!=add||t->initial.clock!=clock)return false;
 if(a==b&&!add)return false;const double duration=silence?to-from:double(add)/clock;
 const double delta=duration-(to-from),cycleDelta=(double(add)-double(b-a))/clock;
 if(f.endSeconds+cycleDelta-f.startSeconds<.001-1.e-9||f.traceEnd()+cycleDelta>3600.)return false;
 auto markers=std::make_shared<SidFragmentSubslices>();
 const auto append=[&](const SidFragmentSubslice& r,double x,double y,double dest){if(y-x>=.001-1.e-9)markers->regions.push_back(fragmentCropMarker(r,x,y,dest));};
 for(const auto& r:f.subslices->regions)if(r.start<from){const auto end=std::min(r.end,from);append(r,r.start,end,r.start);}
 if(add){markers->selected=int(markers->regions.size());if(insert){auto r=fragmentCropMarker(insert->marker,insert->marker.start,insert->marker.end,from);r.end=from+duration;markers->regions.push_back(std::move(r));}else markers->regions.push_back({from,from+duration});}
 for(const auto& r:f.subslices->regions)if(r.end>to){const auto begin=std::max(r.start,to);append(r,begin,r.end,begin+delta);}
 if(markers->regions.size()>SidFragmentSubslices::capacity)return false;
 if(!add){const auto it=std::lower_bound(markers->regions.begin(),markers->regions.end(),from,[](const auto& r,double x){return r.start<x-1.e-8;});markers->selected=std::min(int(it-markers->regions.begin()),int(markers->regions.size())-1);}
 SidTraceSet result;size_t bytes=0;const auto traces=f.traces();for(size_t c=0;c<traces.size();++c){const auto& t=*traces[c];std::vector<SidTracePtr> parts;
  if(a)parts.push_back(fragmentCropTrace(t,0,a));if(silence&&add)parts.push_back(fragmentSilentTrace(t,add));else if(insert)parts.push_back(insert->traces[c]);if(b<t.cycles)parts.push_back(fragmentCropTrace(t,b,t.cycles));
  auto joined=fragmentJoinTrace(parts);const auto n=encodeSidTrace(*joined).size();if(n>SidTrace::maxBytes-bytes)return false;bytes+=n;result.push_back(std::move(joined));}
 // Adjust saved loop markers along with the edited content, not the MIDI pitch.
 const auto shift=[&](double v){if(v<0.||v<from)return v;if(v>=to)return v+delta;return from;};f.loopStart=shift(f.loopStart);f.loopEnd=shift(f.loopEnd);
 f.trace=result.front();f.extraTraces.assign(result.begin()+1,result.end());f.endSeconds=std::min(f.endSeconds+cycleDelta,f.traceEnd());
 for(auto& r:markers->regions){if(r.end>f.endSeconds&&r.end-f.endSeconds<2./clock)r.end=f.endSeconds;}
 f.subslices=markers;return true;
}
inline bool fragmentMoveSubslice(SidFragment& f,int direction){
 if(!f.trace||!f.subslices->current()||(direction!=1&&direction!=-1))return false;
 const int i=f.subslices->selected+direction;
 if(i<0||i>=int(f.subslices->regions.size()))return false;
 const auto& r=*f.subslices->current();const auto& neighbor=f.subslices->regions[size_t(i)];
 const double start=r.start,end=r.end;
 const double dest=direction<0?neighbor.start:neighbor.end-(end-start);
 auto clip=fragmentCopySubslice(f);auto edited=std::make_unique<SidFragment>(f);
 if(!fragmentReplaceRange(*edited,start,end,nullptr,false))return false;
 if(!fragmentReplaceRange(*edited,std::clamp(dest,edited->startSeconds,edited->endSeconds),std::clamp(dest,edited->startSeconds,edited->endSeconds),&clip,false))return false;
 f=std::move(*edited);return true;
}
}
