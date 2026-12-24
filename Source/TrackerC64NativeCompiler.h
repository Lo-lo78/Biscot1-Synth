// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "TrackerC64CompilerInput.h"
#include "TrackerC64NativeVerify.h"
#include "TrackerC64ResearchMath.h"
#include <tuple>
#include <optional>

namespace biscot::c64tracker {
namespace native61 {
// Local assembler: labels and writable operands are per compilation. Code
// and BSS addresses are fixed only after all tables have been emitted.
struct Assembler {
 std::vector<uint8_t> bytes;
 std::map<std::string,unsigned> labels;
 struct Fix {size_t at;std::string label;int offset;bool relative;};
 std::vector<Fix> fixes;
 unsigned pc()const{return loadAddress+unsigned(bytes.size());}
 void mark(const std::string& label,unsigned address=0){if(!labels.emplace(label,address?address:pc()).second)throw std::logic_error("Duplicate native symbol "+label);}
 void emit(std::initializer_list<unsigned> v){for(auto x:v){if(x>255)throw std::logic_error("Native byte overflow");bytes.push_back(uint8_t(x));}}
 void word(unsigned n){emit({n&255,n>>8});}
 void address(const std::string& name,int offset=0){fixes.push_back({bytes.size(),name,offset,false});word(0);}
 void op(unsigned opcode,const std::string& name,int offset=0){emit({opcode});address(name,offset);}
 void branch(unsigned opcode,const std::string& name){emit({opcode});fixes.push_back({bytes.size(),name,0,true});emit({0});}
 void jump(const std::string& name){op(0x4c,name);}
 void call(const std::string& name){op(0x20,name);}
 void resolve(){for(const auto& f:fixes){const int v=int(labels.at(f.label))+f.offset;if(f.relative){const int d=v-int(loadAddress+f.at+1);if(d< -128||d>127)throw std::logic_error("Native branch out of range: "+f.label);bytes[f.at]=uint8_t(d);}else{if(v<0||v>65535)throw std::logic_error("Native address overflow");bytes[f.at]=uint8_t(v);bytes[f.at+1]=uint8_t(v>>8);}}}
};
struct Packed {uint8_t mode=0,base=0;std::vector<uint8_t> data;}; // 0 raw, 1 constant, 2 packet runs, 3..5 nibble order 0..2
// Exact modulo-256 affine runs. DP optimizes the encoded byte count rather
// than quantizing frequency or discarding small variations.
inline Packed packRuns(const std::vector<uint8_t>& v,bool allowNibbles,bool preferSpeed){
 if(v.empty())return {1,0,{}};
 if(std::all_of(v.begin(),v.end(),[&](uint8_t b){return b==v.front();}))return {1,v.front(),{}};
 Packed best{0,0,v};
 const size_t n=v.size();
 std::vector<unsigned> costs(n+1);std::vector<uint8_t> kind(n),len(n);
 for(size_t i=n;i-->0;){
  unsigned score=std::numeric_limits<unsigned>::max();auto offer=[&](unsigned k,unsigned l,unsigned overhead){const auto cost=overhead+costs[i+l];if(cost<score){score=cost;kind[i]=uint8_t(k);len[i]=uint8_t(l);}};
  for(unsigned l=1;l<=128&&i+l<=n;++l)offer(0,l,l+1);
  if(i+1<n){
   const uint8_t step=uint8_t(v[i+1]-v[i]);unsigned l=2;
   while(l<64&&i+l<n&&uint8_t(v[i+l]-v[i+l-1])==step)++l;
   for(unsigned k=2;k<=l;++k)offer(step?2:1,k,step?3:2);
  }
  costs[i]=score;
 }
 if(costs[0]+(preferSpeed?unsigned(n/32+4):0)<best.data.size()){
  best={2,0,{}};best.data.reserve(costs[0]);
  for(size_t i=0;i<n;){const unsigned k=kind[i],l=len[i];if(k==0){best.data.push_back(uint8_t(l-1));best.data.insert(best.data.end(),v.begin()+i,v.begin()+i+l);}
   else{best.data.push_back(uint8_t((k==1?128:192)+l-1));best.data.push_back(v[i]);if(k==2)best.data.push_back(uint8_t(v[i+1]-v[i]));}i+=l;}
 }
 if(allowNibbles){
  auto residual=v;
  for(unsigned order=0;order<3;++order){
   std::array<unsigned,256> histogram{};for(auto q:residual)++histogram[q];
   unsigned covered=0,base=0,count=0;for(unsigned i=0;i<15;++i)count+=histogram[i];
   for(unsigned i=0;i<256;++i){if(count>covered){covered=count;base=i;}count-=histogram[i];count+=histogram[(i+15)&255];}
   const size_t bytes=(n+2*(n-covered)+1)/2;
   if(bytes+(preferSpeed?n/8+8:0)<best.data.size()){
    Packed p{uint8_t(3+order),uint8_t(base),{}};p.data.reserve(bytes);bool high=false;
    const auto put=[&](uint8_t q){if(!high)p.data.push_back(q);else p.data.back()|=uint8_t(q<<4);high=!high;};
    for(auto q:residual){const auto code=uint8_t(q-base);if(code<15)put(code);else{put(15);put(q&15);put(q>>4);}}
    best=std::move(p);
   }
   uint8_t prev=0;for(auto& q:residual){const auto old=q;q=uint8_t(q-prev);prev=old;}
  }
 }
 return best;
}
inline std::vector<uint8_t> unpack(const Packed& p,size_t n){
 std::vector<uint8_t> out;out.reserve(n);size_t i=0,nibble=0;uint8_t x=0,d=0;
 const auto get=[&](){return p.data.at(i++);};
 const auto nib=[&](){const auto pos=nibble++;return uint8_t((p.data.at(pos/2)>>(4*(pos&1)))&15);};
 if(p.mode==0){if(p.data.size()!=n)throw std::logic_error("Native raw stream size");return p.data;}
 if(p.mode==1){out.assign(n,p.base);return out;}
 if(p.mode==2){while(out.size()<n){const unsigned t=get(),l=t<128?t+1:(t&63)+1;if(t<128){for(unsigned j=0;j<l;++j)out.push_back(get());}else{uint8_t value=get(),step=t>=192?get():0;for(unsigned j=0;j<l;++j){out.push_back(value);value=uint8_t(value+step);}}}return out;}
 while(out.size()<n){auto q=nib();if(q==15){const uint8_t lo=nib();q=uint8_t(lo|(nib()<<4));}else q=uint8_t(q+p.base);
  if(p.mode==5){d=uint8_t(d+q);q=d;}if(p.mode>=4){x=uint8_t(x+q);q=x;}out.push_back(q);}
 return out;
}
struct SectionData {unsigned length=0,repeat=1;std::vector<Packed> streams;};
struct Plan {
 std::vector<uint8_t> registers; // dense stream ID -> SID register
 std::vector<std::vector<uint8_t>> shapes;
 std::vector<SectionData> sections;
 unsigned loop=255,maxWrites=0;bool nibble=false,packets=false;
};
inline Plan plan(const NativeResolvedInput& in,bool nibble,bool fast,const DeepCompileOptions* work,bool rawOnly=false){
 if(in.frames.empty()||in.frames.size()>maxArrangementFrames)throw std::invalid_argument("Native C64 empty or oversized arrangement");
 Plan p;std::array<bool,57> used{};std::map<std::vector<uint8_t>,unsigned> counts;
 for(const auto& f:in.frames){if(f.size()>126)throw std::invalid_argument("Native C64 too many writes per frame");p.maxWrites=std::max(p.maxWrites,unsigned(f.size()));std::vector<uint8_t> shape;shape.reserve(f.size());
  for(auto w:f){if(w.reg>=25&&(!in.config.dual||w.reg<32||w.reg>=57))throw std::invalid_argument("Native C64 invalid SID register");used[w.reg]=true;shape.push_back(w.reg);}++counts[shape];}
 std::array<unsigned,57> dense{};for(unsigned r=0;r<used.size();++r)if(used[r]){dense[r]=unsigned(p.registers.size());p.registers.push_back(uint8_t(r));}
 std::vector<std::pair<std::vector<uint8_t>,unsigned>> ranked(counts.begin(),counts.end());
 std::sort(ranked.begin(),ranked.end(),[](const auto& a,const auto& b){const auto score=[](const auto& x){return uint64_t(x.first.size()+1)*x.second;};return score(a)!=score(b)?score(a)>score(b):a.first<b.first;});
 std::map<std::vector<uint8_t>,unsigned> ids;
 for(const auto& [shape,count]:ranked){(void)count;if(p.shapes.size()==255)break;ids[shape]=unsigned(p.shapes.size());std::vector<uint8_t> s;for(auto r:shape)s.push_back(uint8_t(dense[r]));p.shapes.push_back(std::move(s));}
 auto sections=in.sections;if(sections.empty()){sections.push_back({unsigned(in.frames.size()),1});if(in.config.loop)p.loop=0;}else if(in.loopSection>=0)p.loop=unsigned(in.loopSection);
 if(sections.empty()||sections.size()>254||p.loop!=255&&p.loop>=sections.size())throw std::invalid_argument("Native C64 section descriptor limit");
 unsigned begin=0;size_t total=0;const unsigned streamCount=unsigned(p.registers.size()+1);
 for(unsigned sec=0;sec<sections.size();++sec){const auto section=sections[sec];if(section.end<=begin||section.end>in.frames.size()||section.end-begin>65534||!section.repeats||section.repeats>256)throw std::invalid_argument("Native C64 invalid section");
  total+=size_t(section.end-begin)*section.repeats;if(total>maxArrangementFrames)throw std::invalid_argument("Native C64 arrangement too long");
  std::vector<std::vector<uint8_t>> raw(streamCount);auto& tags=raw.back();
  for(unsigned i=begin;i<section.end;++i){const auto& f=in.frames[i];std::vector<uint8_t> shape;for(auto w:f){shape.push_back(w.reg);raw[dense[w.reg]].push_back(w.value);}
   if(auto it=ids.find(shape);it!=ids.end())tags.push_back(uint8_t(it->second));else{tags.push_back(255);tags.push_back(uint8_t(shape.size()));for(auto r:shape)tags.push_back(uint8_t(dense[r]));}}
  SectionData s;s.length=section.end-begin;s.repeat=section.repeats;
  for(unsigned j=0;j<raw.size();++j){if(work)work->update(25+unsigned((uint64_t(sec)*streamCount+j)*20/(sections.size()*streamCount)));
   auto packed=rawOnly&&!raw[j].empty()&&!std::all_of(raw[j].begin(),raw[j].end(),[&](uint8_t v){return v==raw[j].front();})?Packed{0,0,raw[j]}:packRuns(raw[j],nibble,fast);if(unpack(packed,raw[j].size())!=raw[j])throw std::logic_error("Native stream encoding mismatch");
   p.nibble|=packed.mode>=3;p.packets|=packed.mode==2;s.streams.push_back(std::move(packed));}
  p.sections.push_back(std::move(s));begin=section.end;
 }
 if(begin!=in.frames.size())throw std::invalid_argument("Native C64 unreferenced timeline");
 return p;
}
inline void finishDiagnostics(Program& out,const NativeResolvedInput& in){
 // Match Legacy duration metadata exactly without compiling the Legacy image.
 std::array<uint8_t,64> final{};std::array<bool,6> sounded{};
 for(const auto& f:in.frames)for(auto w:f){final[w.reg]=w.value;const unsigned c=w.reg/32,r=w.reg%32;if(r<21&&r%7==4&&(w.value&0xf1)>0x10&&(w.value&1))sounded[c*3+r/7]=true;}
 if(!in.compiledTail)for(unsigned i=0;i<(in.config.dual?6u:3u);++i){const unsigned o=(i/3)*32+(i%3)*7;if(sounded[i]&&(final[o+4]&0xf0)&&!(final[o+4]&1))out.previewReleaseSeconds=std::max(out.previewReleaseSeconds,releaseTimes[final[o+6]&15]*1000000./in.config.clock()+.05);}
 // Host diagnostics use the resolved source; actual verification below is
 // independent of Program::writesAt and executes the emitted bytes.
 out.independentStreams=true;out.streamFrames=in.frames;out.monitor.frameCycles.reserve(in.playCalls());out.recordSteps.reserve(in.playCalls());
 auto sections=in.sections;if(sections.empty())sections.push_back({unsigned(in.frames.size()),1});
 unsigned begin=0;for(unsigned sec=0;sec<sections.size();++sec){const auto& s=sections[sec];if(int(sec)==in.loopSection)out.loopFrame=unsigned(out.recordSteps.size());for(unsigned r=0;r<s.repeats;++r)for(unsigned t=begin;t<s.end;++t){out.recordSteps.push_back(t);out.monitor.frameCycles.push_back(0);}begin=s.end;}
}
inline Program emitProgram(const NativeResolvedInput& in,const Plan& p,bool buffered,unsigned specializedShapes=0){
 Assembler a;const unsigned streams=unsigned(p.registers.size()+1),shapeStream=streams-1;const auto nSections=unsigned(p.sections.size());
 const unsigned queueBytes=2*p.maxWrites;
 const unsigned specialized=buffered?0:std::min<unsigned>(specializedShapes,unsigned(p.shapes.size()));
 // PSID starts at Init. PRG starts with a BASIC SYS stub that banks BASIC
 // out (standalone loader only) and polls the video raster. Kernel Init and
 // Play never read/write $00/$01 and reserve only declared ordinary RAM.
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
 if(in.config.usesCia()){a.call("initCore");emitCiaTimer(in.config,[&](std::initializer_list<unsigned> v){a.emit(v);});a.emit({0x60});a.mark("initCore");}a.emit({0x08,0xd8,0xa9,0,0xa2,24});a.mark("clearSid");a.emit({0x9d,0x00,0xd4});if(in.config.dual)a.emit({0x9d,0x20,0xd4});a.emit({0xca});a.branch(0x10,"clearSid");
 // All BSS state that is read is initialized explicitly. The queue is
 // completely written before use; skipped/unused bytes are never read.
 for(auto name:{"section","remainingLo","remainingHi","finished","tickLo","tickHi","queueCount","queueReady"})a.op(0x8d,name);
 a.call("newSection");if(buffered)a.call("decodeFrame");a.emit({0x28,0x60});
 a.mark("play");
 if(buffered){
  // Identical nominal ordered writer to TEST32.60. Page-align queue in BSS.
  a.op(0xad,"queueReady");a.branch(0xd0,"haveFrame");a.emit({0x60});a.mark("haveFrame");
  a.op(0xad,"queueCount");a.branch(0xf0,"noWrites");a.emit({0xa0,0});a.mark("output");
  a.op(0xb9,"queue");a.emit({0xaa,0xc8});a.op(0xb9,"queue");a.emit({0xea,0x9d,0x00,0xd4,0xc8});a.op(0xcc,"queueCount");a.branch(0xd0,"output");a.mark("noWrites");
  a.call("bumpTick");a.emit({0x08,0xd8});a.call("decodeFrame");a.emit({0x28,0x60});
 }else{
  a.emit({0x08,0xd8});a.call("decodeFrame");a.call("bumpTick");a.emit({0x28,0x60});
 }
 a.mark("bumpTick");a.op(0xee,"tickLo");a.branch(0xd0,"tickDone");a.op(0xee,"tickHi");a.mark("tickDone");a.emit({0x60});
 a.mark("newSection");a.op(0xae,"section");a.op(0xbd,"repeats");a.op(0x8d,"repeatLeft");
 a.mark("loadSection");a.op(0xae,"section");a.op(0xbd,"lengthLo");a.op(0x8d,"remainingLo");a.op(0xbd,"lengthHi");a.op(0x8d,"remainingHi");
 // Descriptor is four parallel arrays of size streams: ptr low/high, mode, base.
 a.op(0xbd,"descriptorLo");for(auto name:{"loadLo","loadHi","loadMode","loadBase"})a.op(0x8d,name,1);
 a.op(0xbd,"descriptorHi");for(auto name:{"loadLo","loadHi","loadMode","loadBase"})a.op(0x8d,name,2);
 // X walks every descriptor byte, Y walks streams. Indexed absolute
 // operands share the descriptor base, so no page-crossing pointer writes.
 a.emit({0xa2,0,0xa0,0});a.mark("loadLoop");
 a.mark("loadLo");a.emit({0xbd,0,0});a.op(0x99,"ptrLo");a.emit({0xe8});
 a.mark("loadHi");a.emit({0xbd,0,0});a.op(0x99,"ptrHi");a.emit({0xe8});
 a.mark("loadMode");a.emit({0xbd,0,0});a.op(0x99,"mode");a.emit({0xe8});
 a.mark("loadBase");a.emit({0xbd,0,0});a.op(0x99,"base");a.emit({0xe8,0xa9,0});
 if(p.packets){a.op(0x99,"runLeft");}
 if(p.nibble){a.op(0x99,"nibPhase");a.op(0x99,"integral");a.op(0x99,"derivative");}
 a.emit({0xc8,0xc0,streams});a.branch(0xd0,"loadLoop");a.emit({0x60});
 a.mark("decodeFrame");a.emit({0xa9,0});if(buffered){a.op(0x8d,"queueReady");a.op(0x8d,"queueCount");}a.op(0xad,"finished");a.branch(0xf0,"notFinished");a.emit({0x60});a.mark("notFinished");
 a.op(0xad,"remainingLo");a.op(0x0d,"remainingHi");a.branch(0xd0,"frameReady");
 a.op(0xce,"repeatLeft");a.branch(0xf0,"nextSection");a.call("loadSection");a.jump("frameReady");
 a.mark("nextSection");a.op(0xee,"section");a.op(0xad,"section");a.emit({0xc9,nSections});a.branch(0xd0,"nextLoad");
 if(p.loop==255){a.emit({0xa9,1});a.op(0x8d,"finished");a.emit({0x60});}else{a.emit({0xa9,p.loop});a.op(0x8d,"section");}
 a.mark("nextLoad");a.call("newSection");
 a.mark("frameReady");
 a.op(0xad,"remainingLo");a.branch(0xd0,"decLo");a.op(0xce,"remainingHi");a.mark("decLo");a.op(0xce,"remainingLo");
 if(buffered){a.emit({0xa9,1});a.op(0x8d,"queueReady");}
 a.emit({0xa2,shapeStream});a.call("getValue");a.emit({0xc9,255});a.branch(0xf0,"literalShape");a.emit({0xaa});
 if(specialized){
  a.emit({0xe0,specialized});a.branch(0xb0,"genericShape");
  a.op(0xbd,"specialLo");a.op(0x8d,"specialJump",1);a.op(0xbd,"specialHi");a.op(0x8d,"specialJump",2);a.mark("specialJump");a.emit({0x4c,0,0});a.mark("genericShape");
 }
 a.op(0xbd,"shapeCount");a.op(0x8d,"writesLeft");a.branch(0xd0,"nonempty");a.emit({0x60});a.mark("nonempty");
 a.op(0xbd,"shapeLo");a.op(0x8d,"shapeRead",1);a.op(0xbd,"shapeHi");a.op(0x8d,"shapeRead",2);a.emit({0xa0,0});
 a.mark("shapeLoop");a.mark("shapeRead");a.emit({0xbe,0,0});a.call("getValue");a.call("write");a.emit({0xc8});a.op(0xce,"writesLeft");a.branch(0xd0,"shapeLoop");a.emit({0x60});
 a.mark("literalShape");a.call("getValue");a.op(0x8d,"writesLeft");a.branch(0xd0,"literalLoop");a.emit({0x60});
 a.mark("literalLoop");a.emit({0xa2,shapeStream});a.call("getValue");a.emit({0xaa});a.call("getValue");a.call("write");a.op(0xce,"writesLeft");a.branch(0xd0,"literalLoop");a.emit({0x60});
 a.mark("write");a.emit({0x48});a.op(0xbd,"registerMap");
 if(buffered){a.op(0xae,"queueCount");a.op(0x9d,"queue");a.emit({0xe8,0x68});a.op(0x9d,"queue");a.emit({0xe8});a.op(0x8e,"queueCount");}
 else a.emit({0xaa,0x68,0x9d,0x00,0xd4});
 a.emit({0x60});
 // X=stream ID, Y preserved by all readers. Return A=value. Raw streams
 // need no run state, constant streams need no data fetch or cursor.
 a.mark("getValue");a.op(0xbd,"mode");a.branch(0xd0,"notRaw");a.jump("fetch");
 a.mark("notRaw");a.emit({0xc9,1});a.branch(0xd0,"notConstant");a.op(0xbd,"base");a.emit({0x60});a.mark("notConstant");
 if(p.packets&&p.nibble){a.emit({0xc9,2});a.branch(0xf0,"packet");a.jump("nibbleValue");}
 else if(p.nibble)a.jump("nibbleValue");else if(p.packets)a.jump("packet");else a.emit({0x60});
 if(p.packets){
  a.mark("packet");a.op(0xbd,"runLeft");a.branch(0xd0,"havePacket");a.call("fetch");a.branch(0x30,"nonLiteral");
  a.emit({0x18,0x69,1});a.op(0x9d,"runLeft");a.emit({0xa9,0});a.op(0x9d,"runKind");a.jump("havePacket");
  a.mark("nonLiteral");a.op(0x9d,"runKind");a.emit({0x29,63,0x18,0x69,1});a.op(0x9d,"runLeft");a.call("fetch");a.op(0x9d,"runValue");
  a.emit({0xa9,0});a.op(0x9d,"runStep");a.op(0xbd,"runKind");a.emit({0xc9,192});a.branch(0x90,"havePacket");a.call("fetch");a.op(0x9d,"runStep");
  a.mark("havePacket");a.op(0xde,"runLeft");a.op(0xbd,"runKind");a.branch(0xd0,"runRepeat");a.jump("fetch");
  a.mark("runRepeat");a.op(0xbd,"runValue");a.emit({0x48,0x18});a.op(0x7d,"runStep");a.op(0x9d,"runValue");a.emit({0x68,0x60});
 }
 if(p.nibble){
  a.mark("nibbleValue");a.call("getNibble");a.emit({0xc9,15});a.branch(0xd0,"biased");a.call("getNibble");a.op(0x8d,"nibTemp");a.call("getNibble");a.emit({0x0a,0x0a,0x0a,0x0a});a.op(0x0d,"nibTemp");a.jump("integrate");
  a.mark("biased");a.emit({0x18});a.op(0x7d,"base");a.mark("integrate");a.emit({0x48});a.op(0xbd,"mode");a.emit({0xc9,3});a.branch(0xd0,"integrated");a.emit({0x68,0x60});a.mark("integrated");
  a.emit({0xc9,5});a.branch(0xd0,"firstOrder");a.emit({0x68,0x18});a.op(0x7d,"derivative");a.op(0x9d,"derivative");a.emit({0x48});
  a.mark("firstOrder");a.emit({0x68,0x18});a.op(0x7d,"integral");a.op(0x9d,"integral");a.emit({0x60});
  a.mark("getNibble");a.op(0xbd,"nibPhase");a.branch(0xd0,"highNibble");a.call("fetch");a.op(0x9d,"nibCache");a.op(0xfe,"nibPhase");a.emit({0x29,15,0x60});
  a.mark("highNibble");a.op(0xde,"nibPhase");a.op(0xbd,"nibCache");a.emit({0x4a,0x4a,0x4a,0x4a,0x60});
 }
 a.mark("fetch");a.op(0xbd,"ptrLo");a.op(0x8d,"readByte",1);a.op(0xbd,"ptrHi");a.op(0x8d,"readByte",2);a.op(0xfe,"ptrLo");a.branch(0xd0,"readByte");a.op(0xfe,"ptrHi");a.mark("readByte");a.emit({0xad,0,0,0x60});
 // Frequently used shapes can execute direct absolute SID stores. This
 // specializes on structurally observed write shapes, not a particular song.
 if(specialized){
  std::vector<unsigned> entries;
  for(unsigned i=0;i<specialized;++i){entries.push_back(a.pc());for(auto stream:p.shapes[i]){
   a.emit({0xa2,stream});a.call("getValue");a.emit({0x8d,p.registers[stream],0xd4});
  }a.emit({0x60});}
  a.mark("specialLo");for(auto address:entries)a.emit({address&255});
  a.mark("specialHi");for(auto address:entries)a.emit({address>>8});
 }
 // SID register order dictionaries; shape tables also store empty shapes.
 a.mark("registerMap");a.bytes.insert(a.bytes.end(),p.registers.begin(),p.registers.end());
 a.mark("shapeCount");for(const auto& s:p.shapes)a.emit({unsigned(s.size())});
 std::vector<unsigned> shapeAt;unsigned shAddress=a.pc()+unsigned(p.shapes.size()*2);for(const auto& s:p.shapes){shapeAt.push_back(shAddress);shAddress+=unsigned(s.size());}
 a.mark("shapeLo");for(auto x:shapeAt)a.emit({x&255});a.mark("shapeHi");for(auto x:shapeAt)a.emit({x>>8});for(const auto& s:p.shapes)a.bytes.insert(a.bytes.end(),s.begin(),s.end());
 // Immutable stream data pooled across sections/operators, including
 // exact substrings and suffix/prefix overlap. No runtime bookkeeping.
 std::map<std::vector<uint8_t>,unsigned> pool;std::vector<const std::vector<uint8_t>*> unique;
 for(const auto& section:p.sections)for(const auto& stream:section.streams)if(!stream.data.empty()&&pool.emplace(stream.data,0).second)unique.push_back(&stream.data);
 std::sort(unique.begin(),unique.end(),[](auto* a,auto* b){return a->size()!=b->size()?a->size()>b->size():*a<*b;});
 const auto poolStart=a.bytes.size();
 for(const auto* data:unique){
  const auto& d=*data;const auto first=a.bytes.begin()+poolStart;
  const auto hit=std::search(first,a.bytes.end(),d.begin(),d.end());
  if(hit!=a.bytes.end())pool[d]=loadAddress+unsigned(hit-a.bytes.begin());
  else {
   const size_t max=std::min(d.size(),a.bytes.size()-poolStart);
   size_t overlap=max;while(overlap&&!std::equal(d.begin(),d.begin()+overlap,a.bytes.end()-overlap))--overlap;
   pool[d]=a.pc()-unsigned(overlap);a.bytes.insert(a.bytes.end(),d.begin()+overlap,d.end());
  }
  if(a.pc()>0x9c00)throw std::invalid_argument("Native C64 streams exceed safe RAM");
 }
 std::vector<std::vector<unsigned>> addresses;
 for(const auto& section:p.sections){std::vector<unsigned> row;for(const auto& stream:section.streams)row.push_back(stream.data.empty()?loadAddress:pool.at(stream.data));addresses.push_back(std::move(row));}
 if(a.pc()+nSections*(4*streams+5)+biscot::nativeSidLengthTag.size()+8>0x9c00)throw std::invalid_argument("Native C64 section descriptors exceed safe RAM");
 std::vector<unsigned> descriptors;
 for(unsigned i=0;i<nSections;++i){descriptors.push_back(a.pc());for(unsigned j=0;j<streams;++j){const auto at=addresses[i][j];const auto& stream=p.sections[i].streams[j];a.emit({at&255,at>>8,stream.mode,stream.base});}}
 a.mark("descriptorLo");for(auto x:descriptors)a.emit({x&255});a.mark("descriptorHi");for(auto x:descriptors)a.emit({x>>8});
 a.mark("lengthLo");for(auto& s:p.sections)a.emit({s.length&255});a.mark("lengthHi");for(auto& s:p.sections)a.emit({s.length>>8});a.mark("repeats");for(auto& s:p.sections)a.emit({s.repeat&255});
 a.bytes.insert(a.bytes.end(),biscot::nativeSidLengthTag.begin(),biscot::nativeSidLengthTag.end());a.bytes.resize(a.bytes.size()+8,0);
 const unsigned loadedEnd=a.pc();unsigned state=loadedEnd;
 auto reserve=[&](const std::string& name,unsigned n=1){a.mark(name,state);state+=n;};
 for(auto n:{"section","remainingLo","remainingHi","finished","tickLo","tickHi","queueCount","queueReady","repeatLeft","writesLeft"})reserve(n);
 for(auto n:{"ptrLo","ptrHi","mode","base"})reserve(n,streams);
 if(p.packets)for(auto n:{"runLeft","runKind","runValue","runStep"})reserve(n,streams);
 if(p.nibble){for(auto n:{"nibPhase","nibCache","integral","derivative"})reserve(n,streams);reserve("nibTemp");}
 if(buffered){state=(state+255)&~255u;reserve("queue",std::max(2u,queueBytes));}
 // At least three full pages for a relocating driver. Never enter BASIC ROM.
 if(state>0x9c00)throw std::invalid_argument("Native C64 image and BSS exceed unbanked RAM (no Legacy fallback)");
 a.resolve();Program out;out.config=in.config;out.config.loop=p.loop!=255;out.config.bufferedWrites=buffered;
 out.arranged=!in.sections.empty();out.init=uint16_t(a.labels.at("init"));out.play=uint16_t(a.labels.at("play"));out.tickAddress=uint16_t(a.labels.at("tickLo"));
 out.image=std::move(a.bytes);out.bssBytes=state-loadedEnd;out.freePageStart=uint8_t((state+255)>>8);out.freePageCount=uint8_t(0xa0-out.freePageStart);out.zeroPageBytes=0;out.monitor.used=unsigned(out.image.size())+out.bssBytes;
 out.monitor.total=0xa000-loadAddress;out.profile=buffered?ExportProfile::compact:ExportProfile::fast;
 out.rowFrames=in.rowFrames;out.patternFrames=in.patternFrames;out.orderFrames=in.orderFrames;
 finishDiagnostics(out,in);
 return out;
}
} // namespace native61
} // namespace biscot::c64tracker
#include "TrackerC64PhraseCompiler.h"
#include "TrackerC64Modulation.h"
#include "TrackerC64LaneCompiler.h"
namespace biscot::c64tracker {

// Detect a repeated sequence of section bodies (A,B,A,B), not merely
// consecutive identical sections. Preserve the loop entry, all ordered
// writes and the original metadata; no new runtime decoder is needed.
inline std::optional<NativeResolvedInput> foldRepeatedSectionMotifs(const NativeResolvedInput& in){
 const auto n=in.sections.size();if(n<2||n>254)return {};
 std::vector<unsigned> start(n+1);std::vector<unsigned> ids(n);
 std::map<std::vector<uint8_t>,unsigned> pool;
 for(unsigned i=0;i<n;++i){
  auto sec=in.sections[i];if(sec.end<=start[i]||sec.end>in.frames.size()||!sec.repeats)return {};
  start[i+1]=sec.end;
  std::vector<uint8_t> key;
  for(unsigned t=start[i];t<start[i+1];++t){const auto& f=in.frames[t];if(f.size()>126)return {};key.push_back(uint8_t(f.size()));for(auto w:f){key.push_back(w.reg);key.push_back(w.value);}}
  auto [it,fresh]=pool.emplace(std::move(key),unsigned(pool.size()));ids[i]=it->second;
 }
 if(start.back()!=in.frames.size())return {};
 NativeResolvedInput out=in;out.frames.clear();out.sections.clear();out.sourceSpans.clear();out.loopSection=-1;
 bool changed=false;
 for(unsigned i=0;i<n;){
  if(int(i)==in.loopSection)out.loopSection=int(out.sections.size());
  unsigned bestLen=1,bestCount=1,bestSaving=0;
  // Only fold complete single-play sections. Never cross an actual loop
  // entry or the 16-bit decoder duration limit.
  const unsigned end=(in.loopSection>int(i))?unsigned(in.loopSection):unsigned(n);
  for(unsigned len=1;i+2*len<=end;++len){
   if(start[i+len]-start[i]>65534)break;
   bool plain=true;for(unsigned j=i;j<i+len;++j)plain&=in.sections[j].repeats==1;
   if(!plain)break;
   unsigned count=1;
   while(count<256&&i+(count+1)*len<=end){
    bool match=true;for(unsigned j=0;j<len;++j)if(in.sections[i+count*len+j].repeats!=1||ids[i+j]!=ids[i+count*len+j]){match=false;break;}
    if(!match)break;++count;
   }
   if(count<2)continue;
   unsigned saving=len*count-1;
   if(saving>bestSaving){bestSaving=saving;bestLen=len;bestCount=count;}
  }
  out.frames.insert(out.frames.end(),in.frames.begin()+start[i],in.frames.begin()+start[i+bestLen]);
  out.sections.push_back({unsigned(out.frames.size()),bestCount>1?bestCount:in.sections[i].repeats});
  changed|=bestCount>1;i+=bestLen*bestCount;
 }
 if(!changed||out.playCalls()!=in.playCalls())return {};
 return out;
}

inline Program compileGeneralNative(const NativeResolvedInput& in,ExportProfile profile,const DeepCompileOptions* work=nullptr,bool optimizePacking=false){
 if(profile==ExportProfile::legacy)throw std::invalid_argument("Legacy must be selected explicitly");
 const bool buffered=profile==ExportProfile::compact;
 const bool music=in.config.projectMode==Config::ProjectMode::musicCia,game=in.config.projectMode==Config::ProjectMode::gameRaster;
 const unsigned preferredPeak=music?40:game?10:12;
 const double preferredMean=music?.25:game?.05:.09;
 // Prefer actual mathematical generation when the resolved musical model is
 // supported. Reject it unless the independent emulator proves every write.
 if(!in.config.usesCia()&&!in.mathTicks.empty()){
  if(work)work->update(17);
  std::optional<Program> math;
  try{math=research62::build(in,buffered);}
  catch(const std::runtime_error&){} catch(const std::logic_error&){}
  if(math){
   if(work)work->update(20);
   auto& p=*math;
   NativeImageView image{p.image,loadAddress,p.init,p.play,p.bssBytes,p.freePageStart,p.freePageCount};
   DeepCompileOptions phase;
   phase.progress=[&](unsigned step){if(work)work->update(20+79*std::min(step,100u)/100);};
   auto v=verifyZeroPageFreeImage(in,image,80000000,0,work?&phase:nullptr);
   if(v.complete&&(!buffered||!v.changedBufferedTiming)){
    p.monitor.nominalMeasurementAttempted=true;p.monitor.nominalPeakCycles=p.monitor.peakCycles=v.peakCycles;p.monitor.nominalMeanCycles=v.meanCycles;p.monitor.nominalFrameCycles=std::move(v.activeFrameCycles);
    p.monitor.frameCycles=p.monitor.nominalFrameCycles;p.changedWriteTiming=v.changedBufferedTiming;p.nativeMathKernel=true;
    if(p.fits()){if(work)work->update(99);return std::move(p);}
   }
  }
 }
 std::optional<Program> best,bestBudget;std::string error="No eligible native representation";
 // All candidates are in the same new engine, never Legacy. Compact
 // chooses minimum total RAM among nominal-timing-preserving candidates.
 // Official direct export balances size and measured CPU. Keep the fastest
 // candidate as a safety net; a smaller image may win only within a nominal
 // 12% peak and 9% mean budget, and only for a material RAM saving.
 if(!buffered){
  try{
   DeepCompileOptions phase;phase.progress=[&](unsigned step){if(work)work->update(17+13*std::min(step,100u)/100);};
   // Keep the TEST32.69 phrase as the reference. The adaptive byte
   // allocation may win only with smaller RAM and no rise in measured
   // peak/mean cycles; both images must replay the exact source trace.
   auto candidate=[&](bool adaptive,bool extended)->std::optional<Program>{
    auto phrase=nativePhrase::plan(in,work?&phase:nullptr,adaptive,extended);auto p=nativePhrase::emit(in,phrase);
    auto v=verifyZeroPageFreeImage(in,{p.image,loadAddress,p.init,p.play,p.bssBytes,p.freePageStart,p.freePageCount},80000000,0,work?&phase:nullptr);
    if(!v.complete||!p.fits())return {};
    p.monitor.nominalMeasurementAttempted=true;p.monitor.nominalPeakCycles=p.monitor.peakCycles=v.peakCycles;p.monitor.nominalMeanCycles=v.meanCycles;p.monitor.nominalFrameCycles=std::move(v.activeFrameCycles);p.monitor.frameCycles=p.monitor.nominalFrameCycles;p.changedWriteTiming=v.changedBufferedTiming;
    return p;
   };
   std::optional<Program> original,adaptive;
   try{original=candidate(false,false);}catch(const std::invalid_argument&){}
   try{adaptive=candidate(true,true);}catch(const std::invalid_argument&){}
   auto eligible=[&](const std::optional<Program>& p){return p&&(!original||(p->monitor.used<original->monitor.used&&p->monitor.peakCycles<=original->monitor.peakCycles&&p->monitor.nominalMeanCycles<=original->monitor.nominalMeanCycles));};
   if(eligible(adaptive))original=std::move(adaptive);
   else if(adaptive&&original&&adaptive->monitor.used<original->monitor.used){
    // Isolate the two optimizations if a different phrase boundary cost
    // prevents the combined candidate from passing the CPU guard.
    for(bool adaptiveWait:{true,false})try{auto alternate=candidate(adaptiveWait,!adaptiveWait);if(eligible(alternate))original=std::move(alternate);}catch(const std::invalid_argument&){}
   }
   if(original){
    if(original->monitor.peakCycles<=in.config.cyclesPerFrame()*preferredPeak/100&&original->monitor.nominalMeanCycles<=in.config.cyclesPerFrame()*preferredMean)bestBudget=*original;
    best=std::move(*original);
   }
  }catch(const std::invalid_argument& e){error=e.what();}
 }
 const unsigned candidates=buffered?2u:6u;
 for(unsigned candidate=0;candidate<candidates;++candidate){
  const bool nibble=candidate==1||candidate>=4,rawOnly=candidate==2;
  const unsigned specialization=candidate>=4?20u:candidate>=2?24u:0u;
  const unsigned first=buffered?17:30,last=buffered?99:85;const unsigned begin=first+(last-first)*candidate/candidates,end=first+(last-first)*(candidate+1)/candidates;
  DeepCompileOptions phase;
  phase.progress=[&](unsigned step){if(work)work->update(begin+(end-begin)*std::min(step,100u)/100);};
  if(work)work->update(begin);
  try{
   auto plan=native61::plan(in,nibble,!buffered&&candidate!=5,work?&phase:nullptr,rawOnly);
   auto p=native61::emitProgram(in,plan,buffered,specialization);
   phase.update(45);
   NativeImageView image{p.image,loadAddress,p.init,p.play,p.bssBytes,p.freePageStart,p.freePageCount};
   auto v=verifyZeroPageFreeImage(in,image,80000000,0,work?&phase:nullptr);
   if(!v.complete){error=v.error;continue;}
   if(buffered&&v.changedBufferedTiming){error="Compact ordered writer timing verification failed";continue;}
   p.monitor.nominalMeasurementAttempted=true;p.monitor.nominalPeakCycles=p.monitor.peakCycles=v.peakCycles;p.monitor.nominalMeanCycles=v.meanCycles;p.monitor.nominalFrameCycles=std::move(v.activeFrameCycles);
   p.monitor.frameCycles=p.monitor.nominalFrameCycles;
   p.changedWriteTiming=v.changedBufferedTiming;
   if(!buffered&&p.fits()&&p.monitor.peakCycles<=in.config.cyclesPerFrame()*preferredPeak/100&&p.monitor.nominalMeanCycles<=in.config.cyclesPerFrame()*preferredMean&&
      (!bestBudget||std::tie(p.monitor.used,p.monitor.peakCycles)<std::tie(bestBudget->monitor.used,bestBudget->monitor.peakCycles)))bestBudget=p;
   if(!best||(buffered?std::tie(p.monitor.used,p.monitor.peakCycles)<std::tie(best->monitor.used,best->monitor.peakCycles):std::tie(p.monitor.peakCycles,p.monitor.nominalMeanCycles,p.monitor.used)<std::tie(best->monitor.peakCycles,best->monitor.nominalMeanCycles,best->monitor.used)))best=std::move(p);
  }catch(const std::invalid_argument& e){error=e.what();}
 }
 if(!best)throw std::runtime_error(std::string(profile==ExportProfile::fast?"Fast":"Compact")+" export unavailable: "+error+". Reduce arrangement complexity or use a lower engine speed in a new project.");
 if(bestBudget&&uint64_t(bestBudget->monitor.used)*100<=uint64_t(best->monitor.used)*85)best=std::move(bestBudget);
 // TEST32.71: only accept an independently verified, smaller phase-table
 // image. Retain the current Fast candidate outside the established budget.
 if(!buffered){
  try{
   DeepCompileOptions phase;phase.progress=[&](unsigned step){if(work)work->update(85+7*std::min(step,100u)/100);};
   NativeResolvedInput encoded;auto gen=nativePhrase::discoverModulation(in,encoded,work?&phase:nullptr);
   if(gen){
    auto plan=nativePhrase::plan(encoded,work?&phase:nullptr,true,true,true);
    auto p=nativePhrase::emit(in,plan,&*gen);
    if(uint64_t(p.monitor.used)*100<=uint64_t(best->monitor.used)*90){
     auto v=verifyZeroPageFreeImage(in,{p.image,loadAddress,p.init,p.play,p.bssBytes,p.freePageStart,p.freePageCount},80000000,0,work?&phase:nullptr);
     if(v.complete&&p.fits()&&v.peakCycles<=std::max(best->monitor.peakCycles,in.config.cyclesPerFrame()*preferredPeak/100)&&v.meanCycles<=std::max(best->monitor.nominalMeanCycles,in.config.cyclesPerFrame()*preferredMean)){
      p.monitor.nominalMeasurementAttempted=true;p.monitor.nominalPeakCycles=p.monitor.peakCycles=v.peakCycles;p.monitor.nominalMeanCycles=v.meanCycles;p.monitor.nominalFrameCycles=std::move(v.activeFrameCycles);p.monitor.frameCycles=p.monitor.nominalFrameCycles;p.changedWriteTiming=v.changedBufferedTiming;best=std::move(p);
     }
    }
   }
  }catch(const std::logic_error&){}
 }
 // TEST32.75: a conservative optional Fast backend for larger single-SID
 // multispeed exports. Keep every earlier candidate intact. Exact modular
 // PWM generation, compact cutoff phases and independent voice/tail streams
 // may win only with material RAM savings and measured CPU headroom.
 if(!buffered&&!in.config.dual&&in.config.usesCia()&&
    best->monitor.used>=4096&&in.frames.size()>=64&&in.frames.size()<=50000){
  try{
   DeepCompileOptions phase;phase.progress=[&](unsigned step){if(work)work->update(92+7*std::min(step,100u)/100);};
   NativeResolvedInput encoded;
   auto gen=nativePhrase::discoverModulation(in,encoded,work?&phase:nullptr,1024);
   if(gen){
    auto plan=nativeLane::make(encoded,0,2,{},14,3,work?&phase:nullptr);
    auto p=nativeLane::emit(in,plan,*gen,0,14,true,true,true);
    if(uint64_t(p.monitor.used)*100<=uint64_t(best->monitor.used)*90){
     auto v=verifyZeroPageFreeImage(in,{p.image,loadAddress,p.init,p.play,p.bssBytes,p.freePageStart,p.freePageCount},80000000,0,work?&phase:nullptr);
     // Peak is per engine tick, not per video frame. Includes section
     // transitions, loop and terminal calls. No approximation is accepted.
     if(v.complete&&v.zeroPageReads==0&&v.zeroPageWrites==0&&
        v.peakCycles<=in.config.cyclesPerFrame()*(music?40:24)/100&&v.meanCycles<=in.config.cyclesPerFrame()*(music?.25:.12)){
      p.monitor.nominalMeasurementAttempted=true;p.monitor.nominalPeakCycles=p.monitor.peakCycles=v.peakCycles;p.monitor.nominalMeanCycles=v.meanCycles;p.monitor.nominalFrameCycles=std::move(v.activeFrameCycles);p.monitor.frameCycles=p.monitor.nominalFrameCycles;p.changedWriteTiming=v.changedBufferedTiming;
      if(p.fits())best=std::move(p);
     }
    }
   }
  }catch(const std::logic_error&){} // ineligible encoding; retain verified Fast
 }
 if(!buffered&&!in.config.dual&&(music||game)&&best->monitor.used>=1024&&in.frames.size()>=64&&in.frames.size()<=50000){
  try{
   DeepCompileOptions phase;phase.progress=[&](unsigned step){if(work)work->update(96+3*std::min(step,100u)/100);};
   auto consider=[&](Program p){
    if(p.monitor.used>=best->monitor.used)return;
    auto v=verifyZeroPageFreeImage(in,{p.image,loadAddress,p.init,p.play,p.bssBytes,p.freePageStart,p.freePageCount},80000000,0,work?&phase:nullptr);
    if(v.complete&&v.zeroPageReads==0&&v.zeroPageWrites==0&&v.peakCycles<=in.config.cyclesPerFrame()*preferredPeak/100&&v.meanCycles<=in.config.cyclesPerFrame()*preferredMean){
     p.monitor.nominalMeasurementAttempted=true;p.monitor.nominalPeakCycles=p.monitor.peakCycles=v.peakCycles;p.monitor.nominalMeanCycles=v.meanCycles;p.monitor.nominalFrameCycles=std::move(v.activeFrameCycles);p.monitor.frameCycles=p.monitor.nominalFrameCycles;p.changedWriteTiming=v.changedBufferedTiming;
     if(p.fits()&&(!game||v.peakCycles<=best->monitor.peakCycles))best=std::move(p);
    }
   };
   try{consider(nativeLane::emitOperatorStreams(in,work?&phase:nullptr));}catch(const std::logic_error&){}
   if(music)if(auto p=nativeLane::emitOperatorPhases(in,work?&phase:nullptr))consider(std::move(*p));
  }catch(const std::logic_error&){}
 }
 // 0.99.88: explicit offline exports may try a better static byte packing.
 // The complete 0.99.87 candidate remains the fallback. No extra search in
 // audition/transport, Game Raster, Dual SID, Compact or small exports.
 if(optimizePacking&&!buffered&&music&&!in.config.dual&&best->monitor.used>=4096&&
    in.frames.size()>=64&&in.frames.size()<=50000){
  const auto maxPeak=best->monitor.peakCycles;
  const auto maxMean=std::min(in.config.cyclesPerFrame()*preferredMean,
                              best->monitor.nominalMeanCycles+in.config.cyclesPerFrame()*.01);
  for(bool split:{false,true})try{
   DeepCompileOptions phase;phase.progress=[&](unsigned step){if(work)work->update(99);};
   auto p=nativeLane::emitPackedOperatorStreams(in,split,work?&phase:nullptr);
   if(p.monitor.used>=best->monitor.used||p.sidFileSize()>=best->sidFileSize())continue;
   auto v=verifyZeroPageFreeImage(in,{p.image,loadAddress,p.init,p.play,p.bssBytes,p.freePageStart,p.freePageCount},80000000,0,work?&phase:nullptr);
   if(!v.complete||v.zeroPageReads||v.zeroPageWrites||v.peakCycles>maxPeak||
      v.peakCycles>in.config.cyclesPerFrame()*preferredPeak/100||v.meanCycles>maxMean)continue;
   p.monitor.nominalMeasurementAttempted=true;p.monitor.nominalPeakCycles=p.monitor.peakCycles=v.peakCycles;
   p.monitor.nominalMeanCycles=v.meanCycles;p.monitor.nominalFrameCycles=std::move(v.activeFrameCycles);
   p.monitor.frameCycles=p.monitor.nominalFrameCycles;p.changedWriteTiming=v.changedBufferedTiming;
   if(p.fits())best=std::move(p);
  }catch(const std::logic_error&){} // ineligible encoding: retain verified fallback
 }
 // 0.99.89: exact repeated motifs and independent lane dictionaries.
 // Offline music export only; the verified 0.99.88 selection is the fallback.
 // Permit a small CPU/space trade within the established musical budget
 // (24% peak, 12% mean); never raise an already higher peak or mean.
 if(optimizePacking&&!buffered&&music&&!in.config.dual&&in.sections.size()>=2&&in.frames.size()<=50000){
  const auto maxPeak=std::min(in.config.cyclesPerFrame()*preferredPeak/100,
                              std::max(best->monitor.peakCycles,in.config.cyclesPerFrame()*24/100));
  const auto maxMean=std::min(in.config.cyclesPerFrame()*preferredMean,
                              std::max(best->monitor.nominalMeanCycles,in.config.cyclesPerFrame()*.12));
  DeepCompileOptions phase;phase.progress=[&](unsigned){if(work)work->update(99);};
  auto consider=[&](Program p){
   if(p.monitor.used>=best->monitor.used||p.sidFileSize()>=best->sidFileSize())return;
   auto v=verifyZeroPageFreeImage(in,{p.image,loadAddress,p.init,p.play,p.bssBytes,p.freePageStart,p.freePageCount},80000000,0,work?&phase:nullptr);
   if(!v.complete||v.zeroPageReads||v.zeroPageWrites||v.peakCycles>maxPeak||v.meanCycles>maxMean)return;
   p.monitor.nominalMeasurementAttempted=true;p.monitor.nominalPeakCycles=p.monitor.peakCycles=v.peakCycles;
   p.monitor.nominalMeanCycles=v.meanCycles;p.monitor.nominalFrameCycles=std::move(v.activeFrameCycles);
   p.monitor.frameCycles=p.monitor.nominalFrameCycles;p.changedWriteTiming=v.changedBufferedTiming;
   if(p.fits())best=std::move(p);
  };
  auto folded=foldRepeatedSectionMotifs(in);
  for(const NativeResolvedInput* source:{&in,folded?static_cast<const NativeResolvedInput*>(&*folded):nullptr})if(source){
   for(bool split:{false,true})for(bool unique:{false,true})try{
    if(source==&in&&!unique&&best->monitor.used<4096)continue;
    if(work)work->update(99);
    consider(nativeLane::emitPackedOperatorStreams(in,split,work?&phase:nullptr,source,unique));
   }catch(const std::logic_error&){}
   if(source!=&in)for(unsigned steps:{4u,8u,16u})try{
    const unsigned grain=std::max(1u,unsigned(std::lround(in.config.stepFrames()*steps)));
    consider(nativeLane::emitPackedOperatorStreams(in,false,work?&phase:nullptr,source,true,grain));
   }catch(const std::logic_error&){}
   if(source!=&in)for(bool adaptive:{false,true})try{consider(nativePhrase::emit(in,nativePhrase::plan(*source,work?&phase:nullptr,adaptive,true)));}catch(const std::logic_error&){}
  }
  // 0.99.90: search the compact block-ID and short-WAIT encodings,
  // multi-tick shared macros and operator-relative register dictionaries.
  // Choose only smaller, cycle-verified results, on offline music export.
  if(best->monitor.used>=1024&&in.frames.size()>=64){
   for(const NativeResolvedInput* source:{folded?static_cast<const NativeResolvedInput*>(&*folded):nullptr,&in})if(source){
    for(unsigned groups:{3u,4u,5u})for(unsigned steps:{0u,8u,16u,32u})for(bool relative:{false,true}){
     if(relative&&groups!=5)continue;
     if(work)work->update(99);
     try{
      const unsigned grain=steps?std::max(1u,unsigned(std::lround(in.config.stepFrames()*steps))):0;
      const unsigned direct=relative?0u:14u;
      auto m=nativeLane::make(*source,0,groups,{},direct,2,work?&phase:nullptr,groups==5,0,true,grain,relative);
      nativePhrase::Generated plain;plain.source.fill(-1);plain.periods.assign(m.lane.front().sections.size(),1);plain.tables.resize(plain.periods.size());
      auto tryModes=[&](const nativeLane::Multi& plan,unsigned threshold){
       for(unsigned macro:{0u,16u,32u})for(unsigned mode:{2u,3u})try{
        consider(nativeLane::emit(in,plan,plain,0,threshold,false,false,false,true,work?&phase:nullptr,macro,mode&1,mode&2));
       }catch(const std::logic_error&){}
      };
      tryModes(m,direct);
      // A packet dictionary with identical operands or nibble pairs may be
      // smaller even when no native packet specialization is needed.
      if(relative||groups==3){
       auto plainPlan=relative?m:nativeLane::make(*source,0,groups,{},0,2,work?&phase:nullptr,false,0,true,grain);
       try{auto alias=nativeLane::shareArguments(plainPlan);tryModes(alias,0);try{tryModes(nativeLane::packNibbleArguments(alias),0);}catch(const std::logic_error&){} }catch(const std::logic_error&){}
       try{tryModes(nativeLane::packNibbleArguments(plainPlan),0);}catch(const std::logic_error&){}
      }
     }catch(const std::logic_error&){}
    }
   }
  }
 }
 if(work)work->update(99);return std::move(*best);
}
} // namespace biscot::c64tracker
