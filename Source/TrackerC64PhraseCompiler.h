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
struct Order {unsigned block=0,repeat=1;};
struct Plan {
 std::vector<Bytes> packets,blocks;
 std::vector<std::vector<Order>> orders;
 std::vector<Section> sections;
 unsigned loop=255;
 size_t dataSize()const {
  size_t n=sections.size()*4+packets.size()*2;
  for(const auto& x:packets)n+=x.size();
  for(const auto& x:blocks)n+=x.size();
  for(const auto& x:orders)n+=x.size()*3;
  return n;
 }
};
inline Plan plan(const NativeResolvedInput& in,const DeepCompileOptions* work=nullptr){
 if(in.frames.empty()||in.frames.size()>250000)throw std::invalid_argument("Phrase timeline size");
 Plan common;common.sections=in.sections;
 if(common.sections.empty()){common.sections.push_back({unsigned(in.frames.size()),1});if(in.config.loop)common.loop=0;}
 else if(in.loopSection>=0)common.loop=unsigned(in.loopSection);
 if(common.sections.size()>254||common.loop!=255&&common.loop>=common.sections.size())throw std::invalid_argument("Phrase section count");
 // Intern whole packets once, including all repeated writes in their order.
 std::map<Bytes,unsigned> ids;std::vector<Bytes> literals;std::vector<unsigned> counts,sequence;
 sequence.reserve(in.frames.size());
 for(const auto& f:in.frames){
  if(work&&(sequence.size()&4095u)==0)work->update(unsigned(10ull*sequence.size()/in.frames.size()));
  if(f.size()>126)throw std::invalid_argument("Phrase frame write limit");
  Bytes b{uint8_t(f.size())};
  for(auto w:f){if(w.reg>=25&&(!in.config.dual||w.reg<32||w.reg>=57))throw std::invalid_argument("Invalid phrase SID register");b.push_back(w.reg);b.push_back(w.value);}
  auto [it,inserted]=ids.emplace(b,unsigned(literals.size()));
  if(inserted){literals.push_back(std::move(b));counts.push_back(0);}
  ++counts[it->second];sequence.push_back(it->second);
 }
 auto benefit=[&](unsigned i){return int64_t(counts[i]-1)*int64_t(literals[i].size()-1)-3;};
 std::vector<unsigned> rank;for(unsigned i=0;i<literals.size();++i)if(benefit(i)>0)rank.push_back(i);
 std::sort(rank.begin(),rank.end(),[&](unsigned a,unsigned b){return benefit(a)!=benefit(b)?benefit(a)>benefit(b):a<b;});
 // Full-packet and shape-only dictionaries compete for the same 128
 // opcodes. Shapes share the register order while retaining every value as
 // an immediate operand; they help moving pitch/PWM/filter sequences.
 std::vector<Bytes> shapes(literals.size());for(unsigned i=0;i<literals.size();++i){
  auto& shape=shapes[i];if(!literals[i][0])continue;
  shape.push_back(uint8_t(literals[i][0]|128));for(unsigned j=1;j<literals[i].size();j+=2)shape.push_back(literals[i][j]);
 }
 // Test a range of exact granularities, including the musical clock and
 // multiples. Long repeated phrases use the same block even across sections.
 std::vector<unsigned> sizes{1,4,8,16,24,32,48,64,96,128,192,256,512};
 const unsigned grid=std::max(1u,unsigned(std::lround(in.config.stepFrames())));
 for(unsigned multiple:{1u,2u,3u,4u,6u,8u,12u,16u,32u})sizes.push_back(grid*multiple);
 std::sort(sizes.begin(),sizes.end());sizes.erase(std::unique(sizes.begin(),sizes.end()),sizes.end());
 Plan best;size_t bestSize=std::numeric_limits<size_t>::max();
 unsigned tried=0;
 for(unsigned fullLimit:{0u,32u,64u,96u,128u}){
  common.packets.clear();
  std::vector<int> packet(literals.size(),-1),shapeToken(literals.size(),-1);
  for(unsigned i:rank){if(common.packets.size()==fullLimit)break;packet[i]=int(common.packets.size());common.packets.push_back(literals[i]);}
  std::map<Bytes,uint64_t> shapeUse;
  for(unsigned i=0;i<literals.size();++i)if(packet[i]<0&&!shapes[i].empty())shapeUse[shapes[i]]+=counts[i];
  std::vector<std::pair<Bytes,uint64_t>> shapeRank(shapeUse.begin(),shapeUse.end());
  auto score=[](const auto& x){return int64_t(x.second)*int64_t(x.first.size()-1)-int64_t(x.first.size()+2);};
  std::sort(shapeRank.begin(),shapeRank.end(),[&](const auto& a,const auto& b){return score(a)!=score(b)?score(a)>score(b):a.first<b.first;});
  std::map<Bytes,int> shapeIds;
  for(const auto& item:shapeRank){if(common.packets.size()==128||score(item)<=0)break;shapeIds[item.first]=int(common.packets.size());common.packets.push_back(item.first);}
  for(unsigned i=0;i<literals.size();++i)if(packet[i]<0){auto it=shapeIds.find(shapes[i]);if(it!=shapeIds.end())shapeToken[i]=it->second;}
  auto tokenBlock=[&](unsigned from,unsigned to){
   Bytes bytes;
   while(from<to){
    unsigned id=sequence[from++];
    if(literals[id][0]==0){unsigned n=1;while(from<to&&n<255&&sequence[from]==id){++from;++n;}bytes.insert(bytes.end(),{0,uint8_t(n)});}
    else if(packet[id]>=0)bytes.push_back(uint8_t(128+packet[id]));
    else if(shapeToken[id]>=0){bytes.push_back(uint8_t(128+shapeToken[id]));for(unsigned j=2;j<literals[id].size();j+=2)bytes.push_back(literals[id][j]);}
    else bytes.insert(bytes.end(),literals[id].begin(),literals[id].end());
   }
   bytes.push_back(127);return bytes;
  };
  for(unsigned grain:sizes){
   if(work)work->update(10+unsigned(35ull*tried++/(5*sizes.size())));
  Plan p=common;std::map<Bytes,unsigned> pool;unsigned begin=0;uint64_t total=0;
  bool oversized=false;
  for(auto sec:p.sections){
   if(sec.end<=begin||sec.end>in.frames.size()||!sec.repeats||sec.repeats>256)throw std::invalid_argument("Invalid phrase section");
   total+=uint64_t(sec.end-begin)*sec.repeats;if(total>maxArrangementFrames)throw std::invalid_argument("Phrase arrangement too long");
   std::vector<Order> order;
   for(unsigned at=begin;at<sec.end;){
    const unsigned end=std::min(sec.end,at+grain);
    auto bytes=tokenBlock(at,end);
    auto [it,inserted]=pool.emplace(bytes,unsigned(p.blocks.size()));
    if(inserted)p.blocks.push_back(std::move(bytes));
    const unsigned id=it->second;
    if(!order.empty()&&order.back().block==id&&order.back().repeat<255)++order.back().repeat;
    else order.push_back({id,1});
    at=end;
    if(work&&(at&4095u)==0)work->update(10+unsigned(35ull*(tried-1)/(5*sizes.size())));
    if(order.size()>12000||p.blocks.size()>12000){oversized=true;break;}
   }
   if(oversized)break;
   p.orders.push_back(std::move(order));begin=sec.end;
  }
  if(oversized)continue;
  if(begin!=in.frames.size())throw std::invalid_argument("Phrase section coverage");
  // Include all dictionary, order and pointer bytes. Fewer entries win ties
  // (less work at boundaries). Never select by raw data compression alone.
  const auto cost=p.dataSize();
  if(cost<bestSize){bestSize=cost;best=std::move(p);}
  }
 }
 if(bestSize>0x9000)throw std::invalid_argument("Phrase image exceeds safe RAM");
 return best;
}
inline Program emit(const NativeResolvedInput& in,const Plan& p){
 native61::Assembler a;
 auto reserveByte=[&](const std::string& n,unsigned& state){a.mark(n,state++);};
 // Same tested standalone PRG bootstrap as the existing direct export.
 a.emit({0x0b,0x08,10,0,0x9e,'2','0','6','1',0,0,0});
 a.emit({0x78,0xd8,0xa9,0x35,0x85,0x01,0xa9,0});a.call("init");
 a.mark("rasterWait");a.emit({0xad,0x11,0xd0});a.branch(0x30,"rasterWait");a.emit({0xad,0x12,0xd0});a.branch(0xd0,"rasterWait");a.call("play");
 a.mark("rasterLeave");a.emit({0xad,0x12,0xd0});a.branch(0xf0,"rasterLeave");a.jump("rasterWait");
 a.mark("init");a.emit({0x08,0xd8,0xa9,0,0xa2,24});a.mark("clearSid");a.emit({0x9d,0,0xd4});if(in.config.dual)a.emit({0x9d,0x20,0xd4});a.emit({0xca});a.branch(0x10,"clearSid");
 for(auto n:{"section","wait","finished","tickLo","tickHi","blockRepeat"})a.op(0x8d,n);
 a.call("newSection");a.emit({0x28,0x60});
 a.mark("play");a.emit({0x08,0xd8});a.call("decode");a.op(0xee,"tickLo");a.branch(0xd0,"playDone");a.op(0xee,"tickHi");a.mark("playDone");a.emit({0x28,0x60});
 a.mark("newSection");a.op(0xae,"section");a.op(0xbd,"sectionRepeats");a.op(0x8d,"sectionRepeat");
 a.mark("resetOrder");a.op(0xae,"section");a.op(0xbd,"sectionLo");a.op(0x8d,"readOrder",1);a.op(0xbd,"sectionHi");a.op(0x8d,"readOrder",2);a.emit({0xa9,0});a.op(0x8d,"blockRepeat");a.emit({0x60});
 a.mark("decode");a.op(0xad,"finished");a.branch(0xf0,"checkWait");a.emit({0x60});
 a.mark("checkWait");a.op(0xad,"wait");a.branch(0xf0,"nextToken");a.op(0xce,"wait");a.emit({0x60});
 a.mark("nextToken");a.op(0xad,"blockRepeat");a.branch(0xd0,"readToken");a.jump("nextOrder");
 a.mark("readToken");a.call("readBlock");a.emit({0xc9,128});a.branch(0xb0,"packet");a.emit({0xc9,127});a.branch(0xd0,"literalOrWait");a.jump("endBlock");
 a.mark("literalOrWait");a.emit({0xc9,0});a.branch(0xd0,"literal");
 a.call("readBlock");a.emit({0x38,0xe9,1});a.op(0x8d,"wait");a.emit({0x60});
 // Literal register/value pairs; no flattened write buffer.
 a.mark("literal");a.op(0x8d,"writesLeft");
 a.mark("literalLoop");a.call("readBlock");a.emit({0xaa});a.call("readBlock");a.emit({0x9d,0,0xd4});a.op(0xce,"writesLeft");a.branch(0xd0,"literalLoop");a.emit({0x60});
 // Shared packet: three self-modified read operands, then direct writes.
 a.mark("packet");a.emit({0x29,127,0xaa});a.op(0xbd,"packetLo");for(auto n:{"packetCount","packetReg","packetVal","shapeReg"})a.op(0x8d,n,1);
 a.op(0xbd,"packetHi");for(auto n:{"packetCount","packetReg","packetVal","shapeReg"})a.op(0x8d,n,2);
 a.emit({0xa0,0});a.mark("packetCount");a.emit({0xb9,0xff,0xff,0xc9,128});a.branch(0xb0,"shape");a.op(0x8d,"writesLeft");
 a.mark("packetLoop");a.emit({0xc8});a.mark("packetReg");a.emit({0xb9,0xff,0xff,0xaa,0xc8});a.mark("packetVal");a.emit({0xb9,0xff,0xff,0x9d,0,0xd4});
 a.op(0xce,"writesLeft");a.branch(0xd0,"packetLoop");a.emit({0x60});
 a.mark("shape");a.emit({0x29,127});a.op(0x8d,"writesLeft");
 a.mark("shapeLoop");a.emit({0xc8});a.mark("shapeReg");a.emit({0xb9,0xff,0xff,0xaa});a.call("readBlock");a.emit({0x9d,0,0xd4});a.op(0xce,"writesLeft");a.branch(0xd0,"shapeLoop");a.emit({0x60});
 a.mark("endBlock");a.op(0xce,"blockRepeat");a.branch(0xf0,"nextOrder");
 a.op(0xad,"blockLo");a.op(0x8d,"readBlock",1);a.op(0xad,"blockHi");a.op(0x8d,"readBlock",2);a.jump("readToken");
 a.mark("nextOrder");a.call("readOrder");a.emit({0xc9,0});a.branch(0xf0,"endSection");a.op(0x8d,"blockRepeat");
 a.call("readOrder");a.op(0x8d,"blockLo");a.op(0x8d,"readBlock",1);a.call("readOrder");a.op(0x8d,"blockHi");a.op(0x8d,"readBlock",2);a.jump("readToken");
 a.mark("endSection");a.op(0xce,"sectionRepeat");a.branch(0xf0,"advanceSection");a.call("resetOrder");a.jump("nextOrder");
 a.mark("advanceSection");a.op(0xee,"section");a.op(0xad,"section");a.emit({0xc9,unsigned(p.sections.size())});a.branch(0xd0,"nextSection");
 if(p.loop==255){a.emit({0xa9,1});a.op(0x8d,"finished");a.emit({0x60});}
 else{a.emit({0xa9,p.loop});a.op(0x8d,"section");}
 a.mark("nextSection");a.call("newSection");a.jump("nextOrder");
 for(auto name:{"readBlock","readOrder"}){
  std::string n=name;a.mark(n);a.emit({0xad,0xff,0xff});a.op(0xee,n,1);a.branch(0xd0,n+"Done");a.op(0xee,n,2);a.mark(n+"Done");a.emit({0x60});
 }
 std::vector<unsigned> packetAt,blockAt,orderAt;
 for(const auto& x:p.packets){packetAt.push_back(a.pc());a.bytes.insert(a.bytes.end(),x.begin(),x.end());}
 a.mark("packetLo");for(unsigned x:packetAt)a.emit({x&255});a.mark("packetHi");for(unsigned x:packetAt)a.emit({x>>8});
 for(const auto& x:p.blocks){blockAt.push_back(a.pc());a.bytes.insert(a.bytes.end(),x.begin(),x.end());}
 for(const auto& order:p.orders){orderAt.push_back(a.pc());for(auto x:order){a.emit({x.repeat});a.word(blockAt.at(x.block));}a.emit({0});}
 a.mark("sectionLo");for(unsigned x:orderAt)a.emit({x&255});a.mark("sectionHi");for(unsigned x:orderAt)a.emit({x>>8});
 a.mark("sectionRepeats");for(auto s:p.sections)a.emit({s.repeats&255});
 a.bytes.insert(a.bytes.end(),biscot::nativeSidLengthTag.begin(),biscot::nativeSidLengthTag.end());a.bytes.resize(a.bytes.size()+8,0);
 const unsigned loadedEnd=a.pc();unsigned state=loadedEnd;
 for(auto n:{"section","sectionRepeat","finished","wait","tickLo","tickHi","blockRepeat","blockLo","blockHi","writesLeft"})reserveByte(n,state);
 if(state>0x9c00)throw std::invalid_argument("Phrase code and state exceed safe RAM");
 a.resolve();Program out;out.config=in.config;out.config.loop=p.loop!=255;out.config.bufferedWrites=false;
 out.arranged=!in.sections.empty();out.init=uint16_t(a.labels.at("init"));out.play=uint16_t(a.labels.at("play"));out.tickAddress=uint16_t(a.labels.at("tickLo"));
 out.image=std::move(a.bytes);out.bssBytes=state-loadedEnd;out.freePageStart=uint8_t((state+255)>>8);out.freePageCount=uint8_t(0xa0-out.freePageStart);out.zeroPageBytes=0;
 out.monitor.used=unsigned(out.image.size())+out.bssBytes;out.monitor.total=0xa000-loadAddress;out.profile=ExportProfile::fast;out.nativePhraseKernel=true;
 out.rowFrames=in.rowFrames;out.patternFrames=in.patternFrames;native61::finishDiagnostics(out,in);return out;
}
} // namespace
