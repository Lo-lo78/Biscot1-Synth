// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// Two independent chronological streams, sharing exact packet/native code and phase generators.
// Keep prefix in canonical lane order; any descending group and all subsequent writes
// belong to a final tail stream. No reordering, even for interleaved Gate/TEST.
namespace biscot::c64tracker::nativeLane {
using namespace nativePhrase;
struct Multi {
 std::vector<Plan> lane;
 std::vector<Bytes> packets;
 std::vector<std::vector<Bytes>> blocks;
 unsigned base=1;std::set<unsigned> forceNative;std::vector<unsigned> voiceBase;bool argumentAliases=false;bool nibbleArguments=false;
};
// A lane can be identical even when another operator changes. Rank packet
// and phrase dictionaries using each distinct lane section once, then remap
// its immutable order back to the full arrangement. Repeat counts therefore
// cannot perturb dictionary selection.
inline Plan planUniqueLaneSections(const NativeResolvedInput& in,const DeepCompileOptions* work,unsigned dense,unsigned reserved,unsigned grain=0){
 NativeResolvedInput unique=in;unique.frames.clear();unique.sections.clear();unique.sourceSpans.clear();unique.loopSection=-1;
 std::map<Bytes,unsigned> pool;std::vector<std::vector<unsigned>> refs;unsigned begin=0;
 for(auto sec:in.sections){
  if(sec.end<=begin||sec.end>in.frames.size())throw std::invalid_argument("Invalid lane section");
  refs.emplace_back();
  while(begin<sec.end){
   const auto end=grain?std::min(sec.end,begin+grain):sec.end;
   Bytes key;for(unsigned t=begin;t<end;++t){const auto& f=in.frames[t];if(f.size()>126)throw std::invalid_argument("Lane frame write limit");key.push_back(uint8_t(f.size()));for(auto w:f){key.push_back(w.reg);key.push_back(w.value);}}
   auto [it,fresh]=pool.emplace(std::move(key),unsigned(unique.sections.size()));refs.back().push_back(it->second);
   if(fresh){unique.frames.insert(unique.frames.end(),in.frames.begin()+begin,in.frames.begin()+end);unique.sections.push_back({unsigned(unique.frames.size()),1});}
   begin=end;
  }
 }
 if(begin!=in.frames.size()||unique.sections.empty())throw std::invalid_argument("Lane coverage");
 auto p=plan(unique,work,true,true,true,dense,reserved,true);
 auto orders=std::move(p.orders);p.orders.clear();for(const auto& row:refs){
  p.orders.emplace_back();auto& dst=p.orders.back();
  for(auto r:row)for(auto order:orders.at(r)){
   if(!dst.empty()&&dst.back().block==order.block&&dst.back().repeat+order.repeat<=255)dst.back().repeat+=order.repeat;
   else dst.push_back(order);
  }
 }
 p.sections=in.sections;p.loop=in.loopSection<0?255u:unsigned(in.loopSection);return p;
}
inline Multi make(const NativeResolvedInput& encoded,unsigned dense=18,unsigned groups=5,const std::set<unsigned>& hot={},unsigned literalNative=0,unsigned cut=1,const DeepCompileOptions* work=nullptr,bool operatorGroups=false,unsigned reservedFullPackets=8,bool uniqueSections=false,unsigned uniqueGrain=0,bool relativeRegisters=false){
 if(encoded.config.dual)throw std::invalid_argument("Single SID lane compiler");
 auto group=[](unsigned r){if(r>=64)r-=64;return std::min(r/7,3u);};
 if(operatorGroups){bool filter=false,tail=false;for(const auto& f:encoded.frames){unsigned last=0;for(auto w:f){const auto g=group(w.reg);filter|=g==3;tail|=g<last;last=std::max(last,g);}}groups=tail?5:filter?4:3;}
 if(relativeRegisters&&(!operatorGroups||dense||!hot.empty()||literalNative))throw std::invalid_argument("Relative lanes require pure operator streams");
 Multi m;if(relativeRegisters){m.voiceBase.resize(groups);for(unsigned l=0;l<std::min(3u,groups);++l)m.voiceBase[l]=7*l;}
 std::vector<NativeResolvedInput> inputs(groups,encoded);
 for(auto& x:inputs)for(auto& f:x.frames)f.clear();
 for(unsigned t=0;t<encoded.frames.size();++t){
  auto& f=encoded.frames[t];unsigned last=0;
  if((dense&&f.size()>=dense)||hot.count(t)){inputs[0].frames[t]=f;continue;}
  for(auto w:f){unsigned g=group(w.reg);if(!operatorGroups){if(groups==1)g=0;else if(groups==2)g=g<cut?0:1;else if(groups==3)g=g==0?0:1;else if(groups==4)g=g<=1?0:g-1;}
   if(g<last)g=groups-1;
   last=g;if(relativeRegisters){
    if(w.reg>=64)throw std::invalid_argument("Relative generated lane");
    if(w.reg<m.voiceBase[g])throw std::invalid_argument("Relative lane register");
    w.reg=uint8_t(w.reg-m.voiceBase[g]);
   }
   inputs[g].frames[t].push_back(w);
  }
 }
 for(auto& x:inputs){auto p=uniqueSections?planUniqueLaneSections(x,work,dense,reservedFullPackets,uniqueGrain):plan(x,work,true,true,true,dense,reservedFullPackets,true);m.base=std::max(m.base,p.shortWaitBase);m.lane.push_back(std::move(p));}
 std::map<Bytes,unsigned> pool;
 for(auto& p:m.lane){
  std::vector<unsigned> remap;
  for(auto& x:p.packets){auto [it,fresh]=pool.emplace(x,unsigned(m.packets.size()));if(fresh)m.packets.push_back(x);remap.push_back(it->second);}
  m.blocks.emplace_back();
  for(auto& b:p.blocks){Bytes out;for(unsigned i=0;i<b.size();){auto op=b[i++];if(op==127){out.push_back(op);break;}if(!op){out.insert(out.end(),{0,b.at(i++)});continue;}
   int id=p.packetId(op);
   if(id>=0){unsigned n=remap[id];if(n>=128+127-m.base)throw std::invalid_argument("lane combined dictionary full");out.push_back(uint8_t(n<128?128+n:m.base+n-128));unsigned args=packetArgs(p.packets[id]);out.insert(out.end(),b.begin()+i,b.begin()+i+args);i+=args;}
   else{if(literalNative&&op>=literalNative){Bytes p{op};p.insert(p.end(),b.begin()+i,b.begin()+i+2*op);auto [it,fresh]=pool.emplace(p,unsigned(m.packets.size()));if(fresh)m.packets.push_back(std::move(p));unsigned n=it->second;if(n>=128+127-m.base)throw std::invalid_argument("lane combined dictionary full");m.forceNative.insert(n);out.push_back(uint8_t(n<128?128+n:m.base+n-128));}else{out.push_back(op);out.insert(out.end(),b.begin()+i,b.begin()+i+2*op);}i+=2*op;}
  }m.blocks.back().push_back(std::move(out));}
 }
 return m;
}
// Exact modular triangle. Fit a Q8 increment and fraction to the rising
// half, verify the symmetric descending half, then reconstruct initial state.
// Only selected when every section of one generator is constant or fits.
struct Triangle {unsigned value=0,inc=0,count=1,half=1,down=0;};
inline std::optional<Triangle> fitTriangle(const Bytes& data){
 if(data.empty())return {};
 if(std::all_of(data.begin(),data.end(),[&](auto v){return v==data[0];}))return Triangle{unsigned(data[0])<<8,0,1,1,0};
 unsigned period=unsigned(data.size());for(unsigned n=2;n<period;++n)if(period%n==0){bool eq=true;for(unsigned i=n;i<period&&eq;++i)eq=data[i]==data[i%n];if(eq){period=n;break;}}
 if(period%2||period/2>255)return {};unsigned half=period/2;
 auto delta=[&](unsigned i){return int(int8_t(data[(i+1)%period]-data[i%period]));};
 unsigned trough=period;for(unsigned i=0;i<period;++i)if(delta(i)>0&&delta((i+period-1)%period)<0){trough=i;break;}
 if(trough==period)return {};
 std::vector<unsigned> ramp(half+1);
 for(unsigned i=0;i<half;++i){int d=delta((trough+i)%period);if(d<=0)return {};ramp[i+1]=ramp[i]+unsigned(d);}
 for(unsigned i=0;i<=half;++i)if(data[(trough+i)%period]!=data[(trough+period-i)%period])return {};
 unsigned approx=ramp.back()*256/half;
 for(unsigned inc=approx>256?approx-256:1;inc<=std::min(32767u,approx+256);++inc){
  int lo=0,hi=255;for(unsigned i=0;i<=half;++i){lo=std::max(lo,int(ramp[i]*256)-int(i*inc));hi=std::min(hi,int(ramp[i]*256+255)-int(i*inc));}
  if(lo>hi)continue;unsigned pos=(period-trough)%period;bool down=pos>=half;unsigned dist=down?period-pos:pos;
  Triangle t{((unsigned(data[trough])<<8)+unsigned(lo)+dist*inc)&65535u,inc,down?period-pos:half-pos,half,unsigned(down)};
  unsigned value=t.value,count=t.count;bool dir=t.down;bool exact=true;
  for(unsigned i=0;i<data.size();++i){if((value>>8)!=data[i]){exact=false;break;}value=(dir?value-inc:value+inc)&65535u;if(--count==0){count=half;dir=!dir;}}
  if(exact&&value==t.value&&count==t.count&&dir==bool(t.down))return t;
 }return {};
}
// A variable operand equal to the last variable operand need not be
// stored twice. This is especially useful for two synchronous PWM voices.
// The actual bus writes (including their order) are unchanged.
inline unsigned lanePacketArgs(const Multi& m,unsigned id){
 const auto& p=m.packets.at(id);
 if(!m.argumentAliases&&!m.nibbleArguments)return packetArgs(p);
 if(!(p[0]&128))return 0;
 unsigned at=1,count=0;
 for(unsigned j=0;j<(p[0]&127);++j){auto reg=p.at(at++);if(reg&128)++at;else if((reg&96)==0||(reg&96)==32)++count;}
 return count;
}
inline Multi shareArguments(Multi m){
 if(!m.forceNative.empty())throw std::invalid_argument("Alias packet mode");
 std::vector<std::vector<bool>> equal(m.packets.size());std::vector<unsigned> seen(m.packets.size());
 for(unsigned i=0;i<m.packets.size();++i){auto& p=m.packets[i];if(p[0]&128){unsigned count=packetArgs(p);equal[i].assign(count,true);if(count)equal[i][0]=false;}}
 auto walk=[&](const Bytes& b,auto&& token){
  for(unsigned at=0;at<b.size();){unsigned begin=at,op=b.at(at++);int id=-1;
   if(op==127){token(begin,at,id);break;}
   if(op==0)++at;
   else if(op>=128||op>=m.base){id=int(op>=128?op-128:128+op-m.base);at+=packetArgs(m.packets.at(id));}
   else at+=2*op;
   if(at>b.size())throw std::invalid_argument("Alias token bounds");token(begin,at,id);
  }
 };
 for(auto& row:m.blocks)for(auto& b:row)walk(b,[&](unsigned begin,unsigned end,int id){
  if(id<0||equal[id].empty())return;++seen[id];
  for(unsigned j=1;j<end-begin-1;++j)equal[id][j]=equal[id][j]&&(b[begin+j]==b[begin+j+1]);
 });
 bool any=false;for(unsigned i=0;i<equal.size();++i)if(seen[i]<2)std::fill(equal[i].begin(),equal[i].end(),false);
 for(auto& row:m.blocks)for(auto& b:row){Bytes out;walk(b,[&](unsigned begin,unsigned end,int id){
  if(id<0||equal[id].empty()){out.insert(out.end(),b.begin()+begin,b.begin()+end);return;}
  out.push_back(b[begin]);for(unsigned j=0;j<end-begin-1;++j)if(!equal[id][j])out.push_back(b[begin+1+j]);else any=true;
 });b=std::move(out);}
 if(!any)throw std::invalid_argument("No identical packet operands");
 for(unsigned i=0;i<m.packets.size();++i)if(!equal[i].empty()){
  auto& p=m.packets[i];unsigned at=1,arg=0;
  for(unsigned j=0;j<(p[0]&127);++j){auto& reg=p.at(at++);if(reg&128)++at;else if(equal[i].at(arg++))reg|=64;}
 }
 m.argumentAliases=true;return m;
}
// Two independent 0..15 operands in a template can share one byte.
// This is lossless: first operand is the low nibble, second the high nibble.
inline Multi packNibbleArguments(Multi m){
 if(!m.forceNative.empty()||m.nibbleArguments)throw std::invalid_argument("Nibble packet mode");
 std::vector<std::vector<bool>> small(m.packets.size());std::vector<unsigned> seen(m.packets.size());
 for(unsigned i=0;i<m.packets.size();++i)small[i].assign(lanePacketArgs(m,i),true);
 auto walk=[&](const Bytes& b,auto&& token){
  for(unsigned at=0;at<b.size();){unsigned begin=at,op=b.at(at++);int id=-1;
   if(op==127){token(begin,at,id);break;}
   if(op==0)++at;
   else if(op>=128||op>=m.base){id=int(op>=128?op-128:128+op-m.base);at+=lanePacketArgs(m,id);}
   else at+=2*op;
   if(at>b.size())throw std::invalid_argument("Nibble token bounds");token(begin,at,id);
  }
 };
 for(auto& row:m.blocks)for(auto& b:row)walk(b,[&](unsigned begin,unsigned end,int id){
  if(id<0||small[id].empty())return;++seen[id];for(unsigned j=0;j<end-begin-1;++j)small[id][j]=small[id][j]&&b[begin+1+j]<16;
 });
 std::vector<std::vector<int>> pairs(m.packets.size());bool any=false;
 for(unsigned i=0;i<pairs.size();++i){auto& row=pairs[i];row.assign(small[i].size(),-1);if(seen[i]<2)continue;
  int prev=-1;for(unsigned j=0;j<row.size();++j)if(small[i][j]){if(prev<0)prev=int(j);else{row[prev]=int(j);row[j]=-2;prev=-1;any=true;}}
 }
 if(!any)throw std::invalid_argument("No nibble argument pairs");
 for(auto& row:m.blocks)for(auto& b:row){Bytes out;walk(b,[&](unsigned begin,unsigned end,int id){
  if(id<0||pairs[id].empty()){out.insert(out.end(),b.begin()+begin,b.begin()+end);return;}
  out.push_back(b[begin]);for(unsigned j=0;j<end-begin-1;++j){int k=pairs[id][j];if(k==-2)continue;unsigned v=b[begin+1+j];if(k>=0)v|=unsigned(b[begin+1+k])<<4;out.push_back(uint8_t(v));}
 });b=std::move(out);}
 for(unsigned i=0;i<m.packets.size();++i)if(!pairs[i].empty()){
  auto& p=m.packets[i];unsigned at=1,arg=0;
  for(unsigned j=0;j<(p[0]&127);++j){auto& reg=p.at(at++);if(reg&128)++at;else if(!(reg&64)){int k=pairs[i].at(arg++);if(k>=0)reg|=32;else if(k==-2)reg|=96;}}
 }
 m.nibbleArguments=true;return m;
}
// Offline dictionary of exact token sequences. A macro is a sequence of
// complete ticks (including WAITs), never a fragment of a SID write.
// Calls use 125,index or 126,index,count; 127 returns to the caller.
struct MacroPack {std::vector<std::vector<Bytes>> blocks;std::vector<Bytes> dictionary;};
inline MacroPack packMacros(const Multi& m,unsigned maxTokens=32,const DeepCompileOptions* work=nullptr){
 if(m.base>125||m.packets.size()>128+125-m.base)throw std::invalid_argument("No spare macro opcodes");
 MacroPack out;out.blocks=m.blocks;
 std::map<Bytes,unsigned> unique;std::vector<Bytes> bodies;
 std::vector<std::vector<unsigned>> remap;
 for(const auto& lane:m.blocks){remap.emplace_back();for(const auto& b:lane){
  auto [it,fresh]=unique.emplace(b,unsigned(bodies.size()));if(fresh)bodies.push_back(b);remap.back().push_back(it->second);
 }}
 std::map<Bytes,unsigned> tokenIds;std::vector<Bytes> tokens;
 std::vector<std::vector<unsigned>> rows;
 size_t total=0;
 for(const auto& b:bodies){rows.emplace_back();auto& row=rows.back();unsigned at=0;
  while(at<b.size()){
   const unsigned begin=at,op=b.at(at++);
   if(op==127){if(at!=b.size())throw std::invalid_argument("Macro block trailer");break;}
   if(op==0)++at;
   else if(op>=128||op>=m.base){const unsigned id=op>=128?op-128:128+op-m.base;at+=lanePacketArgs(m,id);}
   else at+=2*op;
   if(at>b.size())throw std::invalid_argument("Macro token bounds");
   Bytes btoken(b.begin()+begin,b.begin()+at);auto [it,fresh]=tokenIds.emplace(btoken,unsigned(tokens.size()));if(fresh)tokens.push_back(std::move(btoken));row.push_back(it->second);++total;
  }
 }
 if(total>16000||maxTokens>32)throw std::invalid_argument("Macro search limit");
 struct Hit{unsigned row,at;};
 struct Candidate{std::vector<Hit> hits;unsigned bytes=0;};
 std::map<std::vector<unsigned>,Candidate> hist;
 for(unsigned r=0;r<rows.size();++r){
  if(work&&(r&15u)==0)work->update(45);
  const auto& row=rows[r];
  for(unsigned at=0;at<row.size();++at){std::vector<unsigned> key;unsigned nbytes=0;
   for(unsigned len=1;len<=maxTokens&&at+len<=row.size();++len){
    unsigned id=row[at+len-1];key.push_back(id);nbytes+=unsigned(tokens[id].size());
    if(nbytes<4)continue;if(nbytes>255)break;
    auto& c=hist[key];c.bytes=nbytes;c.hits.push_back({r,at});
   }
  }
 }
 struct Ranked{const std::vector<unsigned>* key;const Candidate* c;int saving;};
 std::vector<Ranked> ranked;
 for(auto& [key,c]:hist){
  // Score non-overlapping occurrences and counter runs, not merely the
  // raw hit count (which overvalues shifted copies of a periodic phrase).
  unsigned len=unsigned(key.size()),last=~0u,end=0,n=0,run=0,refBytes=0;
  auto finish=[&](){if(run)refBytes+=run==1?2:3;run=0;};
  for(auto h:c.hits){if(h.row==last&&h.at<end)continue;if(h.row==last&&h.at==end&&run<255)++run;else{finish();run=1;}last=h.row;end=h.at+len;++n;}
  finish();int saving=int(n*c.bytes)-int(refBytes+c.bytes+3);
  if(saving>0)ranked.push_back({&key,&c,saving});
 }
 std::sort(ranked.begin(),ranked.end(),[](auto a,auto b){return a.saving!=b.saving?a.saving>b.saving:*a.key<*b.key;});
 // Select exact non-overlapping occurrences, accounting for repeat runs.
 std::vector<std::vector<int>> used;for(auto& row:rows)used.emplace_back(row.size(),-1);
 std::vector<unsigned> lengths;
 for(const auto& rank:ranked){
  if(out.dictionary.size()>=256)break;
  const auto& c=*rank.c;const unsigned len=unsigned(rank.key->size());
  std::vector<Hit> free;unsigned last=~0u,end=0;
  for(auto h:c.hits){if(h.row==last&&h.at<end)continue;const auto& u=used[h.row];if(std::any_of(u.begin()+h.at,u.begin()+h.at+len,[](int n){return n>=0;}))continue;free.push_back(h);last=h.row;end=h.at+len;}
  if(free.empty())continue;
  unsigned refBytes=0;
  for(unsigned i=0;i<free.size();){unsigned n=1;while(i+n<free.size()&&n<255&&free[i+n].row==free[i].row&&free[i+n].at==free[i].at+n*len)++n;refBytes+=n==1?2:3;i+=n;}
  if(uint64_t(free.size())*c.bytes<=uint64_t(refBytes)+c.bytes+3)continue;
  unsigned id=unsigned(out.dictionary.size());lengths.push_back(len);Bytes dict;
  for(auto tok:*rank.key)dict.insert(dict.end(),tokens[tok].begin(),tokens[tok].end());dict.push_back(127);out.dictionary.push_back(std::move(dict));
  for(auto h:free)std::fill_n(used[h.row].begin()+h.at,len,int(id));
 }
 std::vector<Bytes> encoded;
 for(unsigned r=0;r<rows.size();++r){Bytes b;for(unsigned at=0;at<rows[r].size();){
  int id=used[r][at];if(id<0){const auto& t=tokens[rows[r][at++]];b.insert(b.end(),t.begin(),t.end());continue;}
  const unsigned len=lengths[id];unsigned n=1;
  while(n<255&&at+n*len<rows[r].size()&&used[r][at+n*len]==id)++n;
  if(n==1)b.insert(b.end(),{125,uint8_t(id)});else b.insert(b.end(),{126,uint8_t(id),uint8_t(n)});
  at+=n*len;
 }b.push_back(127);encoded.push_back(std::move(b));}
 for(unsigned l=0;l<remap.size();++l)for(unsigned j=0;j<remap[l].size();++j)out.blocks[l][j]=encoded[remap[l][j]];
 return out;
}
inline Program emit(const NativeResolvedInput& in,const Multi& m,const Generated& gen,unsigned pad=0,unsigned nativeThreshold=0,bool math=false,bool nibble=false,bool delta=false,bool overlapPacking=false,const DeepCompileOptions* work=nullptr,unsigned macroTokens=0,bool shortWait=false,bool compactOrder=false){
 std::optional<MacroPack> macros;
 if(macroTokens){macros=packMacros(m,macroTokens,work);if(macros->dictionary.empty())throw std::invalid_argument("No profitable macro");}
 // Free packet opcodes represent the most common waits directly. The
 // values are ranked by frequency, not limited to consecutive durations.
 const unsigned highStart=128+std::min<unsigned>(128,m.packets.size());
 const unsigned lowStart=m.base+(m.packets.size()>128?unsigned(m.packets.size()-128):0);
 const unsigned lowEnd=macros?125:127;
 std::vector<unsigned> waitCodes;std::array<int,256> waitOp;waitOp.fill(-1);
 std::array<unsigned,256> waitCounts{};
 auto walk=[&](const Bytes& b,auto&& token){
  for(unsigned at=0;at<b.size();){unsigned begin=at,op=b.at(at++);
   if(op==127){token(begin,at,op);break;}
   if(macros&&(op==125||op==126))at+=op==125?1:2;
   else if(op==0)++at;
   else if(op>=128||op>=m.base){const unsigned id=op>=128?op-128:128+op-m.base;at+=lanePacketArgs(m,id);}
   else at+=2*op;
   if(at>b.size())throw std::invalid_argument("Token packing bounds");token(begin,at,op);
  }
 };
 auto encodedBlocks=macros?macros->blocks:m.blocks;
 if(shortWait){
  std::set<Bytes> unique;for(auto& group:encodedBlocks)for(auto& b:group)unique.insert(b);
  if(macros)for(auto& b:macros->dictionary)unique.insert(b);
  for(auto& b:unique)walk(b,[&](unsigned begin,unsigned,unsigned op){if(!op)++waitCounts[b[begin+1]];});
  // Use one contiguous unused region, so no additional dispatch table.
  const unsigned roomHi=256-highStart,roomLo=lowEnd>lowStart?lowEnd-lowStart:0;
  bool useHigh=roomHi>=roomLo;unsigned room=useHigh?roomHi:roomLo,start=useHigh?highStart:lowStart;
  std::vector<unsigned> ranked;for(unsigned i=0;i<256;++i)if(waitCounts[i]>1)ranked.push_back(i);
  std::sort(ranked.begin(),ranked.end(),[&](unsigned a,unsigned b){return waitCounts[a]!=waitCounts[b]?waitCounts[a]>waitCounts[b]:a<b;});
  for(unsigned i=0;i<std::min<unsigned>(room,ranked.size());++i){waitOp[ranked[i]]=int(start+i);waitCodes.push_back(ranked[i]);}
  if(waitCodes.empty())throw std::invalid_argument("No spare wait opcodes");
  auto convert=[&](Bytes& b){Bytes out;walk(b,[&](unsigned begin,unsigned end,unsigned op){if(!op&&waitOp[b[begin+1]]>=0)out.push_back(uint8_t(waitOp[b[begin+1]]));else out.insert(out.end(),b.begin()+begin,b.begin()+end);});b=std::move(out);};
  for(auto& group:encodedBlocks)for(auto& b:group)convert(b);if(macros)for(auto& b:macros->dictionary)convert(b);
 }
 const bool highWait=shortWait&&highStart<256&&std::find(waitOp.begin(),waitOp.end(),int(highStart))!=waitOp.end();
 const unsigned waitBase=highWait?highStart:lowStart;
 // Intern immutable block bodies across every lane. A one-byte ID can
 // replace a two-byte pointer and a redundant count of one.
 std::vector<std::vector<unsigned>> blockIds;std::map<Bytes,unsigned> blockPool;
 std::vector<std::pair<unsigned,unsigned>> blockRef;
 if(compactOrder){
  for(unsigned l=0;l<encodedBlocks.size();++l){blockIds.emplace_back();for(unsigned j=0;j<encodedBlocks[l].size();++j){auto [it,fresh]=blockPool.emplace(encodedBlocks[l][j],unsigned(blockRef.size()));if(fresh)blockRef.emplace_back(l,j);blockIds.back().push_back(it->second);}}
  if(blockRef.empty()||blockRef.size()>255)throw std::invalid_argument("Compact block ID count");
 }
 const bool smallOrder=compactOrder&&blockRef.size()<=127;
 native61::Assembler a;const unsigned lanes=m.lane.size(),sections=m.lane[0].sections.size(),sources=gen.tables[0].size();
 if((m.argumentAliases||m.nibbleArguments)&&(sources||nativeThreshold||!m.forceNative.empty()))throw std::invalid_argument("Alias mode requires ordinary packets");
 const bool tinyKernel=compactOrder&&sources==0;const bool interleavedOrders=tinyKernel&&uint64_t(lanes)*sections<=256;
 const bool relative=!m.voiceBase.empty();if(relative&&(sources||nativeThreshold||!m.forceNative.empty()))throw std::invalid_argument("Relative lanes require non-native packets");
 const bool wide=std::any_of(gen.periods.begin(),gen.periods.end(),[](auto n){return n>256;});
 std::vector<bool> native(m.packets.size());for(unsigned i=0;i<m.packets.size();++i)native[i]=m.forceNative.count(i)||(nativeThreshold&&(m.packets[i][0]&127)>=nativeThreshold);const bool hasNative=std::any_of(native.begin(),native.end(),[](bool x){return x;});
 int triangleSource=-1;std::vector<Triangle> triangles;std::vector<unsigned> triangleIds;
 if(math)for(unsigned i=0;i<sources;++i){std::vector<Triangle> ts;bool nonconstant=false;for(auto& row:gen.tables){auto t=fitTriangle(row[i]);if(!t){ts.clear();break;}nonconstant|=t->inc!=0;ts.push_back(*t);}if(!ts.empty()&&nonconstant){triangleSource=int(i);triangles=std::move(ts);break;}}
 if(math&&triangleSource<0)throw std::invalid_argument("No exact triangle");
 int nibbleSource=-1;if(nibble)for(unsigned i=0;i<sources;++i)if(int(i)!=triangleSource){bool ok=true,nonconstant=false;for(auto& row:gen.tables){for(auto x:row[i])if(x>=16)ok=false;nonconstant|=std::any_of(row[i].begin(),row[i].end(),[&](auto x){return x!=row[i].front();});}if(ok&&nonconstant){nibbleSource=int(i);break;}}
 if(nibble&&nibbleSource<0)throw std::invalid_argument("No narrow phase source");if(nibble&&std::any_of(gen.periods.begin(),gen.periods.end(),[](auto n){return n>512;}))throw std::invalid_argument("nibble period limit");
 int deltaSource=-1;std::array<uint8_t,3> deltaCodes{};std::vector<Bytes> deltaOps,deltaLiterals;
 if(delta){for(unsigned i=0;i<sources;++i)if(int(i)!=triangleSource&&int(i)!=nibbleSource){deltaSource=int(i);break;}if(deltaSource<0)throw std::invalid_argument("No delta source");
  std::map<unsigned,unsigned> hist;std::set<Bytes> unique;for(auto& row:gen.tables)if(unique.insert(row[deltaSource]).second){auto& t=row[deltaSource];for(unsigned j=1;j<t.size();++j)++hist[uint8_t(t[j]-t[j-1])];}
  std::vector<std::pair<unsigned,unsigned>> ranked(hist.begin(),hist.end());std::sort(ranked.begin(),ranked.end(),[](auto a,auto b){return a.second>b.second;});if(ranked.size()<3)throw std::invalid_argument("Delta alphabet");for(unsigned j=0;j<3;++j)deltaCodes[j]=ranked[j].first;
  for(auto& row:gen.tables){auto& t=row[deltaSource];Bytes ops,lit;for(unsigned j=1;j<t.size();++j){unsigned d=uint8_t(t[j]-t[j-1]);auto it=std::find(deltaCodes.begin(),deltaCodes.end(),d);unsigned op=unsigned(it-deltaCodes.begin());if(op==3)lit.push_back(t[j]);if((j-1)%4==0)ops.push_back(0);ops.back()|=uint8_t(op<<(2*((j-1)%4)));}deltaOps.push_back(std::move(ops));deltaLiterals.push_back(std::move(lit));}
 }
 const auto& secs=m.lane[0].sections;const unsigned loop=m.lane[0].loop;
 for(unsigned l=0;l<lanes;++l)if(m.lane[l].sections.size()!=sections)throw std::invalid_argument("lane section mismatch");
 auto w=[&](const std::string& tag){if(sources){a.emit({0xe0,64});a.branch(0x90,tag);a.emit({0x8a,0x29,63,0xaa});a.op(0xbd,"genByReg");a.mark(tag);}if(relative)a.mark("relativeWrite"+tag);a.emit({0x9d,0,0xd4});};
 auto branchBack=[&](const std::string& t){if(((a.pc()+2)>>8)==(a.labels.at(t)>>8))a.branch(0xd0,t);else{a.emit({0xf0,3});a.jump(t);}};
 auto resetPages=[&](){if(wide)a.call("restoreGenPages");};
 // PRG stub, PSID Init, timing and register clear matching the main compiler.
 a.emit({0x0b,0x08,10,0,0x9e,'2','0','6','1',0,0,0});
 a.emit({0x78,0xd8,0xa9,0x35,0x85,0x01,0xa9,0});a.call("init");
 if(in.config.usesCia()){a.emit({0xad,0x11,0xd0,0x29,0xef,0x8d,0x11,0xd0});
  if(in.config.projectMode==Config::ProjectMode::musicCia)a.emit({0xa9,0,0x8d,0x15,0xd0,0x8d,0x1a,0xd0,0x8d,0x20,0xd0,0x8d,0x21,0xd0});a.mark("ciaWait");a.emit({0xad,0x0d,0xdc,0x29,1});a.branch(0xf0,"ciaWait");a.call("play");a.jump("ciaWait");}
 else{if(in.config.projectMode==Config::ProjectMode::gameRaster){a.mark("rasterWait");a.emit({0xad,0x11,0xd0});a.branch(0x10,"rasterWait");a.mark("rasterWrap");a.emit({0xad,0x11,0xd0});a.branch(0x30,"rasterWrap");a.call("play");a.jump("rasterWait");}else{a.mark("rasterWait");a.emit({0xad,0x11,0xd0});a.branch(0x30,"rasterWait");a.emit({0xad,0x12,0xd0});a.branch(0xd0,"rasterWait");a.call("play");a.mark("rasterLeave");a.emit({0xad,0x12,0xd0});a.branch(0xf0,"rasterLeave");a.jump("rasterWait");}}
 a.mark("init");if(in.config.usesCia()){a.call("initCore");emitCiaTimer(in.config,[&](std::initializer_list<unsigned> v){a.emit(v);});a.emit({0x60});a.mark("initCore");}
 a.emit({0x08,0xd8,0xa9,0,0xa2,24});a.mark("clearSid");a.emit({0x9d,0,0xd4,0xca});a.branch(0x10,"clearSid");
 for(auto n:{"section","tickLo","tickHi"})a.op(0x8d,n);a.call("newSection");a.emit({0x28,0x60});
 for(unsigned i=0;i<pad;++i)a.emit({0xea});
 a.mark("play");a.emit({0x08,0xd8});
 if(loop==255){a.op(0xad,"section");a.emit({0xc9,sections});a.branch(0xd0,"active");a.emit({0x28,0x60});a.mark("active");}
 a.op(0xad,"remainingLo");a.op(0x0d,"remainingHi");a.branch(0xd0,"haveSection");a.call("advanceSection");
 if(loop==255){a.op(0xad,"section");a.emit({0xc9,sections});a.branch(0xd0,"haveSection");a.emit({0x28,0x60});}
 a.mark("haveSection");if(sources)a.call("prepareGenerated");
 if(tinyKernel){a.emit({0xa2,0});a.mark("playLaneLoop");a.call("laneTick");a.emit({0xe8,0xe0,lanes});a.branch(0xd0,"playLaneLoop");}
 else for(unsigned l=0;l<lanes;++l){a.emit({0xa2,l});a.call("laneTick");}
 if(triangleSource>=0)a.call("advanceTriangle");a.op(0xad,"remainingLo");a.branch(0xd0,"decRemain");a.op(0xce,"remainingHi");a.mark("decRemain");a.op(0xce,"remainingLo");
 if(sources){a.op(0xee,"phase");if(wide){a.branch(0xd0,"phaseNoCarry");a.op(0xee,"phaseHi");for(unsigned i=0;i<sources;++i)if(int(i)!=triangleSource&&int(i)!=nibbleSource&&int(i)!=deltaSource)a.op(0xee,"genRead"+std::to_string(i),2);a.mark("phaseNoCarry");}
 a.op(0xad,"phase");a.mark("phaseLimit");a.emit({0xc9,0});a.branch(0xd0,deltaSource>=0?"phaseAdvanceDelta":"phaseDone");if(wide){a.op(0xad,"phaseHi");a.mark("phaseLimitHi");a.emit({0xc9,0});a.branch(0xd0,deltaSource>=0?"phaseAdvanceDelta":"phaseDone");}
 a.emit({0xa9,0});a.op(0x8d,"phase");if(wide)a.op(0x8d,"phaseHi");resetPages();if(deltaSource>=0){a.call("resetDelta");a.jump("phaseDone");a.mark("phaseAdvanceDelta");a.call("advanceDelta");}a.mark("phaseDone");}
 a.op(0xee,"tickLo");a.branch(0xd0,"playDone");a.op(0xee,"tickHi");a.mark("playDone");a.emit({0x28,0x60});
 a.mark("advanceSection");a.op(0xce,"sectionRepeat");a.branch(0xf0,"nextSection");a.jump("resetSection");
 a.mark("nextSection");a.op(0xee,"section");a.op(0xad,"section");a.emit({0xc9,sections});a.branch(0xd0,"newSection");if(loop==255)a.emit({0x60});else{a.emit({0xa9,loop});a.op(0x8d,"section");}
 a.mark("newSection");a.op(0xae,"section");a.op(0xbd,"sectionRepeats");a.op(0x8d,"sectionRepeat");if(sources){a.op(0xbd,"phaseLengths");a.op(0x8d,"phaseLimit",1);if(wide){a.op(0xbd,"phaseLengthsHi");a.op(0x8d,"phaseLimitHi",1);}}
 for(unsigned i=0;i<sources;++i){if(int(i)==triangleSource||int(i)==deltaSource)continue;auto n=std::to_string(i);a.op(0xbd,"genLo"+n);a.op(0x8d,"genRead"+n,1);a.op(0xbd,"genHi"+n);a.op(0x8d,"genRead"+n,2);if(wide)a.op(0x8d,"genBase"+n,1);}
 a.mark("resetSection");a.op(0xae,"section");a.op(0xbd,"durationLo");a.op(0x8d,"remainingLo");a.op(0xbd,"durationHi");a.op(0x8d,"remainingHi");
 if(interleavedOrders){
  // One shared table loop instead of an address loader for every voice.
  a.op(0xbc,"sectionOrderIndex");a.emit({0xa2,0});a.mark("resetOrderLoop");
  a.op(0xb9,"orderLoInterleaved");a.op(0x9d,"laneOrderLo");a.op(0xb9,"orderHiInterleaved");a.op(0x9d,"laneOrderHi");
  a.emit({0xc8,0xe8,0xe0,lanes});a.branch(0xd0,"resetOrderLoop");
 }else for(unsigned l=0;l<lanes;++l){auto n=std::to_string(l);a.op(0xbd,"orderLo"+n);a.op(0x8d,"laneOrderLo",l);a.op(0xbd,"orderHi"+n);a.op(0x8d,"laneOrderHi",l);}
 if(tinyKernel){a.emit({0xa9,0,0xa2,lanes-1});a.mark("resetLaneLoop");a.op(0x9d,"laneWait");a.op(0x9d,"laneRepeat");if(macros)a.op(0x9d,"laneMacroCount");a.emit({0xca});a.branch(0x10,"resetLaneLoop");}
 else{a.emit({0xa9,0});for(unsigned l=0;l<lanes;++l){a.op(0x8d,"laneWait",l);a.op(0x8d,"laneRepeat",l);if(macros)a.op(0x8d,"laneMacroCount",l);}a.op(0x8d,"phase");if(wide)a.op(0x8d,"phaseHi");resetPages();if(triangleSource>=0)a.call("initTriangle");if(deltaSource>=0)a.call("resetDelta");}
 a.emit({0x60});
 // Each lane owns its own continuation state. Shared decode performs writes only.
 a.mark("laneTick");a.op(0xbd,"laneWait");a.branch(0xf0,"laneActive");a.op(0xde,"laneWait");a.emit({0x60});
 a.mark("laneActive");a.op(0x8e,"lane");if(relative){a.op(0xbd,"voiceBases");for(auto tag:{"literalWrite","packetWrite","shapeValueWrite"})a.op(0x8d,std::string("relativeWrite")+tag,1);}a.op(0xbd,"laneRepeat");a.branch(0xf0,"laneNewBlock");
 a.op(0xbd,"laneReadLo");a.op(0x8d,"readBlock",1);a.op(0xbd,"laneReadHi");a.op(0x8d,"readBlock",2);
 a.mark("laneDecode");a.call("decode");a.op(0xae,"lane");a.op(0xad,"readBlock",1);a.op(0x9d,"laneReadLo");a.op(0xad,"readBlock",2);a.op(0x9d,"laneReadHi");a.emit({0x60});
 a.mark("laneNewBlock");a.call("nextOrder");a.jump("laneDecode");
 a.mark("decode");a.call("readBlock");if(shortWait&&highWait){a.emit({0xc9,waitBase});a.branch(0x90,"notHighWait");a.jump("shortWait");a.mark("notHighWait");}a.emit({0xc9,128});a.branch(0xb0,"packet");a.emit({0xc9,127});a.branch(0xd0,"literalOrWait");a.jump("endBlock");
 a.mark("literalOrWait");if(macros){a.emit({0xc9,125});a.branch(0x90,"notMacro");a.jump("macroCall");a.mark("notMacro");}if(shortWait&&!highWait){a.emit({0xc9,waitBase});a.branch(0x90,"notLowWait");a.jump("shortWait");a.mark("notLowWait");}a.emit({0xc9,m.base});a.branch(0x90,"longWaitOrLiteral");a.emit({0x18,0x69,128-m.base});a.jump("packetIndexed");a.mark("longWaitOrLiteral");a.emit({0xc9,0});a.branch(0xd0,"literal");
 a.call("readBlock");a.emit({0xe9,1});a.op(0xae,"lane");a.op(0x9d,"laneWait");a.emit({0x60});
 a.mark("literal");a.op(0x8d,"writesLeft");a.mark("literalLoop");a.call("readBlock");a.emit({0xaa});a.call("readBlock");w("literalWrite");a.op(0xce,"writesLeft");branchBack("literalLoop");a.emit({0x60});
 a.mark("packet");a.emit({0x29,127});a.mark("packetIndexed");a.emit({0xaa});if(hasNative){a.op(0xbd,"packetModes");a.branch(0xf0,"ordinaryPacket");a.op(0xbd,"packetLo");a.op(0x8d,"nativeJump",1);a.op(0xbd,"packetHi");a.op(0x8d,"nativeJump",2);a.mark("nativeJump");a.emit({0x4c,0xff,0xff});a.mark("ordinaryPacket");}a.op(0xbd,"packetLo");for(auto n:{"packetCount","packetReg","packetVal","shapeReg","shapeConst"})a.op(0x8d,n,1);
 a.op(0xbd,"packetHi");for(auto n:{"packetCount","packetReg","packetVal","shapeReg","shapeConst"})a.op(0x8d,n,2);
 a.emit({0xa0,0});a.mark("packetCount");a.emit({0xb9,0xff,0xff,0xc9,128});a.branch(0xb0,"shape");a.emit({0x0a});a.op(0x8d,"packetEnd",1);
 a.mark("packetLoop");a.emit({0xc8});a.mark("packetReg");a.emit({0xb9,0xff,0xff,0xaa,0xc8});a.mark("packetVal");a.emit({0xb9,0xff,0xff});w("packetWrite");a.mark("packetEnd");a.emit({0xc0,0xff});branchBack("packetLoop");a.emit({0x60});
 a.mark("shape");a.emit({0x29,127});a.op(0x8d,"writesLeft");a.mark("shapeLoop");a.emit({0xc8});a.mark("shapeReg");a.emit({0xb9,0xff,0xff});a.branch(0x10,"shapeVariable");a.emit({0x29,127,0xaa,0xc8});a.mark("shapeConst");a.emit({0xb9,0xff,0xff});a.jump("shapeWrite");a.mark("shapeVariable");
 if(m.nibbleArguments){
  a.emit({0xc9,96});a.branch(0x90,"notHighNibble");a.emit({0x29,31,0xaa});a.op(0xad,"nibbleArgument");a.emit({0x4a,0x4a,0x4a,0x4a});a.jump("rememberArgument");
  a.mark("notHighNibble");
 }
 if(m.argumentAliases){a.emit({0xc9,64});a.branch(0x90,"notAliasArgument");a.emit({0x29,63,0xaa});a.op(0xad,"lastArgument");a.jump("shapeWrite");a.mark("notAliasArgument");}
 if(m.nibbleArguments){
  a.emit({0xc9,32});a.branch(0x90,"freshArgument");a.emit({0x29,31,0xaa});a.call("readBlock");a.op(0x8d,"nibbleArgument");a.emit({0x29,15});a.jump("rememberArgument");a.mark("freshArgument");
 }
 a.emit({0xaa});a.call("readBlock");if(m.nibbleArguments)a.mark("rememberArgument");if(m.argumentAliases)a.op(0x8d,"lastArgument");a.mark("shapeWrite");w("shapeValueWrite");a.op(0xce,"writesLeft");branchBack("shapeLoop");a.emit({0x60});
 a.mark("endBlock");a.op(0xae,"lane");if(macros){a.op(0xbd,"laneMacroCount");a.branch(0xf0,"ordinaryEndBlock");a.jump("macroEnd");a.mark("ordinaryEndBlock");}a.op(0xde,"laneRepeat");a.branch(0xf0,"newBlock");a.op(0xbd,"laneBlockLo");a.op(0x8d,"readBlock",1);a.op(0xbd,"laneBlockHi");a.op(0x8d,"readBlock",2);a.jump("decode");
 a.mark("newBlock");a.call("nextOrder");a.jump("decode");
 a.mark("nextOrder");a.op(0xbd,"laneOrderLo");a.op(0x8d,"readOrder",1);a.op(0xbd,"laneOrderHi");a.op(0x8d,"readOrder",2);
 if(compactOrder){
  a.call("readOrder");
  if(smallOrder){
   a.emit({0xc9,128});a.branch(0x90,"oneOrder");a.emit({0x29,127,0xa8});a.call("readOrder");a.jump("haveOrder");
   a.mark("oneOrder");a.emit({0xa8,0xa9,1});
  }
  if(!smallOrder){
   // A nonzero ID is a single play. Zero introduces ID,count.
   a.emit({0xc9,0});a.branch(0xd0,"wideSingle");a.call("readOrder");a.emit({0xa8});a.call("readOrder");a.jump("haveOrder");a.mark("wideSingle");a.emit({0xa8,0xa9,1});
  }
  a.mark("haveOrder");a.op(0x9d,"laneRepeat");a.op(0xb9,"blockIdsLo");a.op(0x9d,"laneBlockLo");a.op(0x8d,"readBlock",1);
  a.op(0xb9,"blockIdsHi");a.op(0x9d,"laneBlockHi");a.op(0x8d,"readBlock",2);
 }else{
  a.call("readOrder");a.op(0x9d,"laneRepeat");a.call("readOrder");a.op(0x9d,"laneBlockLo");a.op(0x8d,"readBlock",1);a.call("readOrder");a.op(0x9d,"laneBlockHi");a.op(0x8d,"readBlock",2);
 }
 a.op(0xad,"readOrder",1);a.op(0x9d,"laneOrderLo");a.op(0xad,"readOrder",2);a.op(0x9d,"laneOrderHi");a.emit({0x60});
 if(shortWait){a.mark("shortWait");a.emit({0xe9,waitBase,0xa8});a.op(0xb9,"waitDurations");a.op(0xae,"lane");a.op(0x9d,"laneWait");a.emit({0x60});}
 if(macros){
  // Save the next byte of the calling block and use the shared macro.
  // All continuation and repeat state belongs to the active SID lane.
  a.mark("macroCall");a.emit({0xc9,126});a.branch(0xf0,"macroRepeated");
  a.call("readBlock");a.emit({0xa8,0xa9,1});a.jump("macroSetup");
  a.mark("macroRepeated");a.call("readBlock");a.emit({0xa8});a.call("readBlock");
  a.mark("macroSetup");a.op(0xae,"lane");a.op(0x9d,"laneMacroCount");
  a.op(0xad,"readBlock",1);a.op(0x9d,"laneReturnLo");a.op(0xad,"readBlock",2);a.op(0x9d,"laneReturnHi");
  a.op(0xb9,"macroLo");a.op(0x9d,"laneMacroLo");a.op(0x8d,"readBlock",1);
  a.op(0xb9,"macroHi");a.op(0x9d,"laneMacroHi");a.op(0x8d,"readBlock",2);a.jump("decode");
  a.mark("macroEnd");a.op(0xde,"laneMacroCount");a.branch(0xf0,"macroReturn");
  a.op(0xbd,"laneMacroLo");a.op(0x8d,"readBlock",1);a.op(0xbd,"laneMacroHi");a.op(0x8d,"readBlock",2);a.jump("decode");
  a.mark("macroReturn");a.op(0xbd,"laneReturnLo");a.op(0x8d,"readBlock",1);a.op(0xbd,"laneReturnHi");a.op(0x8d,"readBlock",2);a.jump("decode");
 }
 for(auto name:{"readBlock","readOrder"}){std::string n=name;a.mark(n);a.emit({0xad,0xff,0xff});a.op(0xee,n,1);a.branch(0xd0,n+"Done");a.op(0xee,n,2);a.mark(n+"Done");a.emit({0x60});}
 if(wide){a.mark("restoreGenPages");for(unsigned i=0;i<sources;++i){if(int(i)==triangleSource||int(i)==deltaSource)continue;auto n=std::to_string(i);a.mark("genBase"+n);a.emit({0xa9,0});a.op(0x8d,"genRead"+n,2);}a.emit({0x60});}
 if(!tinyKernel){a.mark("prepareGenerated");a.op(0xae,"phase");for(unsigned i=0;i<sources;++i){if(int(i)==triangleSource)a.op(0xad,"triValueHi");else if(int(i)==deltaSource)a.op(0xad,"deltaValue");else if(int(i)==nibbleSource){auto n=std::to_string(i);if(wide){a.op(0xad,"phaseHi");a.emit({0x4a});a.op(0xad,"phase");a.emit({0x6a,0xaa});}else{a.op(0xad,"phase");a.emit({0x4a,0xaa});}a.mark("genRead"+n);a.emit({0xbd,0xff,0xff});a.branch(0x90,"nibbleLow"+n);a.emit({0x4a,0x4a,0x4a,0x4a});a.mark("nibbleLow"+n);a.emit({0x29,15});a.op(0xae,"phase");}else{a.mark("genRead"+std::to_string(i));a.emit({0xbd,0xff,0xff});}for(unsigned reg=0;reg<gen.source.size();++reg)if(gen.source[reg]==int(i))a.op(0x8d,"genByReg",reg);}a.emit({0x60});}
 if(triangleSource>=0){
  a.mark("initTriangle");a.op(0xae,"section");a.op(0xbd,"triIds");a.emit({0xa8});
  for(auto n:{"ValueLo","ValueHi","IncLo","IncHi","Count","Half","Down"}){a.op(0xb9,std::string("triData")+n);a.op(0x8d,std::string("tri")+n);}
  a.emit({0x60});
  a.mark("advanceTriangle");a.op(0xad,"triDown");a.branch(0xd0,"triSubtract");
  a.emit({0x18});a.op(0xad,"triValueLo");a.op(0x6d,"triIncLo");a.op(0x8d,"triValueLo");a.op(0xad,"triValueHi");a.op(0x6d,"triIncHi");a.op(0x8d,"triValueHi");a.jump("triCountDown");
  a.mark("triSubtract");a.emit({0x38});a.op(0xad,"triValueLo");a.op(0xed,"triIncLo");a.op(0x8d,"triValueLo");a.op(0xad,"triValueHi");a.op(0xed,"triIncHi");a.op(0x8d,"triValueHi");
  a.mark("triCountDown");a.op(0xce,"triCount");a.branch(0xd0,"triDone");a.op(0xad,"triHalf");a.op(0x8d,"triCount");a.op(0xad,"triDown");a.emit({0x49,1});a.op(0x8d,"triDown");a.mark("triDone");a.emit({0x60});
 }
 if(deltaSource>=0){
  a.mark("resetDelta");a.op(0xae,"section");a.op(0xbd,"deltaInit");a.op(0x8d,"deltaValue");
  for(auto n:{"deltaReadOp","deltaReadLit"}){a.op(0xbd,std::string(n)+"Lo");a.op(0x8d,n,1);a.op(0xbd,std::string(n)+"Hi");a.op(0x8d,n,2);}
  a.emit({0xa9,0});a.op(0x8d,"deltaCount");a.emit({0x60});
  a.mark("advanceDelta");a.op(0xad,"deltaCount");a.branch(0xd0,"deltaHave");a.mark("deltaReadOp");a.emit({0xad,0xff,0xff});a.op(0x8d,"deltaByte");a.op(0xee,"deltaReadOp",1);a.branch(0xd0,"deltaNoCarry");a.op(0xee,"deltaReadOp",2);a.mark("deltaNoCarry");a.emit({0xa9,4});a.op(0x8d,"deltaCount");
  a.mark("deltaHave");a.op(0xad,"deltaByte");a.emit({0x29,3,0xaa});a.op(0x4e,"deltaByte");a.op(0x4e,"deltaByte");a.op(0xce,"deltaCount");a.emit({0xe0,3});a.branch(0xf0,"deltaLiteral");
  a.emit({0x18});a.op(0xad,"deltaValue");a.op(0x7d,"deltaAlphabet");a.op(0x8d,"deltaValue");a.emit({0x60});
  a.mark("deltaLiteral");a.mark("deltaReadLit");a.emit({0xad,0xff,0xff});a.op(0x8d,"deltaValue");a.op(0xee,"deltaReadLit",1);a.branch(0xd0,"deltaDone");a.op(0xee,"deltaReadLit",2);a.mark("deltaDone");a.emit({0x60});
 }
 // Pack all independent blocks, shared packet descriptors and phase data.
 std::vector<unsigned> nativeAt(m.packets.size());for(unsigned i=0;i<m.packets.size();++i)if(native[i]){
  nativeAt[i]=a.pc();const auto& p=m.packets[i];unsigned j=1;bool shape=p[0]&128;
  for(unsigned k=0;k<(p[0]&127);++k){unsigned reg=p[j++];bool constant=!shape||(reg&128);reg&=127;unsigned val=constant?p[j++]:0;
   if(reg>=64){if(!constant)throw std::invalid_argument("variable generated");a.op(0xad,"genByReg",reg-64);reg-=64;}
   else if(constant)a.emit({0xa9,val});else a.call("readBlock");
   a.emit({0x8d,reg,0xd4});
  }a.emit({0x60});
 }
 std::vector<Bytes> records=m.packets;for(unsigned i=0;i<native.size();++i)if(native[i])records[i].clear();std::vector<unsigned> blockStart;
 for(const auto& group:encodedBlocks){blockStart.push_back(records.size());records.insert(records.end(),group.begin(),group.end());}
 unsigned macroStart=records.size();if(macros)records.insert(records.end(),macros->dictionary.begin(),macros->dictionary.end());
 unsigned tableStart=records.size();for(auto& row:gen.tables)for(unsigned i=0;i<sources;++i){if(int(i)==triangleSource||int(i)==deltaSource)records.emplace_back();else if(int(i)==nibbleSource){Bytes data;for(unsigned j=0;j<row[i].size();j+=2)data.push_back(uint8_t(row[i][j]|(j+1<row[i].size()?row[i][j+1]<<4:0)));records.push_back(std::move(data));}else records.push_back(row[i]);}
 unsigned deltaStart=records.size();if(deltaSource>=0){records.insert(records.end(),deltaOps.begin(),deltaOps.end());records.insert(records.end(),deltaLiterals.begin(),deltaLiterals.end());}
 auto packed=overlapPacking?packRecordsOverlapped(records,work):packRecords(records);unsigned recStart=a.pc();a.bytes.insert(a.bytes.end(),packed.data.begin(),packed.data.end());
 auto ptr=[&](unsigned i){return recStart+packed.offset.at(i);};
 auto packetPtr=[&](unsigned i){return native[i]?nativeAt[i]:ptr(i);};
 a.mark("packetLo");for(unsigned i=0;i<m.packets.size();++i)a.emit({packetPtr(i)&255});a.mark("packetHi");for(unsigned i=0;i<m.packets.size();++i)a.emit({packetPtr(i)>>8});if(hasNative){a.mark("packetModes");for(bool n:native)a.emit({unsigned(n)});}
 if(macros)for(bool hi:{false,true}){a.mark(hi?"macroHi":"macroLo");for(unsigned k=0;k<macros->dictionary.size();++k){auto n=ptr(macroStart+k);a.emit({hi?n>>8:n&255});}}
 
 if(relative){a.mark("voiceBases");for(auto n:m.voiceBase)a.emit({n});}
 if(shortWait){a.mark("waitDurations");for(auto n:waitCodes)a.emit({uint8_t(n-1)});}
 if(compactOrder)for(bool hi:{false,true}){a.mark(hi?"blockIdsHi":"blockIdsLo");a.emit({0});for(auto [l,j]:blockRef){unsigned p=ptr(blockStart[l]+j);a.emit({hi?p>>8:p&255});}}
 std::vector<Bytes> orderRecords;
 for(unsigned l=0;l<lanes;++l)for(auto& order:m.lane[l].orders){Bytes data;for(auto e:order){if(compactOrder){unsigned id=blockIds[l][e.block]+1;if(e.repeat==1)data.push_back(uint8_t(id));else if(smallOrder)data.insert(data.end(),{uint8_t(id|128),uint8_t(e.repeat)});else data.insert(data.end(),{0,uint8_t(id),uint8_t(e.repeat)});}else{unsigned p=ptr(blockStart[l]+e.block);data.insert(data.end(),{uint8_t(e.repeat),uint8_t(p),uint8_t(p>>8)});}}data.push_back(0);orderRecords.push_back(std::move(data));}
 auto orders=overlapPacking?packRecordsOverlapped(orderRecords,work):packRecords(orderRecords);unsigned orderStart=a.pc();a.bytes.insert(a.bytes.end(),orders.data.begin(),orders.data.end());
 if(interleavedOrders){
  a.mark("sectionOrderIndex");for(unsigned j=0;j<sections;++j)a.emit({j*lanes});
  for(bool hi:{false,true}){a.mark(hi?"orderHiInterleaved":"orderLoInterleaved");for(unsigned j=0;j<sections;++j)for(unsigned l=0;l<lanes;++l){unsigned p=orderStart+orders.offset[l*sections+j];a.emit({hi?p>>8:p&255});}}
 }else for(unsigned l=0;l<lanes;++l)for(bool hi:{false,true}){a.mark(std::string(hi?"orderHi":"orderLo")+std::to_string(l));for(unsigned j=0;j<sections;++j){unsigned p=orderStart+orders.offset[l*sections+j];a.emit({hi?p>>8:p&255});}}
 a.mark("sectionRepeats");for(auto s:secs)a.emit({s.repeats&255});
 for(bool hi:{false,true}){a.mark(hi?"durationHi":"durationLo");unsigned beg=0;for(auto s:secs){unsigned len=s.end-beg;if(!len||len>65535)throw std::invalid_argument("section length");a.emit({hi?len>>8:len&255});beg=s.end;}}
 if(!tinyKernel){a.mark("phaseLengths");for(unsigned n:gen.periods)a.emit({n&255});if(wide){a.mark("phaseLengthsHi");for(unsigned n:gen.periods)a.emit({n>>8});}}
 for(unsigned i=0;i<sources;++i)if(int(i)!=triangleSource&&int(i)!=deltaSource)for(bool hi:{false,true}){a.mark(std::string(hi?"genHi":"genLo")+std::to_string(i));for(unsigned s=0;s<sections;++s){unsigned p=ptr(tableStart+s*sources+i);a.emit({hi?p>>8:p&255});}}
 if(deltaSource>=0){a.mark("deltaAlphabet");for(auto d:deltaCodes)a.emit({d});a.mark("deltaInit");for(auto& row:gen.tables)a.emit({row[deltaSource][0]});for(unsigned kind=0;kind<2;++kind)for(bool hi:{false,true}){auto n=std::string(kind?"deltaReadLit":"deltaReadOp")+(hi?"Hi":"Lo");a.mark(n);for(unsigned s=0;s<sections;++s){unsigned p=ptr(deltaStart+kind*sections+s);a.emit({hi?p>>8:p&255});}}}
 if(triangleSource>=0){std::vector<std::array<unsigned,7>> unique;for(auto t:triangles){std::array<unsigned,7> row{t.value&255,t.value>>8,t.inc&255,t.inc>>8,t.count,t.half,t.down};auto it=std::find(unique.begin(),unique.end(),row);if(it==unique.end()){triangleIds.push_back(unsigned(unique.size()));unique.push_back(row);}else triangleIds.push_back(unsigned(it-unique.begin()));}a.mark("triIds");for(unsigned n:triangleIds)a.emit({n});unsigned col=0;for(auto n:{"ValueLo","ValueHi","IncLo","IncHi","Count","Half","Down"}){a.mark(std::string("triData")+n);for(auto row:unique)a.emit({row[col]});++col;}}
 a.bytes.insert(a.bytes.end(),biscot::nativeSidLengthTag.begin(),biscot::nativeSidLengthTag.end());a.bytes.resize(a.bytes.size()+8,0);
 unsigned loadedEnd=a.pc(),state=loadedEnd;
 for(auto n:{"section","sectionRepeat","remainingLo","remainingHi","tickLo","tickHi","phase","phaseHi","lane","writesLeft"})a.mark(n,state++);
 
 if(m.argumentAliases)a.mark("lastArgument",state++);if(m.nibbleArguments)a.mark("nibbleArgument",state++);
 if(deltaSource>=0)for(auto n:{"deltaValue","deltaByte","deltaCount"})a.mark(n,state++);
 if(triangleSource>=0)for(auto n:{"triValueLo","triValueHi","triIncLo","triIncHi","triCount","triHalf","triDown"})a.mark(n,state++);
 for(auto n:{"laneOrderLo","laneOrderHi","laneBlockLo","laneBlockHi","laneReadLo","laneReadHi","laneRepeat","laneWait"}){a.mark(n,state);state+=lanes;}
 if(macros)for(auto n:{"laneMacroCount","laneReturnLo","laneReturnHi","laneMacroLo","laneMacroHi"}){a.mark(n,state);state+=lanes;}
 if(sources){unsigned lo=unsigned(std::find_if(gen.source.begin(),gen.source.end(),[](int id){return id>=0;})-gen.source.begin());unsigned hi=unsigned(gen.source.rend()-std::find_if(gen.source.rbegin(),gen.source.rend(),[](int id){return id>=0;}));a.mark("genByReg",state-lo);state+=hi-lo;}
 if(state>0x9c00)throw std::invalid_argument("lane RAM");
 a.resolve();Program out;out.config=in.config;out.config.loop=loop!=255;out.config.bufferedWrites=false;out.arranged=!in.sections.empty();out.init=uint16_t(a.labels.at("init"));out.play=uint16_t(a.labels.at("play"));out.tickAddress=uint16_t(a.labels.at("tickLo"));out.image=std::move(a.bytes);out.bssBytes=state-loadedEnd;out.freePageStart=uint8_t((state+255)>>8);out.freePageCount=uint8_t(0xa0-out.freePageStart);out.zeroPageBytes=0;out.monitor.used=unsigned(out.image.size())+out.bssBytes;out.monitor.total=0xa000-loadAddress;out.profile=ExportProfile::fast;out.nativePhraseKernel=true;out.nativeModulationKernel=sources!=0;out.nativeLaneKernel=true;out.rowFrames=in.rowFrames;out.patternFrames=in.patternFrames;out.orderFrames=in.orderFrames;native61::finishDiagnostics(out,in);return out;
}

// Split only single-play sections. Repeated sections stay atomic: splitting
// A B repeated twice into A A B B would change the arrangement. Preserve
// the original loop target by remapping its first section.
inline std::optional<NativeResolvedInput> splitPackingSections(const NativeResolvedInput& in,unsigned grain){
 if(!grain||in.sections.empty()||in.sections.size()>254)return {};
 NativeResolvedInput encoded=in;encoded.sections.clear();unsigned begin=0;
 for(unsigned s=0;s<in.sections.size();++s){
  auto sec=in.sections[s];
  if(sec.end<=begin||sec.end>in.frames.size()||!sec.repeats)return {};
  if(int(s)==in.loopSection)encoded.loopSection=int(encoded.sections.size());
  if(sec.repeats!=1){encoded.sections.push_back(sec);begin=sec.end;}
  else while(begin<sec.end){begin+=std::min(grain,sec.end-begin);encoded.sections.push_back({begin,1});if(encoded.sections.size()>254)return {};}
  if(encoded.sections.size()>254)return {};
 }
 if(begin!=in.frames.size()||encoded.sections.size()==in.sections.size())return {};
 return encoded;
}
// Exact code/data packing only: no new interpreter, buffer, phase generator
// or runtime state. The original source is verified by the caller.
inline Program emitPackedOperatorStreams(const NativeResolvedInput& in,bool split,const DeepCompileOptions* work=nullptr,const NativeResolvedInput* source=nullptr,bool uniqueSections=false,unsigned uniqueGrain=0){
 const auto& input=source?*source:in;
 std::optional<NativeResolvedInput> refined;
 if(split){
  const unsigned grain=std::max(1u,unsigned(std::lround(in.config.stepFrames()*8.)));
  refined=splitPackingSections(input,grain);
  if(!refined)throw std::invalid_argument("No eligible section subdivision");
 }
 const auto& encoded=refined?*refined:input;
 const auto m=make(encoded,0,split?4u:5u,{},14,2,work,!split,0,uniqueSections,uniqueGrain);
 Generated plain;plain.source.fill(-1);plain.periods.assign(m.lane.front().sections.size(),1);plain.tables.resize(plain.periods.size());
 // Keep host diagnostic metadata on the original timeline. The remapped
 // sections affect only the emitted order lists and section counter.
 return emit(in,m,plain,0,14,false,false,false,true,work);
}

inline Program emitOperatorStreams(const NativeResolvedInput& in,const DeepCompileOptions* work=nullptr){
 auto plan=make(in,0,5,{},14,3,work,true);
 Generated plain;plain.source.fill(-1);plain.periods.assign(plan.lane.front().sections.size(),1);plain.tables.resize(plain.periods.size());
 return emit(in,plan,plain,0,14,false,false,false);
}
inline std::optional<Program> emitOperatorPhases(const NativeResolvedInput& in,const DeepCompileOptions* work=nullptr){
 if(in.config.dual||in.sections.size()<2||in.sections.size()>64)return {};
 Generated gen;gen.source.fill(-1);unsigned begin=0;
 for(auto sec:in.sections){const auto n=sec.end-begin;if(n<32||n>1024)return {};gen.periods.push_back(n);begin=sec.end;}
 if(begin!=in.frames.size())return {};gen.tables.resize(in.sections.size());unsigned shared=0;
 for(unsigned reg=0;reg<21;++reg){
  if(reg%7==4)continue; // Gate / TEST remain literal.
  std::vector<Bytes> rows;std::set<Bytes> unique;unsigned writes=0;bool valid=true;begin=0;
  for(auto sec:in.sections){Bytes data;unsigned count=0;for(unsigned t=begin;t<sec.end;++t){unsigned matches=0;uint8_t value=0;for(auto w:in.frames[t])if(w.reg==reg){++matches;value=w.value;}if(matches>1){valid=false;break;}count+=matches;data.push_back(value);}
   if(!valid||count*4<3*(sec.end-begin)){valid=false;break;}writes+=count;unique.insert(data);rows.push_back(std::move(data));begin=sec.end;}
  if(!valid)continue;size_t bytes=0;for(auto& x:unique)bytes+=x.size();if(bytes+2*rows.size()+32>=size_t(writes)*2)continue;
  if(unique.size()<rows.size())++shared;gen.source[reg]=int(gen.tables.front().size());for(unsigned j=0;j<rows.size();++j)gen.tables[j].push_back(std::move(rows[j]));
 }
 if(shared<2||gen.tables.front().size()<3)return {};
 auto encoded=in;for(auto& f:encoded.frames)for(auto& w:f)if(w.reg<gen.source.size()&&gen.source[w.reg]>=0){w.reg+=64;w.value=0;++gen.replacements;}
 auto plan=make(encoded,0,5,{},0,3,work,true);return emit(in,plan,gen,0,6,false,false,false);
}
}
