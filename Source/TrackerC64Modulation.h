// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// Offline discovery: shared exact phase tables, with literal exceptions.
// Nothing is inferred about the meaning of Gate/TEST/ADSR writes.
namespace biscot::c64tracker::nativePhrase {
inline std::optional<Generated> discoverModulation(const NativeResolvedInput& in,NativeResolvedInput& encoded,const DeepCompileOptions* work=nullptr,unsigned maxPeriod=256){
 if(in.frames.size()<64||in.frames.size()>50000)return {};
 auto sections=in.sections;if(sections.empty())sections.push_back({unsigned(in.frames.size()),1});
 if(sections.size()>254)return {};
 std::vector<unsigned> regs;
 for(unsigned chip=0;chip<(in.config.dual?2u:1u);++chip){
  for(unsigned voice=0;voice<3;++voice)for(unsigned pair:{2u,3u})regs.push_back(chip*32+voice*7+pair);
  regs.push_back(chip*32+21);regs.push_back(chip*32+22);
 }
 // Each stored section owns a local phase; resetting on the exact order
 // transition also supports repeated sections and nonzero loop targets.
 using Events=std::vector<std::pair<unsigned,uint8_t>>;
 struct Choice{unsigned period=1;std::vector<Bytes> table;std::vector<unsigned> matches;};
 std::vector<Choice> choices;unsigned begin=0;
 for(auto sec:sections){
  if(work)work->update(0);
  if(sec.end<=begin||sec.end>in.frames.size())return {};
  const unsigned length=sec.end-begin;
  std::vector<Events> events(regs.size());
  for(unsigned t=begin;t<sec.end;++t)for(auto w:in.frames[t]){
   auto found=std::find(regs.begin(),regs.end(),w.reg);if(found!=regs.end())events[found-regs.begin()].emplace_back(t-begin,w.value);
  }
  Choice best;best.table.resize(regs.size());best.matches.resize(regs.size());int64_t bestScore=0;
  // Bounded voting for each phase. A write that disagrees stays literal.
  // Never synthesize a write in a previously empty frame.
  for(unsigned period=1;period<=std::min(std::min(maxPeriod,1024u),length/2);++period){
   if(work&&(period&15u)==0)work->update(0);
   Choice c{period,std::vector<Bytes>(regs.size()),std::vector<unsigned>(regs.size())};
   int64_t score=0;std::set<Bytes> shared;
   for(unsigned r=0;r<regs.size();++r){
    const auto& e=events[r];if(e.size()<std::max(24u,period/2))continue;
    std::vector<std::array<unsigned,256>> count(period);
    Bytes table(period);std::vector<unsigned> top(period);unsigned matches=0;
    for(auto [t,v]:e){auto phase=t%period;auto n=++count[phase][v];if(n>top[phase]||(n==top[phase]&&v<table[phase])){top[phase]=n;table[phase]=v;}}
    for(auto n:top)matches+=n;
    // A fixed value is already cheap in the ordinary template dictionary.
    if(std::all_of(table.begin(),table.end(),[&](uint8_t b){return b==table.front();}))continue;
    if(matches*100<e.size()*78||matches<period/2+24)continue;
    const bool fresh=shared.insert(table).second;
    const auto benefit=int64_t(matches)-(fresh?int64_t(period)+24:8);if(benefit<=0){if(fresh)shared.erase(table);continue;}score+=benefit;
    c.matches[r]=matches;c.table[r]=std::move(table);
   }
   if(score>bestScore){bestScore=score;best=std::move(c);}
  }
  choices.push_back(std::move(best));begin=sec.end;
 }
 if(begin!=in.frames.size())return {};
 Generated g;g.source.fill(-1);g.tables.resize(sections.size());for(auto& c:choices)g.periods.push_back(c.period);
 // Merge sources only if all their active tables agree. Two PWM operators
 // can therefore load the same one-byte value without duplicate tables.
 std::vector<unsigned> representatives;
 for(unsigned r=0;r<regs.size();++r){
  if(std::none_of(choices.begin(),choices.end(),[&](const Choice& c){return !c.table[r].empty();}))continue;
  int id=-1;
  for(unsigned k=0;k<representatives.size();++k){
   bool compatible=true;for(unsigned s=0;s<choices.size();++s){auto& a=g.tables[s][k];auto& b=choices[s].table[r];if(!a.empty()&&!b.empty()&&a!=b){compatible=false;break;}}
   if(compatible){id=int(k);break;}
  }
  if(id<0){id=int(representatives.size());representatives.push_back(r);for(auto& t:g.tables)t.emplace_back();}
  g.source[regs[r]]=id;
  for(unsigned s=0;s<choices.size();++s)if(g.tables[s][id].empty())g.tables[s][id]=choices[s].table[r];
 }
 if(representatives.empty())return {};
 for(unsigned s=0;s<choices.size();++s)for(auto& t:g.tables[s])if(t.empty())t.resize(g.periods[s],0);
 encoded=in;begin=0;unsigned replacements=0;
 for(unsigned s=0;s<sections.size();++s){
  for(unsigned t=begin;t<sections[s].end;++t)for(auto& w:encoded.frames[t]){
   if(w.reg>=g.source.size())continue;int id=g.source[w.reg];
   if(id>=0&&g.tables[s][id][(t-begin)%g.periods[s]]==w.value){
    w.reg=uint8_t(w.reg+64);w.value=0;++replacements;
   }
  }
  begin=sections[s].end;
 }
 if(replacements<128)return {};
 g.replacements=replacements;return g;
}
} // namespace
