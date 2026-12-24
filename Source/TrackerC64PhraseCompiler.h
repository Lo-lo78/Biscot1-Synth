// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// Included after native61::Assembler and finishDiagnostics.
// Exact reusable ordered frame phrases. No ZP, no replay buffer.
// A block is a stream of waits, literal writes or shared frame tokens.
// The order list references immutable blocks with 8-bit repeat counts;
// the arrangement has a separate section repeat counter and loop target.
// This is deliberately not described as source-level LFO/ADSR generation.
namespace biscot::c64tracker::nativePhrase {
using Bytes=std::vector<uint8_t>;
struct Order {unsigned block=0,repeat=1;bool operator<(const Order& b)const{return std::tie(block,repeat)<std::tie(b.block,b.repeat);}bool operator==(const Order&)const=default;};
inline unsigned packetArgs(const Bytes& p){
 if(!(p[0]&128))return 0;
 unsigned at=1,n=0;for(unsigned i=0;i<(p[0]&127);++i){if(p.at(at++)&128)++at;else ++n;}
 if(at!=p.size())throw std::logic_error("Invalid phrase template");
 return n;
}
inline bool mixedPacket(const Bytes& p){return (p[0]&128)&&p.size()>size_t(1+(p[0]&127));}
struct Generated {
 std::array<int,57> source{};
 std::vector<unsigned> periods;
 std::vector<std::vector<Bytes>> tables; // section -> shared source -> phases
 unsigned replacements=0;
};
struct Plan {
 std::vector<Bytes> packets,blocks;
 std::vector<std::vector<Order>> orders;
 std::vector<Section> sections;
 unsigned loop=255;unsigned shortWaitBase=64;bool carryWait=false;bool generated=false;unsigned denseThreshold=0;bool extendedTokens=false;
 unsigned packetLimit()const{return extendedTokens?128+127-shortWaitBase:128;}
 int packetId(unsigned op)const{return op>=128?int(op-128):extendedTokens&&op>=shortWaitBase&&op<127?int(128+op-shortWaitBase):-1;}
 uint8_t packetToken(unsigned id)const{return uint8_t(id<128?128+id:shortWaitBase+id-128);}
 bool mixedPackets()const{return std::any_of(packets.begin(),packets.end(),mixedPacket);}
 size_t orderBytes(bool compact)const {
  std::set<std::vector<Order>> unique(orders.begin(),orders.end());size_t n=0;
  for(const auto& x:unique){++n;for(auto e:x)n+=compact?(e.repeat==1?1:2):3;}
  return n;
 }
 bool compactOrders()const{return blocks.size()>0&&blocks.size()<=127&&orderBytes(false)>orderBytes(true)+2*blocks.size()+20;}
 size_t dataSize()const {
  const bool compact=compactOrders();size_t n=sections.size()*3+packets.size()*2+orderBytes(compact)+(compact?2*blocks.size()+20:0);
  for(const auto& x:packets)n+=x.size();for(const auto& x:blocks)n+=x.size();if(mixedPackets())n+=18;
  return n;
 }

};
inline void trimPackets(Plan& p){
 std::vector<unsigned> used(p.packets.size());
 auto walk=[&](const Bytes& block,auto&& token){
  for(size_t at=0;at<block.size();){const size_t begin=at;const auto op=block[at++];
   if(op==127){token(begin,at,-1);break;}
   if(op==0)++at;
   else if(p.packetId(op)>=0)at+=packetArgs(p.packets.at(p.packetId(op)));
   else if(op>=p.shortWaitBase&&op<127){}
   else at+=2*op;
   if(at>block.size())throw std::logic_error("Phrase token bounds");
   token(begin,at,p.packetId(op));
  }
 };
 for(auto& b:p.blocks)walk(b,[&](size_t,size_t,int id){if(id>=0)++used[size_t(id)];});
 std::vector<int> mapping(p.packets.size(),-1);std::vector<Bytes> packets;
 for(size_t i=0;i<p.packets.size();++i){const auto& x=p.packets[i];const unsigned count=x[0]&127;
  const unsigned saving=2*count-packetArgs(x);
  if((p.denseThreshold&&used[i]&&!(x[0]&128)&&count>=p.denseThreshold)||uint64_t(used[i])*saving>(x.size())+2){mapping[i]=int(packets.size());packets.push_back(x);}
 }
 for(auto& b:p.blocks){Bytes out;walk(b,[&](size_t begin,size_t end,int id){
   if(id<0){out.insert(out.end(),b.begin()+begin,b.begin()+end);return;}
   if(mapping[size_t(id)]>=0){out.push_back(p.packetToken(mapping[size_t(id)]));out.insert(out.end(),b.begin()+begin+1,b.begin()+end);return;}
   const auto& x=p.packets[size_t(id)];
   if(!(x[0]&128)){out.insert(out.end(),x.begin(),x.end());return;}
   const unsigned count=x[0]&127;out.push_back(uint8_t(count));
   size_t desc=1,arg=begin+1;
   for(unsigned k=0;k<count;++k){const auto reg=x[desc++];out.push_back(reg&127);out.push_back(reg&128?x[desc++]:b[arg++]);}
  });b=std::move(out);}
 p.packets=std::move(packets);
}
// Look for exact repeated token sequences at arbitrary frame positions.
// No new player instructions: variable blocks use the existing order counter.
// Limits keep deep export bounded on huge non-repeating projects.
inline std::vector<Plan> variablePlans(const Plan& common,const std::vector<Bytes>& streams,const DeepCompileOptions* work,unsigned progress,bool extended=false){
 struct Position{unsigned section=0,at=0;};
 struct Candidate{std::vector<Position> hits;unsigned length=0,bytes=0;int64_t score=0;};
 std::map<Bytes,unsigned> tokenIds;std::vector<Bytes> tokens;
 std::vector<std::vector<unsigned>> rows;
 std::vector<std::vector<unsigned>> prefix;
 size_t count=0;
 for(auto& stream:streams){
  std::vector<unsigned> row,pref{0};
  for(size_t at=0;at<stream.size();){
   const auto begin=at;const auto op=stream[at++];
   if(op==127)break;
   if(op==0)++at;
   else if(common.packetId(op)>=0)at+=packetArgs(common.packets.at(common.packetId(op)));
   else if(op>=common.shortWaitBase&&op<127){}
   else at+=2*op;
   if(at>stream.size())throw std::logic_error("Variable phrase token bounds");
   Bytes b(stream.begin()+begin,stream.begin()+at);auto [it,fresh]=tokenIds.emplace(b,unsigned(tokens.size()));
   if(fresh)tokens.push_back(std::move(b));
   row.push_back(it->second);pref.push_back(pref.back()+unsigned(at-begin));
  }
  count+=row.size();
  if(count>24000)return {};
  rows.push_back(std::move(row));prefix.push_back(std::move(pref));
 }
 if(count<12)return {};
 std::vector<Candidate> candidates;
 // Polynomial rolling hashes speed up discovery, but all matches are
 // compared token-by-token before acceptance (no hash-based equality).
 constexpr uint64_t base=0x9e3779b185ebca87ull;
 std::vector<unsigned> lengths{2u,3u,4u,5u,6u,7u,8u,9u,10u,12u,14u,16u,20u,24u,28u,32u,40u,48u,64u,96u,128u};
 if(extended){for(unsigned n:{160u,192u,256u,384u,512u,768u,1024u})if(n<=count/2)lengths.push_back(n);}
 for(unsigned len:lengths){

  if(work)work->update(progress);
  std::map<uint64_t,std::vector<Position>> groups;
  uint64_t pow=1;for(unsigned i=1;i<len;++i)pow*=base;
  for(unsigned s=0;s<rows.size();++s){
   const auto& row=rows[s];if(row.size()<len)continue;
   uint64_t h=0;for(unsigned i=0;i<len;++i)h=h*base+row[i]+1ull;
   for(unsigned at=0;at+len<=row.size();++at){
    if(prefix[s][at+len]-prefix[s][at]>=5)groups[h].push_back({s,at});
    if(at+len<row.size())h=(h-(row[at]+1ull)*pow)*base+row[at+len]+1ull;
   }
  }
  for(auto& [key,hits]:groups){
   if(hits.size()<2)continue;
   const auto first=hits.front();const auto& reference=rows[first.section];unsigned bytes=prefix[first.section][first.at+len]-prefix[first.section][first.at];
   std::vector<Position> exact;unsigned lastS=~0u,end=0;
   for(auto pos:hits){
    if(pos.section==lastS&&pos.at<end)continue;
    const auto& row=rows[pos.section];
    if(!std::equal(reference.begin()+first.at,reference.begin()+first.at+len,row.begin()+pos.at))continue;
    exact.push_back(pos);lastS=pos.section;end=pos.at+len;
   }
   if(exact.size()<2)continue;
   auto score=int64_t(exact.size()-1)*bytes-3-int64_t(exact.size())*3;
   if(score>0)candidates.push_back({std::move(exact),len,bytes,score});
  }
 }
 std::sort(candidates.begin(),candidates.end(),[](auto& a,auto& b){
  if(a.score!=b.score)return a.score>b.score;
  if(a.length!=b.length)return a.length>b.length;
  auto x=a.hits.front(),y=b.hits.front();return std::tie(x.section,x.at)<std::tie(y.section,y.at);
 });
 std::vector<Plan> results;
 // Try two levels of dictionary fragmentation. Include actual dictionary
 // pointers and order list sizes in the final selection against fixed grains.
 if(candidates.size()>4096)candidates.resize(4096);
 for(unsigned limit:{24u,64u,128u}){
  if(work)work->update(progress);
  std::vector<std::vector<int>> used;for(auto& row:rows)used.emplace_back(row.size(),-1);
  std::vector<unsigned> lengths;
  for(auto& c:candidates){
   if(lengths.size()>=limit)break;
   std::vector<Position> free;
   for(auto hit:c.hits){auto& row=used[hit.section];if(std::all_of(row.begin()+hit.at,row.begin()+hit.at+c.length,[](int i){return i<0;}))free.push_back(hit);}
   if(free.size()<2||int64_t(free.size()-1)*c.bytes-3-int64_t(free.size())*3<=0)continue;
   const auto id=int(lengths.size());lengths.push_back(c.length);
   for(auto hit:free)std::fill_n(used[hit.section].begin()+hit.at,c.length,id);
  }
  Plan result=common;std::map<Bytes,unsigned> pool;
  for(unsigned s=0;s<rows.size();++s){
   const auto& row=rows[s];const auto& labels=used[s];std::vector<Order> order;
   for(unsigned at=0;at<row.size();){
    unsigned end=at+1;
    if(labels[at]>=0)end=at+lengths[unsigned(labels[at])];
    else while(end<row.size()&&labels[end]<0)++end;
    Bytes b;for(unsigned i=at;i<end;++i){const auto& x=tokens[row[i]];b.insert(b.end(),x.begin(),x.end());}b.push_back(127);
    auto [it,fresh]=pool.emplace(b,unsigned(result.blocks.size()));if(fresh)result.blocks.push_back(std::move(b));const auto id=it->second;
    if(!order.empty()&&order.back().block==id&&order.back().repeat<255)++order.back().repeat;else order.push_back({id,1});
    at=end;
   }
   result.orders.push_back(std::move(order));
  }
  if(result.blocks.size()>12000)continue;
  trimPackets(result);results.push_back(std::move(result));
 }
 return results;
}

inline Plan plan(const NativeResolvedInput& in,const DeepCompileOptions* work=nullptr,bool adaptive=true,bool extended=true,bool generated=false,unsigned denseThreshold=0,unsigned reservedFullPackets=0,bool extendedTokens=false){
 if(in.frames.empty()||in.frames.size()>250000)throw std::invalid_argument("Phrase timeline size");
 Plan common;common.generated=generated;common.extendedTokens=extendedTokens;common.denseThreshold=denseThreshold;common.sections=in.sections;common.shortWaitBase=adaptive?1:64;common.carryWait=adaptive||extended;
 if(common.sections.empty()){common.sections.push_back({unsigned(in.frames.size()),1});if(in.config.loop)common.loop=0;}
 else if(in.loopSection>=0)common.loop=unsigned(in.loopSection);
 if(common.sections.size()>254||common.loop!=255&&common.loop>=common.sections.size())throw std::invalid_argument("Phrase section count");
 unsigned covered=0;uint64_t totalFrames=0;
 for(auto sec:common.sections){
  if(sec.end<=covered||sec.end>in.frames.size()||!sec.repeats||sec.repeats>256)throw std::invalid_argument("Invalid phrase section");
  totalFrames+=uint64_t(sec.end-covered)*sec.repeats;covered=sec.end;
 }
 if(covered!=in.frames.size()||totalFrames>maxArrangementFrames)throw std::invalid_argument("Invalid phrase section coverage");

 // Intern whole packets once, including all repeated writes in their order.
 std::map<Bytes,unsigned> ids;std::vector<Bytes> literals;std::vector<unsigned> counts,sequence;
 sequence.reserve(in.frames.size());
 for(const auto& f:in.frames){
  if(work&&(sequence.size()&4095u)==0)work->update(unsigned(10ull*sequence.size()/in.frames.size()));
  if(f.size()>126)throw std::invalid_argument("Phrase frame write limit");
  if(f.size()>=common.shortWaitBase)common.shortWaitBase=adaptive?unsigned(f.size())+1:(f.size()<96?96:f.size()<112?112:127);
  Bytes b{uint8_t(f.size())};
  for(auto w:f){const unsigned reg=generated&&w.reg>=64?w.reg-64:w.reg;if(reg>=25&&(!in.config.dual||reg<32||reg>=57))throw std::invalid_argument("Invalid phrase SID register");b.push_back(w.reg);b.push_back(w.value);}
  auto [it,inserted]=ids.emplace(b,unsigned(literals.size()));
  if(inserted){literals.push_back(std::move(b));counts.push_back(0);}
  ++counts[it->second];sequence.push_back(it->second);
 }
 auto benefit=[&](unsigned i){return int64_t(counts[i]-1)*int64_t(literals[i].size()-1)-3;};
 std::vector<unsigned> rank;for(unsigned i=0;i<literals.size();++i)if(benefit(i)>0||(denseThreshold&&literals[i][0]>=denseThreshold))rank.push_back(i);
 std::sort(rank.begin(),rank.end(),[&](unsigned a,unsigned b){if(denseThreshold){bool da=literals[a][0]>=denseThreshold,db=literals[b][0]>=denseThreshold;if(da!=db)return da;if(da&&literals[a][0]!=literals[b][0])return literals[a][0]>literals[b][0];}return benefit(a)!=benefit(b)?benefit(a)>benefit(b):a<b;});
 // Full-packet and shape-only dictionaries compete for the same
 // opcodes (128 in the historical format; extended when short WAITs are disabled). Shapes share the register order while retaining every value as
 // an immediate operand; they help moving pitch/PWM/filter sequences.
 std::vector<Bytes> shapes(literals.size());for(unsigned i=0;i<literals.size();++i){
  auto& shape=shapes[i];if(!literals[i][0])continue;
  shape.push_back(uint8_t(literals[i][0]|128));for(unsigned j=1;j<literals[i].size();j+=2)shape.push_back(literals[i][j]);
 }
 // Test a range of exact granularities, including the musical clock and
 // multiples. Long repeated phrases use the same block even across sections.
 std::vector<unsigned> sizes{1,2,3,4,5,6,8,10,12,16,20,24,28,32,48,64,96,128,192,256,512};
 const unsigned grid=std::max(1u,unsigned(std::lround(in.config.stepFrames())));
 for(unsigned multiple:{1u,2u,3u,4u,6u,8u,12u,16u,32u})sizes.push_back(grid*multiple);
 std::sort(sizes.begin(),sizes.end());sizes.erase(std::unique(sizes.begin(),sizes.end()),sizes.end());
 Plan best;size_t bestSize=std::numeric_limits<size_t>::max();
 unsigned tried=0;
 const std::vector<unsigned> templateModes=in.frames.size()<=50000?std::vector<unsigned>{0,1,2}:std::vector<unsigned>{0,1};
 const unsigned attempts=unsigned((reservedFullPackets?3:15)*sizes.size()*templateModes.size());
 for(unsigned templateMode:templateModes)for(unsigned fullLimit:{0u,4u,8u,16u,32u,64u,96u,128u}){if(reservedFullPackets&&fullLimit!=reservedFullPackets)continue;if(!reservedFullPackets&&fullLimit!=0&&fullLimit<32)continue;
  common.packets.clear();
  std::vector<int> packet(literals.size(),-1),shapeToken(literals.size(),-1);
  for(unsigned i:rank){if(common.packets.size()==fullLimit)break;packet[i]=int(common.packets.size());common.packets.push_back(literals[i]);}
  // The same ordered register shape can have a mixture of constant and
  // varying values. Put invariant values in the dictionary descriptor.
  // This retains all repeated Gate/ADSR writes in their original order.
  std::map<Bytes,std::vector<unsigned>> groups;
  for(unsigned i=0;i<literals.size();++i)if(packet[i]<0&&!shapes[i].empty())groups[shapes[i]].push_back(i);
  struct Template {Bytes descriptor;std::vector<unsigned> members;int64_t score=0;};
  std::vector<Template> shapeRank;
  // Split a shape into value clusters if the saved immediate operands
  // exceed the extra template bytes. The bounded recursion is offline only.
  auto makeTemplate=[&](const Bytes& shape,const std::vector<unsigned>& members){
   unsigned n=shape[0]&127;Bytes desc{shape[0]};uint64_t use=0;
   for(auto i:members)use+=counts[i];
   for(unsigned j=0;j<n;++j){
    const auto value=literals[members.front()][2+2*j];
    const bool constant=(generated&&shape[j+1]>=64)||templateMode!=0&&std::all_of(members.begin(),members.end(),[&](auto i){return literals[i][2+2*j]==value;});
    desc.push_back(uint8_t(shape[j+1]|(constant?128:0)));
    if(constant)desc.push_back(value);
   }
   unsigned args=packetArgs(desc);
   if(!args)desc=literals[members.front()];
   const auto score=int64_t(use)*int64_t(2*n-args)-int64_t(desc.size()+2);
   return Template{std::move(desc),members,score};
  };
  auto splitTemplates=[&](auto&& self,const Bytes& shape,const std::vector<unsigned>& members,unsigned depth)->std::vector<Template>{
   auto item=makeTemplate(shape,members);
   int64_t bestScore=std::max<int64_t>(0,item.score);std::vector<Template> best;
   if(item.score>0)best.push_back(std::move(item));
   // Select the best single split, then optionally split its children.
   if(!depth||members.size()<2||members.size()>2048)return best;
   std::map<unsigned,std::vector<unsigned>> bestSplit;
   for(unsigned col=0;col<(shape[0]&127);++col){
    std::map<unsigned,std::vector<unsigned>> split;
    for(auto i:members){split[literals[i][2+2*col]].push_back(i);if(split.size()>8)break;}
    if(split.size()<2||split.size()>8)continue;
    int64_t score=0;for(auto& [v,list]:split)score+=std::max<int64_t>(0,makeTemplate(shape,list).score);
    // Each opcode slot competes with other templates: small estimated wins
    // are not enough to justify multiplying the descriptors.
    if(score>bestScore+int64_t(2*split.size())){bestScore=score-int64_t(2*split.size());bestSplit=std::move(split);}
   }
   if(!bestSplit.empty()){
    best.clear();for(auto& [v,list]:bestSplit){auto children=self(self,shape,list,depth-1);for(auto& child:children)best.push_back(std::move(child));}
   }
   return best;
  };
  for(auto& [shape,members]:groups){
   auto templates=splitTemplates(splitTemplates,shape,members,templateMode==2?2u:0u);
   for(auto& t:templates)shapeRank.push_back(std::move(t));
  }
  std::sort(shapeRank.begin(),shapeRank.end(),[](const auto& a,const auto& b){return a.score!=b.score?a.score>b.score:a.descriptor<b.descriptor;});
  std::vector<Bytes> arguments(literals.size());
  for(const auto& item:shapeRank){
   if(common.packets.size()==common.packetLimit())break;
   const int id=int(common.packets.size());common.packets.push_back(item.descriptor);
   for(auto i:item.members){
    if(!(item.descriptor[0]&128)){packet[i]=id;continue;}
    shapeToken[i]=id;unsigned desc=1;for(unsigned j=0;j<(item.descriptor[0]&127);++j){
     if(item.descriptor[desc++]&128)++desc;else arguments[i].push_back(literals[i][2+2*j]);
    }
   }
  }
  auto tokenBlock=[&](unsigned from,unsigned to){
   Bytes bytes;
   while(from<to){
    unsigned id=sequence[from++];
    if(literals[id][0]==0){unsigned n=1;while(from<to&&n<255&&sequence[from]==id){++from;++n;}if(!common.extendedTokens&&n<=127-common.shortWaitBase)bytes.push_back(uint8_t(common.shortWaitBase-1+n));else bytes.insert(bytes.end(),{0,uint8_t(n)});}
    else if(packet[id]>=0)bytes.push_back(common.packetToken(packet[id]));
    else if(shapeToken[id]>=0){bytes.push_back(common.packetToken(shapeToken[id]));bytes.insert(bytes.end(),arguments[id].begin(),arguments[id].end());}
    else bytes.insert(bytes.end(),literals[id].begin(),literals[id].end());
   }
   bytes.push_back(127);return bytes;
  };
  for(unsigned grain:sizes)for(unsigned splitFirst:{0u,1u,2u}){
   if(work)work->update(10+unsigned(35ull*tried++/attempts));
  Plan p=common;std::map<Bytes,unsigned> pool;unsigned begin=0;uint64_t total=0;
  bool oversized=false;
  for(auto sec:p.sections){
   if(sec.end<=begin||sec.end>in.frames.size()||!sec.repeats||sec.repeats>256)throw std::invalid_argument("Invalid phrase section");
   total+=uint64_t(sec.end-begin)*sec.repeats;if(total>maxArrangementFrames)throw std::invalid_argument("Phrase arrangement too long");
   std::vector<Order> order;
   for(unsigned at=begin;at<sec.end;){
    const unsigned end=std::min(sec.end,at+((splitFirst&&at==begin&&grain>splitFirst)?splitFirst:(splitFirst&&at==begin+splitFirst&&grain>splitFirst)?grain-splitFirst:grain));
    auto bytes=tokenBlock(at,end);
    auto [it,inserted]=pool.emplace(bytes,unsigned(p.blocks.size()));
    if(inserted)p.blocks.push_back(std::move(bytes));
    const unsigned id=it->second;
    if(!order.empty()&&order.back().block==id&&order.back().repeat<255)++order.back().repeat;
    else order.push_back({id,1});
    at=end;
    if(work&&(at&4095u)==0)work->update(10+unsigned(35ull*(tried-1)/attempts));
    if(order.size()>12000||p.blocks.size()>12000){oversized=true;break;}
   }
   if(oversized)break;
   p.orders.push_back(std::move(order));begin=sec.end;
  }
  if(oversized)continue;
  if(begin!=in.frames.size())throw std::invalid_argument("Phrase section coverage");
  // Include all dictionary, order and pointer bytes. Fewer entries win ties
  // (less work at boundaries). Never select by raw data compression alone.
  trimPackets(p);const auto cost=p.dataSize();
  if(cost<bestSize){bestSize=cost;best=std::move(p);}
  }
  std::vector<Bytes> sectionStreams;unsigned prev=0;
  for(auto sec:common.sections){sectionStreams.push_back(tokenBlock(prev,sec.end));prev=sec.end;}
  for(auto& p:variablePlans(common,sectionStreams,work,10+unsigned(35ull*tried/attempts),extended)){
   const auto cost=p.dataSize();if(cost<bestSize){bestSize=cost;best=std::move(p);}
  }
 }
 if(bestSize>0x9000)throw std::invalid_argument("Phrase image exceeds safe RAM");
 return best;
}
// Immutable byte records can alias an identical substring of another
// record. Both readers start at their own pointer and know their format;
// no runtime decompression, extra BSS, or extra musical event is needed.
struct PackedRecords{Bytes data;std::vector<unsigned> offset;};
inline PackedRecords packRecords(const std::vector<Bytes>& records){
 PackedRecords result;result.offset.resize(records.size());
 std::vector<unsigned> ids;ids.reserve(records.size());for(unsigned i=0;i<records.size();++i)ids.push_back(i);
 if(records.size()<=512){
  std::stable_sort(ids.begin(),ids.end(),[&](unsigned a,unsigned b){return records[a].size()>records[b].size();});
  for(auto i:ids){const auto& b=records[i];
   auto found=std::search(result.data.begin(),result.data.end(),b.begin(),b.end());
   if(found!=result.data.end()){result.offset[i]=unsigned(found-result.data.begin());continue;}
   unsigned overlap=unsigned(std::min(b.size(),result.data.size()));
   while(overlap&&!std::equal(b.begin(),b.begin()+overlap,result.data.end()-overlap))--overlap;
   result.offset[i]=unsigned(result.data.size()-overlap);result.data.insert(result.data.end(),b.begin()+overlap,b.end());
  }
 }else{
  // Large sets: linear packing after a reverse lexical sort shares suffixes.
  std::sort(ids.begin(),ids.end(),[&](unsigned a,unsigned b){return std::lexicographical_compare(records[b].rbegin(),records[b].rend(),records[a].rbegin(),records[a].rend());});
  unsigned prev=~0u;
  for(auto i:ids){const auto& b=records[i];
   if(prev!=~0u&&records[prev].size()>=b.size()&&std::equal(b.rbegin(),b.rend(),records[prev].rbegin()))
    result.offset[i]=result.offset[prev]+unsigned(records[prev].size()-b.size());
   else{result.offset[i]=unsigned(result.data.size());result.data.insert(result.data.end(),b.begin(),b.end());}
   prev=i;
  }
 }
 return result;
}
// Offline-only packing. Greedily merge the largest suffix/prefix overlap
// after removing contained records; no decoder or playback changes.
inline PackedRecords packRecordsOverlapped(const std::vector<Bytes>& records,const DeepCompileOptions* work=nullptr){
 auto old=packRecords(records);
 if(records.size()<2||records.size()>384||old.data.size()>40000)return old;
 std::vector<Bytes> strings;
 std::set<Bytes> unique(records.begin(),records.end());
 std::vector<Bytes> ranked(unique.begin(),unique.end());
 std::stable_sort(ranked.begin(),ranked.end(),[](auto& a,auto& b){return a.size()>b.size();});
 for(auto& b:ranked)if(!b.empty()&&std::none_of(strings.begin(),strings.end(),[&](auto& a){return std::search(a.begin(),a.end(),b.begin(),b.end())!=a.end();}))strings.push_back(b);
 if(strings.empty())return old;
 const unsigned n=strings.size();std::vector<std::vector<unsigned>> overlap(n,std::vector<unsigned>(n));
 auto calculate=[](const Bytes& a,const Bytes& b){unsigned k=std::min(a.size(),b.size());while(k&&!std::equal(a.end()-k,a.end(),b.begin()))--k;return k;};
 for(unsigned a=0;a<n;++a){if(work&&(a&15u)==0)work->update(45);for(unsigned b=0;b<n;++b)if(a!=b)overlap[a][b]=calculate(strings[a],strings[b]);}
 std::vector<bool> live(n,true);
 for(unsigned count=n;count>1;--count){
  if(work&&(count&15u)==0)work->update(45);
  unsigned a=n,b=n,k=0;for(unsigned i=0;i<n;++i)if(live[i])for(unsigned j=0;j<n;++j)if(live[j]&&i!=j&&(a==n||overlap[i][j]>k)){a=i;b=j;k=overlap[i][j];}
  if(!k)break;
  strings[a].insert(strings[a].end(),strings[b].begin()+k,strings[b].end());live[b]=false;
  for(unsigned j=0;j<n;++j)if(live[j]&&j!=a){overlap[a][j]=calculate(strings[a],strings[j]);overlap[j][a]=calculate(strings[j],strings[a]);}
 }
 PackedRecords out;out.offset.resize(records.size());
 for(unsigned i=0;i<n;++i)if(live[i])out.data.insert(out.data.end(),strings[i].begin(),strings[i].end());
 if(out.data.size()>=old.data.size())return old;
 for(unsigned i=0;i<records.size();++i){auto& b=records[i];auto found=std::search(out.data.begin(),out.data.end(),b.begin(),b.end());if(found==out.data.end()&&!b.empty())throw std::logic_error("Packing mismatch");out.offset[i]=found-out.data.begin();}
 return out;
}
inline Program emit(const NativeResolvedInput& in,const Plan& p,const Generated* gen=nullptr){
 if(p.extendedTokens)throw std::invalid_argument("Extended tokens require the independent-stream backend");
 native61::Assembler a;const bool compact=p.compactOrders(),mixed=p.mixedPackets();
 const unsigned sources=gen?unsigned(gen->tables.front().size()):0;
 if(p.generated!=bool(gen)||gen&&gen->periods.size()!=p.sections.size())throw std::invalid_argument("Invalid phase plan");
 auto writeSid=[&](const std::string& tag){if(gen){a.emit({0xe0,64});a.branch(0x90,tag);a.emit({0x8a,0x29,63,0xaa});a.op(0xbd,"genByReg");a.mark(tag);}a.emit({0x9d,0,0xd4});};
 auto reserveByte=[&](const std::string& n,unsigned& state){a.mark(n,state++);};
 auto loopBranch=[&](const std::string& target){
  if(((a.pc()+2)>>8)==(a.labels.at(target)>>8))a.branch(0xd0,target);
  else{
   // A taken branch across a page performs a dummy read on the old page.
   // Tiny packed images may not own that address; use BEQ + JMP instead.
   a.emit({0xf0,3});a.jump(target);
  }
 };

 // Same tested standalone PRG bootstrap as the existing direct export.
 a.emit({0x0b,0x08,10,0,0x9e,'2','0','6','1',0,0,0});
 a.emit({0x78,0xd8,0xa9,0x35,0x85,0x01,0xa9,0});a.call("init");
 if(in.config.usesCia()){
  a.emit({0xad,0x11,0xd0,0x29,0xef,0x8d,0x11,0xd0});
  if(in.config.projectMode==Config::ProjectMode::musicCia)a.emit({0xa9,0,0x8d,0x15,0xd0,0x8d,0x1a,0xd0,0x8d,0x20,0xd0,0x8d,0x21,0xd0});
  a.mark("ciaWait");a.emit({0xad,0x0d,0xdc,0x29,1});a.branch(0xf0,"ciaWait");a.call("play");a.jump("ciaWait");
 }else{
  if(in.config.projectMode==Config::ProjectMode::gameRaster){a.mark("rasterWait");a.emit({0xad,0x11,0xd0});a.branch(0x10,"rasterWait");a.mark("rasterWrap");a.emit({0xad,0x11,0xd0});a.branch(0x30,"rasterWrap");a.call("play");a.jump("rasterWait");}else{a.mark("rasterWait");a.emit({0xad,0x11,0xd0});a.branch(0x30,"rasterWait");a.emit({0xad,0x12,0xd0});a.branch(0xd0,"rasterWait");a.call("play");
  a.mark("rasterLeave");a.emit({0xad,0x12,0xd0});a.branch(0xf0,"rasterLeave");a.jump("rasterWait");}
 }
 a.mark("init");
 if(in.config.usesCia()){a.call("initCore");emitCiaTimer(in.config,[&](std::initializer_list<unsigned> v){a.emit(v);});a.emit({0x60});a.mark("initCore");}a.emit({0x08,0xd8,0xa9,0,0xa2,24});a.mark("clearSid");a.emit({0x9d,0,0xd4});if(in.config.dual)a.emit({0x9d,0x20,0xd4});a.emit({0xca});a.branch(0x10,"clearSid");
 for(auto n:{"section","wait","tickLo","tickHi"})a.op(0x8d,n);
 a.call("newSection");a.emit({0x28,0x60});
 a.mark("play");a.emit({0x08,0xd8});a.call("decode");
 if(gen){a.op(0xee,"phase");a.op(0xad,"phase");a.mark("phaseLimit");a.emit({0xc9,0});a.branch(0xd0,"phaseDone");a.emit({0xa9,0});a.op(0x8d,"phase");a.mark("phaseDone");}
 a.op(0xee,"tickLo");a.branch(0xd0,"playDone");a.op(0xee,"tickHi");a.mark("playDone");a.emit({0x28,0x60});
 a.mark("newSection");a.op(0xae,"section");a.op(0xbd,"sectionRepeats");a.op(0x8d,"sectionRepeat");
 if(gen){
  a.op(0xbd,"phaseLengths");a.op(0x8d,"phaseLimit",1);
  for(unsigned i=0;i<sources;++i){auto n=std::to_string(i);a.op(0xbd,"genLo"+n);a.op(0x8d,"genRead"+n,1);a.op(0xbd,"genHi"+n);a.op(0x8d,"genRead"+n,2);}
 }
 a.mark("resetOrder");a.op(0xae,"section");a.op(0xbd,"sectionLo");a.op(0x8d,"readOrder",1);a.op(0xbd,"sectionHi");a.op(0x8d,"readOrder",2);a.emit({0xa9,0});a.op(0x8d,"blockRepeat");if(gen)a.op(0x8d,"phase");a.emit({0x60});
 a.mark("decode");if(p.loop==255){a.op(0xad,"section");a.emit({0xc9,unsigned(p.sections.size())});a.branch(0xd0,"checkWait");a.emit({0x60});}
 a.mark("checkWait");a.op(0xad,"wait");a.branch(0xf0,"nextToken");a.op(0xce,"wait");a.emit({0x60});
 a.mark("nextToken");a.op(0xad,"blockRepeat");a.branch(0xd0,"readToken");a.jump("nextOrder");
 a.mark("readToken");a.call("readBlock");a.emit({0xc9,128});a.branch(0xb0,"packet");a.emit({0xc9,127});a.branch(0xd0,"literalOrWait");a.jump("endBlock");
 a.mark("literalOrWait");
 // CMP sets carry on the WAIT path. readBlock uses LDA/INC/branches,
 // none changes carry, so the long WAIT path can reuse CMP #0 carry too.
 // Keep the historical writer available for strict cycle-budget comparison.
 if(p.shortWaitBase<127){a.emit({0xc9,p.shortWaitBase});a.branch(0x90,"longWaitOrLiteral");if(!p.carryWait)a.emit({0x38});a.emit({0xe9,p.shortWaitBase});a.op(0x8d,"wait");a.emit({0x60});a.mark("longWaitOrLiteral");}
 a.emit({0xc9,0});a.branch(0xd0,"literal");
 a.call("readBlock");if(!p.carryWait)a.emit({0x38});a.emit({0xe9,1});a.op(0x8d,"wait");a.emit({0x60});
 // Literal register/value pairs; no flattened write buffer.
 a.mark("literal");a.op(0x8d,"writesLeft");if(gen)a.call("prepareGenerated");
 a.mark("literalLoop");a.call("readBlock");a.emit({0xaa});a.call("readBlock");
 writeSid("literalWrite");a.op(0xce,"writesLeft");loopBranch("literalLoop");a.emit({0x60});
 // Shared packet: direct ordered writes. Y advances two bytes per full packet
 // write, so compare with the patched last byte instead of decrementing RAM.
 a.mark("packet");
 if(gen){a.emit({0x48});a.call("prepareGenerated");a.emit({0x68});}
 a.emit({0x29,127,0xaa});a.op(0xbd,"packetLo");for(auto n:{"packetCount","packetReg","packetVal","shapeReg"})a.op(0x8d,n,1);if(mixed)a.op(0x8d,"shapeConst",1);
 a.op(0xbd,"packetHi");for(auto n:{"packetCount","packetReg","packetVal","shapeReg"})a.op(0x8d,n,2);if(mixed)a.op(0x8d,"shapeConst",2);
 a.emit({0xa0,0});a.mark("packetCount");a.emit({0xb9,0xff,0xff,0xc9,128});a.branch(0xb0,"shape");a.emit({0x0a});a.op(0x8d,"packetEnd",1);
 a.mark("packetLoop");a.emit({0xc8});a.mark("packetReg");a.emit({0xb9,0xff,0xff,0xaa,0xc8});a.mark("packetVal");a.emit({0xb9,0xff,0xff});writeSid("packetWrite");
 a.mark("packetEnd");a.emit({0xc0,0xff});loopBranch("packetLoop");a.emit({0x60});
 a.mark("shape");a.emit({0x29,127});a.op(0x8d,"writesLeft");
 a.mark("shapeLoop");a.emit({0xc8});a.mark("shapeReg");a.emit({0xb9,0xff,0xff});
 if(mixed){a.branch(0x10,"shapeVariable");a.emit({0x29,127,0xaa,0xc8});a.mark("shapeConst");a.emit({0xb9,0xff,0xff});a.jump("shapeWrite");a.mark("shapeVariable");}
 a.emit({0xaa});a.call("readBlock");if(mixed)a.mark("shapeWrite");writeSid("shapeValueWrite");a.op(0xce,"writesLeft");loopBranch("shapeLoop");a.emit({0x60});
 a.mark("endBlock");a.op(0xce,"blockRepeat");a.branch(0xf0,"nextOrder");
 a.op(0xad,"blockLo");a.op(0x8d,"readBlock",1);a.op(0xad,"blockHi");a.op(0x8d,"readBlock",2);a.jump("readToken");
 a.mark("nextOrder");a.call("readOrder");a.emit({0xc9,0});a.branch(0xf0,"endSection");
 if(compact){
  a.emit({0xaa,0xa9,1,0xe0,128});a.branch(0x90,"once");a.call("readOrder");a.mark("once");a.op(0x8d,"blockRepeat");
  a.emit({0x8a,0x29,127,0xaa,0xca});a.op(0xbd,"blockPtrLo");a.op(0x8d,"blockLo");a.op(0x8d,"readBlock",1);
  a.op(0xbd,"blockPtrHi");a.op(0x8d,"blockHi");a.op(0x8d,"readBlock",2);
 }else{
  a.op(0x8d,"blockRepeat");a.call("readOrder");a.op(0x8d,"blockLo");a.op(0x8d,"readBlock",1);a.call("readOrder");a.op(0x8d,"blockHi");a.op(0x8d,"readBlock",2);
 }a.jump("readToken");
 a.mark("endSection");a.op(0xce,"sectionRepeat");a.branch(0xf0,"advanceSection");a.call("resetOrder");a.jump("nextOrder");
 a.mark("advanceSection");a.op(0xee,"section");a.op(0xad,"section");a.emit({0xc9,unsigned(p.sections.size())});a.branch(0xd0,"nextSection");
 if(p.loop==255){a.emit({0x60});}
 else{a.emit({0xa9,p.loop});a.op(0x8d,"section");}
 a.mark("nextSection");a.call("newSection");a.jump("nextOrder");
 for(auto name:{"readBlock","readOrder"}){
  std::string n=name;a.mark(n);a.emit({0xad,0xff,0xff});a.op(0xee,n,1);a.branch(0xd0,n+"Done");a.op(0xee,n,2);a.mark(n+"Done");a.emit({0x60});
 }
 std::vector<unsigned> packetAt,blockAt,orderAt;
 if(gen){
  a.mark("prepareGenerated");a.op(0xae,"phase");
  for(unsigned i=0;i<sources;++i){a.mark("genRead"+std::to_string(i));a.emit({0xbd,0xff,0xff});
   for(unsigned reg=0;reg<gen->source.size();++reg)if(gen->source[reg]==int(i))a.op(0x8d,"genByReg",reg);
  }
  a.emit({0x60});

 }

 // Preserve logical IDs, even if a packet and a block share physical bytes.
 std::vector<Bytes> records=p.packets;const auto packetRecords=records.size();
 records.insert(records.end(),p.blocks.begin(),p.blocks.end());
 const auto tableStart=records.size();if(gen)for(const auto& row:gen->tables)for(const auto& table:row)records.push_back(table);
 auto packed=packRecords(records);const auto recordsStart=a.pc();
 for(unsigned i=0;i<packetRecords;++i)packetAt.push_back(recordsStart+packed.offset[i]);
 for(unsigned i=0;i<p.blocks.size();++i)blockAt.push_back(recordsStart+packed.offset[packetRecords+i]);
 a.bytes.insert(a.bytes.end(),packed.data.begin(),packed.data.end());
 a.mark("packetLo");for(unsigned x:packetAt)a.emit({x&255});a.mark("packetHi");for(unsigned x:packetAt)a.emit({x>>8});
 if(compact){a.mark("blockPtrLo");for(auto x:blockAt)a.emit({x&255});a.mark("blockPtrHi");for(auto x:blockAt)a.emit({x>>8});}
 std::vector<Bytes> orderRecords;
 for(const auto& order:p.orders){
  Bytes bytes;for(auto x:order){
   if(compact){bytes.push_back(uint8_t(unsigned(x.block+1)|(x.repeat==1?0u:128u)));if(x.repeat!=1)bytes.push_back(uint8_t(x.repeat));}
   else{auto ptr=blockAt.at(x.block);bytes.push_back(uint8_t(x.repeat));bytes.push_back(uint8_t(ptr));bytes.push_back(uint8_t(ptr>>8));}
  }
  bytes.push_back(0);orderRecords.push_back(std::move(bytes));
 }
 auto packedOrders=packRecords(orderRecords);const auto ordersStart=a.pc();for(auto x:packedOrders.offset)orderAt.push_back(ordersStart+x);
 a.bytes.insert(a.bytes.end(),packedOrders.data.begin(),packedOrders.data.end());
 a.mark("sectionLo");for(unsigned x:orderAt)a.emit({x&255});a.mark("sectionHi");for(unsigned x:orderAt)a.emit({x>>8});
 a.mark("sectionRepeats");for(auto s:p.sections)a.emit({s.repeats&255});
 if(gen){
  a.mark("phaseLengths");for(unsigned period:gen->periods)a.emit({period&255});
  for(unsigned i=0;i<sources;++i)for(bool hi:{false,true}){
   a.mark(std::string(hi?"genHi":"genLo")+std::to_string(i));
   for(unsigned s=0;s<p.sections.size();++s){unsigned ptr=recordsStart+packed.offset[tableStart+s*sources+i];a.emit({hi?ptr>>8:ptr&255});}
  }
 }
 a.bytes.insert(a.bytes.end(),biscot::nativeSidLengthTag.begin(),biscot::nativeSidLengthTag.end());a.bytes.resize(a.bytes.size()+8,0);
 const unsigned loadedEnd=a.pc();unsigned state=loadedEnd;
 for(auto n:{"section","sectionRepeat","wait","tickLo","tickHi","blockRepeat","blockLo","blockHi","writesLeft"})reserveByte(n,state);
 if(gen){
  reserveByte("phase",state);
  const auto lo=unsigned(std::find_if(gen->source.begin(),gen->source.end(),[](int id){return id>=0;})-gen->source.begin());
  const auto hi=unsigned(gen->source.rend()-std::find_if(gen->source.rbegin(),gen->source.rend(),[](int id){return id>=0;}));
  if(lo>=hi||hi>gen->source.size())throw std::invalid_argument("Invalid phase register span");
  a.mark("genByReg",state-lo);state+=hi-lo;
 }
 if(state>0x9c00)throw std::invalid_argument("Phrase code and state exceed safe RAM");
 a.resolve();Program out;out.config=in.config;out.config.loop=p.loop!=255;out.config.bufferedWrites=false;
 out.arranged=!in.sections.empty();out.init=uint16_t(a.labels.at("init"));out.play=uint16_t(a.labels.at("play"));out.tickAddress=uint16_t(a.labels.at("tickLo"));
 out.image=std::move(a.bytes);out.bssBytes=state-loadedEnd;out.freePageStart=uint8_t((state+255)>>8);out.freePageCount=uint8_t(0xa0-out.freePageStart);out.zeroPageBytes=0;
 out.monitor.used=unsigned(out.image.size())+out.bssBytes;out.monitor.total=0xa000-loadAddress;out.profile=ExportProfile::fast;out.nativePhraseKernel=true;out.nativeModulationKernel=bool(gen);
 out.rowFrames=in.rowFrames;out.patternFrames=in.patternFrames;out.orderFrames=in.orderFrames;native61::finishDiagnostics(out,in);return out;
}
} // namespace
