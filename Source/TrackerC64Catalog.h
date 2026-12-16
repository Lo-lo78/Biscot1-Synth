// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "TrackerParameterCatalog.h"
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
// Song cells use their own namespace; the old Song IDs are immutable.
inline constexpr int songCellOffset=10000;
inline const TrackerParam* songCell(int id){
 if(id<songCellOffset)return nullptr;
 const int patternId=id-songCellOffset;
 const auto* p=parameter(patternId);
 return p&&(p->synthIndex>0||patternId==3||patternId==4||patternId==8||patternId==9)?p:nullptr;
}
}
