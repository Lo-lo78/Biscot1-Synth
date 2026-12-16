// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "TrackerSongBank.h"
#include "TrackerPatternAutomation.h"
namespace biscot::c64tracker {
// Transpose is additive and independent of OP Pitch. Use a private key beyond
// the native synth indices (never a register or a host parameter ID).
inline constexpr int songTransposeKey=trackerSynthSlots;
using SongAutomationRows=std::vector<std::vector<TrackerAutomatedParameter>>;
inline bool continuousTranspose(const TrackerSong& song,int lane){
 // Keep the old per-clip Transpose behavior for unmodified legacy Songs.
 for(const auto& [row,step]:song.lanes[lane])if(row<song.laneLengths[lane]&&step.contains(3)&&
  (!step.contains(1)||step.contains(songCellOffset+4)||step.contains(songCellOffset+3)))return true;
 return false;
}
inline SongAutomationRows compileSongAutomation(const TrackerSong& song,int lane){
 const int n=std::clamp(song.laneLengths[lane],1,4096);SongAutomationRows rows(n);
 const bool transpose=continuousTranspose(song,lane);
 struct Point{TrackerAutomatedParameter a;bool inherited;};
 std::map<int,std::vector<Point>> tracks;
 for(const auto& [row,step]:song.lanes[lane]){
  if(row<0||row>=n)continue;TrackerCurveContext ctx;
  for(int id:step.order){
   const auto* def=songCell(id);
   if(def&&def->synthIndex==0){trackerUpdateContext(ctx,{def->id,step.values[id]});continue;}
   const int key=id==3&&transpose?songTransposeKey:def?def->synthIndex:0;
   if(key<=0)continue;
   auto& points=tracks[key];TrackerAutomatedParameter a;
   a.synthIndex=key;a.sourceStep=a.targetStep=row;a.from=step.values[id];
   if(ctx.inherit&&!points.empty()){
    const auto it=std::find_if(points.rbegin(),points.rend(),[](const Point& p){return !p.inherited;});
    a.from=it==points.rend()?points.back().a.from:it->a.from;
   }
   a.to=a.from;a.curve=ctx.curve;a.resolution=ctx.resolution;a.ratio=ctx.ratio;
   points.push_back({a,ctx.inherit});
  }
 }
 for(auto& [key,points]:tracks){
  int next=-1;
  for(int i=int(points.size())-1;i>=0;--i){auto& p=points[i];
   if(next>=0&&std::abs(p.a.curve)>1e-9){p.a.targetStep=points[next].a.sourceStep;p.a.to=points[next].a.from;}
   if(!p.inherited)next=i;
  }
  // Only keyframes are stored; the renderer carries the latest point across
  // empty rows. No dense per-frame parameter matrix is needed.
  for(auto& p:points)rows[p.a.sourceStep].push_back(p.a);
 }
 return rows;
}
struct SongAutomationEvent {double at=0,end=0;int row=0;const std::vector<TrackerAutomatedParameter>* points=nullptr;};
struct SongAutomationState {
 std::map<int,TrackerAutomatedParameter> active;
 size_t next=0;const SongAutomationEvent* current=nullptr;
 double transpose=0;
 void advance(const std::vector<SongAutomationEvent>& events,double tick){
  while(next<events.size()&&events[next].at<=tick+1.e-8){
   current=&events[next++];if(current->row==0)active.clear();
   if(current->points)for(const auto& a:*current->points)active[a.synthIndex]=a;
  }
  transpose=value(songTransposeKey,tick,0.);
 }
 double value(int id,double tick,double fallback)const{
  const auto it=active.find(id);if(it==active.end()||!current)return fallback;
  const auto& a=it->second;if(!a.active())return a.from;
  if(current->row>=a.targetStep)return a.to;
  const double fraction=std::clamp((tick-current->at)/std::max(1.e-9,current->end-current->at),0.,1.);
  const int seg=std::clamp(int(fraction*a.segments()),0,a.segments());
  return trackerCurveEventValue(a,current->row,seg);
 }
 template<class Values> void apply(Values& v,double tick)const{
  for(const auto& [id,a]:active)if(id<songTransposeKey)v[size_t(id)]=value(id,tick,v[size_t(id)]);
 }
};
}
