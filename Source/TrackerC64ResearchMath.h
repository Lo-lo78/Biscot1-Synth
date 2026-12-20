// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "TrackerC64CompilerInput.h"
#include <bit>
#include <set>
#include <numeric>
#include <optional>
#include <tuple>
// Research 10 mathematical kernel, isolated from the general compiler.
// This backend is deliberately guarded by source eligibility and exact bus
// verification. No recorded SID or project-name-specific path is embedded.
namespace biscot::c64tracker::research62 {
using Byte=uint8_t;
inline void check(bool v,const char* s){if(!v)throw std::runtime_error(s);}
struct Asm{unsigned origin=0x1000;std::vector<Byte> b;std::map<std::string,unsigned> labels;struct Fix{size_t at;std::string name;bool relative;};std::vector<Fix> fixes;
 // Virtual ZP addresses become ordinary RAM, relocated once all kernels are emitted.
 static inline thread_local std::vector<std::pair<unsigned,unsigned>> stateFixes;
 static inline thread_local std::map<unsigned,std::vector<unsigned>> stateOps;
 static inline thread_local std::set<unsigned> embedCandidates;
 static inline thread_local std::map<unsigned,unsigned> embeddedState;
 static unsigned immOp(unsigned op){switch(op){case 0xad:return 0xa9;case 0xae:return 0xa2;case 0xac:return 0xa0;case 0x6d:return 0x69;case 0xed:return 0xe9;case 0xcd:return 0xc9;case 0x0d:return 0x09;case 0x2d:return 0x29;case 0x4d:return 0x49;case 0xec:return 0xe0;case 0xcc:return 0xc0;default:return 0;}}
 static bool embedRead(unsigned op,unsigned z){return embedCandidates.count(z)&&immOp(op);}
 static void chooseEmbedded(){embedCandidates.clear();for(auto& [z,ops]:stateOps){bool scalar=(z>=0x3a&&z<=0x40)||z==0x4f||(z>=0x60&&z<=0x67)||(z>=0x6b&&z<=0x8d)||(z>=0xa6&&z<=0xac)||(z>=0xe8&&z<=0xef);if(!scalar||z==0x8b||z==0x8c)continue;unsigned reads=0;bool ok=true;for(auto op:ops){if(immOp(op))++reads;else if(op!=0x8d&&op!=0x8c&&op!=0x8e&&op!=0xee&&op!=0xce&&op!=0x4e&&op!=0x6e&&op!=0x0e&&op!=0x2e)ok=false;}if(ok&&reads==1)embedCandidates.insert(z);}}
 static constexpr unsigned stateFirst=0x3a,stateLast=0xef;
 static inline thread_local unsigned bssBegin=0,bssEnd=0;
 static std::map<unsigned,unsigned> allocateState(unsigned begin){
  bssBegin=begin;unsigned next=begin;std::map<unsigned,unsigned> out;
  auto group=[&](unsigned first,unsigned n){for(unsigned i=0;i<n;++i)out[first+i]=next++;};
  group(0x41,14);group(0x98,14);group(0xb0,16);
  // The generic correction routine indexes with a virtual output address in X.
  out[0]=out.at(0x41)-0x41;out[1]=out[0]+1;
  for(auto& [z,ops]:stateOps){if(embeddedState.count(z)||out.count(z))continue;for(auto op:ops)check(op!=0xbd&&op!=0xb9&&op!=0xbc&&op!=0xbe&&op!=0x9d&&op!=0x99&&op!=0xdd&&op!=0xd9&&op!=0x7d&&op!=0x79&&op!=0xfd&&op!=0xf9&&op!=0xfe&&op!=0xde&&op!=0x1e&&op!=0x3e&&op!=0x5e&&op!=0x7e,"unmapped indexed virtual state");out[z]=next++;}
  bssEnd=next;check(bssEnd-bssBegin<=128,"BSS clear loop range");return out;
 }
 static unsigned stateAddr(unsigned z){return 0x2000+z;}
 bool data=false;
 static bool zpPointer(unsigned){return false;}
 void stateRef(unsigned op,unsigned z){check(z<=255,"virtual state offset");stateOps[z].push_back(op);if(embedRead(op,z)){check(embeddedState.emplace(z,origin+b.size()+1).second,"duplicate embedded read");raw({immOp(op),0});return;}stateFixes.emplace_back(origin+b.size()+1,z);raw({op,z,0x20});}
 void raw(std::initializer_list<unsigned> v){for(auto x:v){check(x<256,"invalid byte");b.push_back(Byte(x));}}
 void e(std::initializer_list<unsigned> v){if(data){raw(v);return;}std::vector<unsigned> in(v);struct I{unsigned at,op,len,expanded;};std::vector<I> ins;std::vector<unsigned> offsets(in.size()+1,~0u);unsigned out=0;
  auto length=[](unsigned op)->unsigned{switch(op){
   case 0x08:case 0x0a:case 0x18:case 0x28:case 0x2a:case 0x38:case 0x48:case 0x4a:case 0x60:case 0x68:case 0x6a:case 0x78:case 0x88:case 0x8a:case 0x98:case 0x9a:case 0xa8:case 0xaa:case 0xb8:case 0xba:case 0xc8:case 0xca:case 0xd8:case 0xe8:case 0xea:case 0xf8:return 1;
   case 0x10:case 0x30:case 0x50:case 0x70:case 0x90:case 0xb0:case 0xd0:case 0xf0:case 0x05:case 0x06:case 0x09:case 0x15:case 0x16:case 0x24:case 0x25:case 0x26:case 0x29:case 0x35:case 0x36:case 0x45:case 0x46:case 0x49:case 0x55:case 0x56:case 0x65:case 0x66:case 0x69:case 0x75:case 0x76:case 0x84:case 0x85:case 0x86:case 0x91:case 0x94:case 0x95:case 0x96:case 0xa0:case 0xa1:case 0xa2:case 0xa4:case 0xa5:case 0xa6:case 0xa9:case 0xb1:case 0xb4:case 0xb5:case 0xb6:case 0xc0:case 0xc4:case 0xc5:case 0xc6:case 0xc9:case 0xd5:case 0xd6:case 0xe0:case 0xe4:case 0xe5:case 0xe6:case 0xe9:case 0xf5:case 0xf6:return 2;
   case 0x0d:case 0x0e:case 0x1d:case 0x1e:case 0x19:case 0x20:case 0x2c:case 0x2d:case 0x2e:case 0x39:case 0x3d:case 0x3e:case 0x4c:case 0x4d:case 0x4e:case 0x59:case 0x5d:case 0x5e:case 0x6d:case 0x6e:case 0x79:case 0x7d:case 0x7e:case 0x8c:case 0x8d:case 0x8e:case 0x99:case 0x9d:case 0xac:case 0xad:case 0xae:case 0xb9:case 0xbc:case 0xbd:case 0xbe:case 0xcc:case 0xcd:case 0xce:case 0xd9:case 0xdd:case 0xde:case 0xec:case 0xed:case 0xee:case 0xf9:case 0xfd:case 0xfe:return 3;
   default:throw std::runtime_error("unknown emitted opcode "+std::to_string(op));}};
  auto absOp=[](unsigned op)->unsigned{switch(op){case 0x05:case 0x06:case 0x15:case 0x16:case 0x24:case 0x25:case 0x26:case 0x35:case 0x36:case 0x45:case 0x46:case 0x55:case 0x56:case 0x65:case 0x66:case 0x75:case 0x76:case 0x84:case 0x85:case 0x86:case 0x95:case 0xa4:case 0xa5:case 0xa6:case 0xb4:case 0xb5:case 0xb6:case 0xc4:case 0xc5:case 0xc6:case 0xd5:case 0xd6:case 0xe4:case 0xe5:case 0xe6:case 0xf5:case 0xf6:return op+8;case 0x94:case 0x96:throw std::runtime_error("unsupported indexed ZP relocation");default:return 0;}};
  for(unsigned i=0;i<in.size();){auto op=in[i],len=length(op);check(i+len<=in.size(),"split instruction in emitter");unsigned expanded=len;if(len==2&&absOp(op)&&!zpPointer(in[i+1]))expanded=embedRead(absOp(op),in[i+1])?2:3;offsets[i]=out;out+=expanded;ins.push_back({i,op,len,expanded});i+=len;}offsets[in.size()]=out;
  for(auto q:ins){auto i=q.at,op=q.op;if(q.len==2&&absOp(op)&&!zpPointer(in[i+1])){stateRef(absOp(op),in[i+1]);}else if(q.len==2&&(op&31)==16){int target=int(i+2)+int(int8_t(in[i+1]));check(target>=0&&unsigned(target)<=in.size()&&offsets[target]!=~0u,"literal branch crosses emission block");int d=int(offsets[target])-int(offsets[i]+2);check(d>=-128&&d<=127,"literal branch relocation overflow");raw({op,unsigned(Byte(d))});}else if(q.len==3&&in[i+2]==0&&in[i+1]>=stateFirst&&op!=0x20&&op!=0x4c){stateRef(op,in[i+1]);}else{check(op!=0xb1&&op!=0x91&&op!=0xa1,"unconverted indirect ZP access");for(unsigned j=0;j<q.len;++j)raw({in[i+j]});}}
 }
 void label(const std::string& n){check(labels.emplace(n,origin+unsigned(b.size())).second,"duplicate label");}void jump(unsigned op,const std::string& n){raw({op,0,0});fixes.push_back({b.size()-2,n,false});}void branch(unsigned op,const std::string& n){raw({op,0});fixes.push_back({b.size()-1,n,true});}void abs(unsigned op,unsigned addr){raw({op,addr&255,addr>>8});}void finish(){for(auto f:fixes){auto to=labels.at(f.name);if(f.relative){int d=int(to)-int(origin+f.at+1);if(d< -128||d>127)throw std::runtime_error("branch out of range: "+f.name+" "+std::to_string(d));b[f.at]=Byte(d);}else{b[f.at]=Byte(to);b[f.at+1]=Byte(to>>8);}}}};

struct Route {int base=0;double depth=0;unsigned max=4095;};
struct Source {uint32_t increment=0;std::array<Route,3> routes{};std::vector<std::array<unsigned,3>> expected;};

namespace osc04 {
constexpr unsigned output=0x43, step=0x4f;
constexpr unsigned state=0x76, temp=0x7e, quad=0x81, scaled=0x84, mid=0x87, hi=0x8d, sum=0x3a,sign=0x3c,ci=0x3e,wait=0x3f,flags=0x40;
struct Plan {Source source;int32_t delta=0;std::vector<Byte> corrections;unsigned count=0;int minHi=0,maxHi=0;};
inline Plan makePlan(const Source& s){Plan p;p.source=s;constexpr double tau=6.2831853071795864769;double w=double(s.increment)/4294967296.*tau;check(std::abs(2.-2.*std::cos(w)-131767./33554432.)<1e-8,"oscillator coefficient not eligible");const double unit=s.routes[0].depth/17.;check(unit>0&&std::abs(s.routes[1].depth-21.*unit)<1e-8&&std::abs(s.routes[2].depth+4.*unit)<1e-8,"shared rational route ratio unsupported");p.delta=int32_t(std::llround(unit*std::sin(w)*2097152.));int64_t y=0,d=p.delta;unsigned next=0;for(unsigned t=0;t<s.expected.size();++t){y+=d;int64_t t16=y>>16;int hi=int(t16>>8),lo=int(t16&255);p.minHi=std::min(p.minHi,hi);p.maxHi=std::max(p.maxHi,hi);d-=(y>>8)+t16+((hi*183)>>1)+(((lo/8*8+4)*183)>>9);check(y>=INT32_MIN&&y<=INT32_MAX&&d>=INT32_MIN&&d<=INT32_MAX,"oscillator state overflow");int64_t z=y>>9;unsigned code=0;const int64_t scaled[]{z+(z>>4),z+(z>>4)+(z>>2),-(z>>2)};for(unsigned r=0;r<3;++r){check(scaled[r]>=-8388608&&scaled[r]+128<8388608,"scaled oscillator overflow");auto v=unsigned(std::clamp(int64_t(s.routes[r].base)+((scaled[r]+128)>>8),int64_t(0),int64_t(s.routes[r].max)));int delta=int(s.expected[t][r])-int(v);check(std::abs(delta)<=1,"oscillator correction too large");if(delta)code|=(delta>0?1u:2u)<<(2*r);}if(code){unsigned delay=t-next;while(delay>254){p.corrections.insert(p.corrections.end(),{254,0});delay-=255;}p.corrections.insert(p.corrections.end(),{Byte(delay),Byte(code)});next=t+1;++p.count;}}check(p.corrections.size()<254,"too many oscillator residuals");p.corrections.push_back(255);return p;}
inline Asm kernel(const Plan& p,unsigned origin){Asm a;a.origin=origin;auto lda=[&](unsigned z){a.e({0xa5,z});};auto sta=[&](unsigned z){a.e({0x85,z});};auto imm=[&](unsigned v){a.e({0xa9,v&255});};a.label("reset");imm(0);for(unsigned j=0;j<4;++j)sta(state+j);sta(ci);for(unsigned j=0;j<4;++j){imm(uint32_t(p.delta)>>(8*j));sta(state+4+j);}a.jump(0x4c,"loadCorr");
 a.label("play");a.e({0x18});for(unsigned j=0;j<4;++j){lda(state+j);a.e({0x65,state+4+j});sta(state+j);}
 // One arithmetic oscillator; common signed correction coefficient.
 lda(state+3);a.e({0x18,0x69,unsigned(Byte(-p.minHi)),0xa8});lda(state+2);a.e({0x18});a.jump(0x79,"highLo");sta(sum);lda(state+3);a.jump(0x79,"highHi");sta(sum+1);
 lda(state+2);a.e({0x4a,0x4a,0x4a,0xa8});lda(sum);a.e({0x18});a.jump(0x79,"lowTerm");sta(sum);a.branch(0x90,"noSumCarry");a.e({0xe6,sum+1});a.label("noSumCarry");lda(state+3);a.branch(0x10,"positiveY");imm(255);a.jump(0x4c,"signY");a.label("positiveY");imm(0);a.label("signY");sta(sign);
 a.e({0x38});for(unsigned j=0;j<4;++j){lda(state+4+j);a.e({0xe5,j<3?state+1+j:sign});sta(state+4+j);}a.e({0x38});for(unsigned j=0;j<4;++j){lda(state+4+j);a.e({0xe5,j<2?sum+j:sign});sta(state+4+j);}
 // Q21 -> Q12 with sign-preserving shift. The four exact gains are
 // +17, +21, +17, -4. Compute 4*z and 16*z with shifts, then add/subtract.
 lda(state+3);a.e({0xc9,128,0x6a});sta(temp+2);lda(state+2);a.e({0x6a});sta(temp+1);lda(state+1);a.e({0x6a});sta(temp);
 // Scale in Q8 rather than forming three full products in Q12.
 // 17/16*z = z + z/16; 21/16*z adds z/4. The cutoff is -z/4.
 for(unsigned j=0;j<3;++j){lda(temp+j);sta(scaled+j);}auto shift2=[&](){lda(scaled+2);for(unsigned j=0;j<2;++j)a.e({0xc9,128,0x6a,0x66,scaled+1,0x66,scaled});sta(scaled+2);};shift2();for(unsigned j=0;j<3;++j){lda(scaled+j);sta(quad+j);}shift2();a.e({0x18});for(unsigned j=0;j<3;++j){lda(scaled+j);a.e({0x65,temp+j});sta(scaled+j);}a.e({0xa2,0});a.jump(0x20,"convert");
 a.e({0x18});for(unsigned j=0;j<3;++j){lda(scaled+j);a.e({0x65,quad+j});sta(scaled+j);}a.e({0xa2,4});a.jump(0x20,"convert");a.e({0x38});for(unsigned j=0;j<3;++j){imm(0);a.e({0xe5,quad+j});sta(scaled+j);}a.e({0xa2,8});a.jump(0x20,"convert");
 lda(wait);a.branch(0xf0,"correct");a.e({0xc9,255});a.branch(0xf0,"return");a.e({0xc6,wait});a.label("return");a.e({0x60});a.label("correct");lda(flags);a.e({0xa2,output,0xa0,3});a.jump(0x20,"adjust");
 a.label("loadCorr");a.e({0xa6,ci});a.jump(0xbd,"corrections");sta(wait);a.e({0xc9,255});a.branch(0xf0,"corrDone");a.e({0xe8});a.jump(0xbd,"corrections");sta(flags);a.e({0xe8,0x86,ci});a.label("corrDone");a.e({0x60});
 // Round signed Q12 and add destination base. Do not mutate scaled.
 a.label("convert");lda(scaled);a.e({0x0a});lda(scaled+1);a.jump(0x7d,"baseLo");a.e({0x95,output});lda(scaled+2);a.jump(0x7d,"baseHi");a.branch(0x10,"nonnegative");imm(0);a.e({0x95,output});a.label("nonnegative");a.e({0x95,output+1,0x60});
 for(auto r:p.source.routes)check(r.base+std::abs(r.depth)<=r.max,"oscillator positive clipping unsupported");
 a.label("adjust");sta(sign);a.label("adjustLoop");a.e({0x46,sign});a.branch(0x90,"adjustMinus");a.e({0xf6,0});a.branch(0xd0,"adjustPlusDone");a.e({0xf6,1});a.label("adjustPlusDone");a.e({0x46,sign});a.jump(0x4c,"adjustNext");a.label("adjustMinus");a.e({0x46,sign});a.branch(0x90,"adjustNext");a.e({0xb5,0});a.branch(0xd0,"adjustDec");a.e({0xd6,1});a.label("adjustDec");a.e({0xd6,0});a.label("adjustNext");a.e({0x8a,0x18,0x69,4,0xaa,0x88});a.branch(0xd0,"adjustLoop");a.e({0x60});a.label("endCode");a.data=true;a.label("baseLo");a.labels.emplace("baseHi",a.origin+a.b.size()+1);for(unsigned j=0;j<3;++j){auto r=p.source.routes[j];a.e({unsigned(r.base)&255,unsigned(r.base)>>8});if(j<2)a.e({0,0});}for(unsigned b=0;b<2;++b){a.label(b?"highHi":"highLo");for(int hi=p.minHi;hi<=p.maxHi;++hi)a.e({(uint32_t((hi*183)>>1)>>(8*b))&255});}a.label("lowTerm");for(unsigned i=0;i<32;++i)a.e({((i*8+4)*183)>>9});a.label("corrections");for(auto v:p.corrections)a.e({v});a.finish();return a;}
}

namespace pitch02 {
constexpr unsigned state=0xb0,stride=8,p=state,target=state+3,left=state+4,ptr=state+5,coef=state+7,patternIndex=state+9,sequenceIndex=state+10,sequenceLength=state+11,repeats=state+12,frac=state+13;
constexpr unsigned d=0xe0,acc=0xe3,k=0xe6,zptr=0xf7;
constexpr unsigned freqOut=0x41, shifts=0xe8, baseLo=0xe9,baseHi=0xea, factor=0xeb, slope=0xec, productLo=0xed,productHi=0xee, savedX=0xef;
struct SourceScore {std::array<std::vector<unsigned>,2> durations;};
// Reusable note-transition envelopes; only frequency values, not SID register frames.
struct GlidePlan {std::vector<std::vector<Byte>> curves;std::array<std::vector<Byte>,2> orders;std::array<std::vector<unsigned>,2> predicted;};
inline GlidePlan makeGlidePlan(const SourceScore& score,const std::array<std::vector<unsigned>,2>& expected){
 GlidePlan g; using Curve=std::vector<unsigned>;std::array<std::vector<Curve>,2> parts;std::map<Curve,unsigned> counts;
 for(unsigned v=0;v<2;++v){unsigned at=0;for(unsigned dur:score.durations[v]){check(dur==6||dur==7,"curve profile supports only 6/7 tick notes");check(at+dur<expected[v].size(),"curve note range");Curve c(expected[v].begin()+at,expected[v].begin()+at+dur);parts[v].push_back(c);++counts[c];at+=dur;}check(at+2<=expected[v].size(),"curve tail length");Curve c(expected[v].begin()+at,expected[v].begin()+at+2);for(unsigned j=at+2;j<expected[v].size();++j)check(expected[v][j]==c.back(),"nonconstant curve tail");parts[v].push_back(c);++counts[c];}
 std::vector<Curve> all,pool;for(auto& x:counts)all.push_back(x.first);std::sort(all.begin(),all.end(),[&](const Curve&a,const Curve&b){if(a.size()!=b.size())return a.size()>b.size();if(counts[a]!=counts[b])return counts[a]>counts[b];return a<b;});
 auto match=[](const Curve&a,const Curve&b){if(a.size()>b.size())return false;for(unsigned i=0;i<a.size();++i)if(std::abs(int(a[i])-int(b[i]))>1)return false;return true;};
 struct Group{Curve lo,hi;std::vector<Curve> members;};std::vector<Group> groups;for(auto& c:all){bool placed=false;for(auto& z:groups){if(z.lo.size()<c.size())continue;bool ok=true;for(unsigned i=0;i<c.size();++i)if(std::max(z.lo[i],c[i]-1)>std::min(z.hi[i],c[i]+1))ok=false;if(!ok)continue;for(unsigned i=0;i<c.size();++i){z.lo[i]=std::max(z.lo[i],c[i]-1);z.hi[i]=std::min(z.hi[i],c[i]+1);}z.members.push_back(c);placed=true;break;}if(!placed){Group z;for(auto x:c){check(x>0,"curve frequency zero unsupported");z.lo.push_back(x-1);z.hi.push_back(x+1);}z.members.push_back(c);groups.push_back(z);}}for(auto& z:groups){Curve c;for(unsigned i=0;i<z.lo.size();++i){unsigned best=z.lo[i],cost=~0u;for(unsigned x=z.lo[i];x<=z.hi[i];++x){unsigned k=0;for(auto& q:z.members)if(i<q.size()&&q[i]!=x)k+=counts[q];if(k<cost){best=x;cost=k;}}c.push_back(best);}pool.push_back(c);}check(pool.size()<127,"too many curve templates");
 for(auto& c:pool){std::vector<Byte> b;for(unsigned i=0;i<c.size();++i){int delta=i?int(c[i])-int(c[i-1]):100000;check(c[i]<32768,"curve absolute frequency range");if(i&&delta>=-64&&delta<=63)b.push_back(Byte(delta+64));else{b.push_back(Byte(128|(c[i]>>8)));b.push_back(Byte(c[i]));}}g.curves.push_back(b);}
 for(unsigned v=0;v<2;++v){for(auto& c:parts[v]){auto it=std::find_if(pool.begin(),pool.end(),[&](auto& b){return match(c,b);});check(it!=pool.end(),"curve lookup");unsigned id=it-pool.begin();g.orders[v].push_back(Byte(id|(c.size()==7?128:0)));g.predicted[v].insert(g.predicted[v].end(),it->begin(),it->begin()+c.size());}g.predicted[v].resize(expected[v].size(),g.predicted[v].back());}
 return g;
}
inline Asm kernel(const SourceScore& score,const GlidePlan& gl,unsigned origin=0x1000){Asm a;a.origin=origin;
 unsigned period=(gl.orders[0].size()-1)/2;bool repeatOrder=period>0&&period<128&&(period&(period-1))==0&&gl.orders[0].size()==2*period+1&&std::equal(gl.orders[0].begin()+1,gl.orders[0].begin()+period,gl.orders[0].begin()+period+1);
 // p is uncorrected frequency, target countdown, left order position, ptr current curve.
 a.label("play");a.e({0xa2,0});a.jump(0x20,"curveTick");a.e({0xa2,stride});a.jump(0x4c,"curveTick");
 a.label("curveTick");a.e({0xb5,target});a.branch(0xd0,"readCurve");a.e({0xb4,left,0xe0,0});a.branch(0xd0,"order1");a.e({0xc0,unsigned(gl.orders[0].size())});a.branch(0xd0,"order0Continue");a.jump(0x4c,"hold");a.label("order0Continue");if(repeatOrder){a.e({0xc0,2*period});a.branch(0xd0,"order0NotTail");a.e({0xa9,gl.orders[0].back()});a.jump(0x4c,"select");a.label("order0NotTail");a.e({0xc0,period});a.branch(0xd0,"order0Normal");a.e({0xa9,gl.orders[0][period]});a.jump(0x4c,"select");a.label("order0Normal");a.e({0x98,0x29,period-1,0xa8});}a.jump(0xb9,"order0Data");a.jump(0x4c,"select");a.label("order1");a.e({0xc0,unsigned(gl.orders[1].size())});a.branch(0xd0,"order1Continue");a.jump(0x4c,"hold");a.label("order1Continue");a.jump(0xb9,"order1Data");a.label("select");a.e({0x48,0x29,127,0x95,ptr,0xa9,0,0x95,ptr+1,0x68,0x0a,0xa9,6,0x69,0,0x95,target,0xf6,left});
 a.e({0xb5,left,0xe0,0});a.branch(0xd0,"end1");a.e({0xc9,unsigned(gl.orders[0].size())});a.branch(0xd0,"readCurve");a.jump(0x4c,"tail");a.label("end1");a.e({0xc9,unsigned(gl.orders[1].size())});a.branch(0xd0,"readCurve");a.label("tail");a.e({0xa9,2,0x95,target});
 a.label("readCurve");a.e({0xd6,target,0xb4,ptr,0xb5,ptr+1});a.branch(0xd0,"readDelta");
 a.jump(0xb9,"curveLows");a.e({0x95,p,0xc0,64});a.branch(0xb0,"highDiff");a.jump(0xb9,"initialHigh");a.jump(0x4c,"putHigh");
 a.label("highDiff");a.e({0x98,0x4a,0xa8});a.jump(0xb9,"highDeltasBias");a.branch(0x90,"evenDelta");a.e({0x4a,0x4a,0x4a,0x4a});a.label("evenDelta");a.e({0x29,15,0x18,0x75,p+1,0x38,0xe9,4});a.label("putHigh");a.e({0x95,p+1});a.jump(0x4c,"stepCurve");
 a.label("readDelta");a.jump(0xb9,"tailDeltas");a.e({0xa0,0,0xc9,128});a.branch(0x90,"deltaPositive");a.e({0x88});a.label("deltaPositive");a.e({0x18,0x75,p,0x95,p,0x98,0x75,p+1,0x95,p+1});
 a.label("stepCurve");a.e({0xb5,ptr,0x18,0x69,64,0x95,ptr});a.branch(0x90,"hold");a.e({0xf6,ptr+1});
 a.label("hold");a.e({0x8a,0xa8,0xb5,p,0x99,freqOut,0,0xb5,p+1,0x99,freqOut+1,0,0x60});
 a.label("freqNormalized");a.label("notes");a.data=true;a.label("order0Data");a.b.insert(a.b.end(),gl.orders[0].begin(),(repeatOrder?gl.orders[0].begin()+period:gl.orders[0].end()));a.label("order1Data");a.b.insert(a.b.end(),gl.orders[1].begin(),gl.orders[1].end());// Fixed 64-slot columns: first four low bytes, initial high byte, packed high-byte
 // changes for steps 1..3, and signed deltas for steps 4..6. No mutable pointers.
 check(gl.curves.size()<=64,"column curve count exceeds 64");std::vector<std::vector<unsigned>> c;
 for(auto& row:gl.curves){std::vector<unsigned> r;for(unsigned i=0;i<row.size();){unsigned b=row[i++];if(b&128){check(i<row.size(),"curve absolute token");r.push_back(((b&127)<<8)|row[i++]);}else{check(!r.empty(),"curve initial sample");r.push_back(unsigned(int(r.back())+int(b)-64));}}c.push_back(r);}
 unsigned n7=0;while(n7<c.size()&&c[n7].size()==7)++n7;for(unsigned i=n7;i<c.size();++i)check(c[i].size()<7,"seven-tick columns must be first");
 auto val=[&](unsigned i,unsigned t){return i<c.size()?c[i][std::min<unsigned>(t,c[i].size()-1)]:0u;};
 a.label("curveLows");for(unsigned t=0;t<4;++t)for(unsigned i=0;i<(t==3?c.size():64);++i)a.e({val(i,t)&255});
 a.label("initialHigh");for(unsigned i=0;i<c.size();++i)a.e({val(i,0)>>8});
 a.labels.emplace("highDeltasBias",a.origin+a.b.size()-32);for(unsigned t=1;t<4;++t)for(unsigned i=0;i<64;i+=2){auto code=[&](unsigned j){int d=int(val(j,t)>>8)-int(val(j,t-1)>>8)+4;check(d>=0&&d<=15,"curve high delta out of range");return unsigned(d);};a.e({code(i)|(code(i+1)<<4)});}
 a.label("tailDeltas");for(unsigned t=4;t<7;++t)for(unsigned i=0;i<(t==6?n7:64);++i){int d=int(val(i,t))-int(val(i,t-1));check(d>=-128&&d<=127,"curve tail delta out of range");a.e({unsigned(Byte(d))});}
 a.finish();return a;
}
}
namespace vib04 {
#if 1
constexpr unsigned phase=0x60;
#else
constexpr unsigned phase=0xe0;
#endif
constexpr unsigned uLo=phase+4,uHi=phase+5,group=phase+6,event=phase+7,output=0x45,end=phase+10;
struct Plan {uint32_t increment=0; unsigned origin=0,shift=0; std::vector<unsigned> expected,notes,starts,groups,sampleGroups,samples;std::vector<int> residuals;std::vector<Byte> bases,masks,highs;};
inline unsigned folded(uint32_t p){unsigned x=(p>>15)&65535;return p&0x80000000u?x:65535-x;}
inline double freq(double n){return 440.*std::exp2((n-69.)/12.)*16777216./985248.;}
// Fit a monotone, one-register-unit-per-bin staircase to the folded phase.
// A block contains the initial value and seven one-bit increments. This is
// a phase-domain instrument table, not a time-domain register stream.
inline void fitTable(Plan& p){
 constexpr unsigned N=256,inf=1000000000;std::vector<std::array<unsigned,N>> rows;
 for(unsigned g=0;g<p.notes.size();++g){std::array<std::vector<unsigned>,N> hist;for(unsigned i=0;i<p.samples.size();++i)if(p.sampleGroups[i]==g)hist[p.samples[i]>>8].push_back(p.expected[i]);unsigned lo=unsigned(freq(p.notes[g]-.5))-2,hi=unsigned(std::ceil(freq(p.notes[g]+.5)))+2;check(hi-lo<256,"vibrato table span too large");unsigned n=hi-lo+1;std::vector<unsigned> prev(n,inf),next(n,inf);std::vector<std::vector<unsigned>> back(N,std::vector<unsigned>(n,~0u));
 for(unsigned x=0;x<N;++x){std::fill(next.begin(),next.end(),inf);for(unsigned j=0;j<n;++j){unsigned v=lo+j,cost=0;bool ok=true;for(auto want:hist[x]){unsigned e=unsigned(std::abs(int(v)-int(want)));if(e>1){ok=false;break;}cost+=1000*e;}if(!ok)continue;cost+=unsigned(std::llround(4*std::abs(v-freq(p.notes[g]-.5+(x+.5)/N))));if(!x){next[j]=cost;continue;}unsigned k=j;if(j&&prev[j-1]<prev[j])k=j-1;if(prev[k]<inf){next[j]=prev[k]+cost;back[x][j]=k;}}prev.swap(next);}
 unsigned j=unsigned(std::min_element(prev.begin(),prev.end())-prev.begin());check(prev[j]<inf,"no exact-residual vibrato staircase");std::array<unsigned,N> row{};for(unsigned x=N;x-->0;){row[x]=lo+j;if(x)j=back[x][j];}unsigned high=row[0]>>8;for(unsigned x=0;x<N;x+=8){check((row[x]>>8)==high,"vibrato block high-byte crossing unsupported");p.bases.push_back(Byte(row[x]));unsigned bits=0;for(unsigned k=1;k<8;++k){check(row[x+k]>=row[x+k-1]&&row[x+k]-row[x+k-1]<=1,"bad vibrato staircase");bits|=(row[x+k]-row[x+k-1])<<(k-1);}p.masks.push_back(Byte(bits));}p.highs.push_back(Byte(high));rows.push_back(row);}
 for(unsigned i=0;i<p.samples.size();++i){int d=int(p.expected[i])-int(rows[p.sampleGroups[i]][p.samples[i]>>8]);check(std::abs(d)<=1,"vibrato residual range");p.residuals.push_back(d);}
}
inline Asm kernel(const Plan& p,unsigned tick,unsigned origin,unsigned frequency){Asm a;a.origin=origin;auto lda=[&](unsigned z){a.e({0xa5,z});};auto sta=[&](unsigned z){a.e({0x85,z});};auto imm=[&](unsigned v){a.e({0xa9,v&255});};a.label("reset");imm(0);for(unsigned i=0;i<4;++i)sta(phase+i);sta(group);imm(1);sta(event);a.e({0x60});
 a.label("play");a.e({0x18});for(unsigned i=0;i<4;++i){lda(phase+i);a.e({0x69,(p.increment>>(8*i))&255});sta(phase+i);}lda(phase+2);a.e({0x0a});lda(phase+3);a.e({0x2a});a.branch(0xb0,"folded");a.e({0x49,255});a.label("folded");sta(uHi);
 a.e({0xa6,event});lda(tick);a.jump(0xdd,"eventLo");a.branch(0xd0,"noEvent");lda(tick+1);a.jump(0xdd,"eventHi");a.branch(0xd0,"noEvent");a.jump(0xbd,"eventGroup");sta(group);a.e({0xe6,event});a.label("noEvent");
 // Block index = note group * 32 + high five bits of folded phase.
 lda(uHi);a.e({0x4a,0x4a,0x4a,0xa6,group});a.jump(0x1d,"groupOffsets");a.e({0xa8});a.jump(0xb9,"baseValues");sta(pitch02::baseLo);a.jump(0xb9,"bitMasks");sta(pitch02::factor);lda(uHi);a.e({0x29,7,0xaa});lda(pitch02::factor);a.jump(0x3d,"prefixMasks");a.e({0xaa,0x29,15,0xa8});a.jump(0xb9,"popcount");sta(pitch02::slope);a.e({0x8a,0x4a,0x4a,0x4a,0x4a,0xa8});a.jump(0xb9,"popcount");a.e({0x18,0x65,pitch02::slope,0x65,pitch02::baseLo});sta(output);a.e({0xa6,group});a.jump(0xbd,"highValues");a.e({0x69,0});sta(output+1);a.e({0x60});
 a.label("endCode");a.data=true;a.label("groupOffsets");for(unsigned g=0;g<p.notes.size();++g)a.e({g*32});a.label("baseValues");for(auto v:p.bases)a.e({v});a.label("bitMasks");for(auto v:p.masks)a.e({v});a.label("highValues");for(auto v:p.highs)a.e({v});a.label("prefixMasks");for(unsigned i=0;i<8;++i)a.e({(1u<<i)-1});a.label("popcount");for(unsigned i=0;i<16;++i)a.e({unsigned(std::popcount(i))});for(unsigned b=0;b<2;++b){a.label(b?"eventHi":"eventLo");for(auto v:p.starts)a.e({(v>>(8*b))&255});a.e({255});}a.label("eventGroup");for(auto v:p.groups)a.e({v});a.e({0});a.finish();return a;}
}

constexpr std::array<unsigned,14> regs{0,1,2,3,7,8,9,10,14,15,16,17,21,22};
constexpr unsigned prev=0x98,local=0xa6,corr=0xa8,cutLo=0x4d,cutHi=0x4e,corrWait=0xab,corrFlags=0xac;
constexpr unsigned ptr=0x6b,waitZ=0x6d,packetId=0x6e,repeatZ=0x6f,packetPtr=0x70,packetSize=0x72,queueIndex=0x73,pendingId=0x74,packetToken=0x75;
constexpr unsigned eventLoop=0x88, tickZ=0x89, readyZ=0x8b,sizeZ=0x8c, queueZ=0x02;
using R=std::array<Byte,14>;
struct Correction{unsigned tick;std::array<int,3> delta;};
struct Override{unsigned tick,repeat,id;};
struct Events {std::vector<Override> overrides;std::vector<std::vector<Byte>> packets;std::vector<Byte> schedule,eventAlphabet;bool nibbleEvents=false,loopEvents=false;std::vector<unsigned> prepIds,firstIds;std::vector<Correction> corrections;std::vector<Byte> packedCorrections;R prep{};unsigned removed=0,raw=0,events=0;};
inline int indexOf(unsigned r){auto i=std::find(regs.begin(),regs.end(),r);return i==regs.end()?-1:int(i-regs.begin());}
inline bool same(const Frame&a,const Frame&b){if(a.size()!=b.size())return false;for(unsigned i=0;i<a.size();++i)if(a[i].reg!=b[i].reg||a[i].value!=b[i].value)return false;return true;}
inline R split(const std::array<unsigned,3>& v,unsigned f1,unsigned f2,unsigned f3){return {Byte(f1),Byte(f1>>8),Byte(v[0]),Byte(v[0]>>8),Byte(f2),Byte(f2>>8),Byte(v[1]),Byte(v[1]>>8),Byte(f3),Byte(f3>>8),Byte(v[0]),Byte(v[0]>>8),Byte(v[2]&7),Byte(v[2]>>3)};}
inline Events planEvents(const Program&ref,const Source&s,const vib04::Plan& vp,const pitch02::SourceScore& score,const pitch02::GlidePlan& gl,unsigned pre,unsigned body,unsigned repeat,unsigned tail){
 Events e;e.packets.push_back({0});auto intern=[&](const Frame& f,bool raw){check(f.size()<128,"packet too long");std::vector<Byte> b{Byte(f.size()|(raw?128:0))};for(auto w:f){b.push_back(w.reg);b.push_back(w.value);}auto it=std::find(e.packets.begin(),e.packets.end(),b);if(it!=e.packets.end())return unsigned(it-e.packets.begin());check(e.packets.size()<255,"too many packets");e.packets.push_back(std::move(b));return unsigned(e.packets.size()-1);};
 const auto& predicted=gl.predicted;std::vector<std::optional<std::array<int,3>>> corrections(body+tail);std::vector<int> ids(body+tail,-1);R old{};e.firstIds.resize(repeat);
 for(unsigned t=0;t<ref.monitor.frameCycles.size();++t){auto f=ref.writesAt(t);R cur=old;Frame residual;for(auto w:f){int i=indexOf(w.reg);if(i>=0)cur[i]=w.value;else residual.push_back(w);}if(t<pre){e.prepIds.push_back(intern(f,true));e.prep=cur;old=cur;continue;}unsigned l=t-pre;unsigned r=std::min(l/body,repeat-1);l-=r*body;unsigned f1=cur[0]+256u*cur[1],f3=cur[8]+256u*cur[9];check(cur==split(s.expected.at(l),f1,vp.expected.at(l),f3),"source/arrangement parameter mismatch");std::array<int,3> c{int(f1)-int(predicted[0].at(l)),vp.residuals.at(l),int(f3)-int(predicted[1].at(l))};check(std::abs(c[0])<=1&&std::abs(c[1])<=1&&std::abs(c[2])<=1,"pitch correction too large");if(corrections[l])check(*corrections[l]==c,"pitch correction differs in repeat");else corrections[l]=c;
 Frame generated;for(unsigned i=0;i<regs.size();++i)if(cur[i]!=old[i])generated.push_back({Byte(regs[i]),cur[i]});generated.insert(generated.end(),residual.begin(),residual.end());bool raw=!same(generated,f);unsigned id=intern(raw?f:residual,raw);if(raw)++e.raw;else e.removed+=unsigned(f.size()-residual.size());if(l==0)e.firstIds[r]=id;else if(ids[l]>=0){if(unsigned(ids[l])!=id)e.overrides.push_back({l,r,id});}else ids[l]=id;old=cur;}
 for(unsigned l=0;l<corrections.size();++l){check(corrections[l].has_value(),"missing pitch correction");auto c=*corrections[l];if(c[0]||c[1]||c[2])e.corrections.push_back({l,c});}check(e.corrections.size()<255,"too many pitch corrections");unsigned nextCorr=0;for(auto c:e.corrections){unsigned w=c.tick-nextCorr,flags=0,id=0,n=0;for(unsigned v=0;v<3;++v)if(c.delta[v]){unsigned sign=c.delta[v]>0?1u:2u;flags|=sign<<(v*2);id=v*2+sign;++n;}while(w>254){e.packedCorrections.insert(e.packedCorrections.end(),{0,254,0});w-=255;}if(n==1&&w<31)e.packedCorrections.push_back(Byte((w<<3)|id));else e.packedCorrections.insert(e.packedCorrections.end(),{0,Byte(w),Byte(flags)});nextCorr=c.tick+1;}check(e.packedCorrections.size()<255,"packed shared pitch corrections too long");e.packedCorrections.push_back(255);
 // Tick zero is a per-repeat packet, because the register history can differ.
 // All later event packets are shared. WAIT is a count of empty intervening ticks.
 unsigned next=0;for(unsigned l=1;l<ids.size();++l){check(ids[l]>=0,"missing event id");if(!ids[l])continue;while(l-next>254){e.schedule.insert(e.schedule.end(),{254,0});next+=255;}e.schedule.push_back(Byte(l-next));e.schedule.push_back(Byte(ids[l]));next=l+1;++e.events;}e.schedule.insert(e.schedule.end(),{255,0});check(e.packets.size()<15,"packed event dictionary exceeds 14 IDs");std::vector<Byte> packed;for(unsigned i=0;i<e.schedule.size();i+=2){unsigned w=e.schedule[i],id=e.schedule[i+1];if(w==255)packed.push_back(255);else if(w<15)packed.push_back(Byte((w<<4)|id));else packed.insert(packed.end(),{240,Byte(w),Byte(id)});}e.schedule=std::move(packed);
 // Reuse a byte-sized event (duration + packet ID) through a nibble
 // alphabet. Only choose this format for short single-byte events, with
 // enough space saved to pay for the alphabet. The original sparse
 // extended WAIT encoding remains available.
 std::set<Byte> alphabet(e.schedule.begin(),e.schedule.end());
 if(!alphabet.count(240)&&alphabet.size()<=16&&e.schedule.size()<=510&&
    (e.schedule.size()+1)/2+alphabet.size()+16<e.schedule.size()){
  e.eventAlphabet.assign(alphabet.begin(),alphabet.end());std::vector<Byte> nibbles;
  for(size_t i=0;i<e.schedule.size();++i){auto k=unsigned(std::lower_bound(e.eventAlphabet.begin(),e.eventAlphabet.end(),e.schedule[i])-e.eventAlphabet.begin());if(i&1)nibbles.back()|=Byte(k<<4);else nibbles.push_back(Byte(k));}
  for(size_t i=0;i<e.schedule.size();++i)check(e.eventAlphabet.at((nibbles[i/2]>>((i&1)*4))&15)==e.schedule[i],"event alphabet round trip failed");
  e.schedule=std::move(nibbles);e.nibbleEvents=true;
  // Repeated packed phrases use a reserved $FF marker, repeat count and
  // absolute packed-stream start index. No nested loops; no song-specific positions.
  const auto original=e.schedule; std::vector<Byte> encoded;
  for(size_t i=0;i<original.size();){size_t bestLen=0,bestCount=0,bestGain=0;
   for(size_t len=1;i+2*len<=original.size();++len){size_t count=1;while(i+(count+1)*len<=original.size()&&std::equal(original.begin()+i,original.begin()+i+len,original.begin()+i+count*len))++count;size_t saved=(count-1)*len;if(saved>3&&saved-3>bestGain){bestGain=saved-3;bestLen=len;bestCount=count;}}
   if(bestGain>0&&encoded.size()+bestLen+3<255){auto start=encoded.size();encoded.insert(encoded.end(),original.begin()+i,original.begin()+i+bestLen);encoded.insert(encoded.end(),{255,Byte(bestCount),Byte(start)});i+=bestLen*bestCount;}
   else encoded.push_back(original[i++]);
  }
  if(std::find(original.begin(),original.end(),Byte(255))==original.end()&&original.size()>encoded.size()+37){e.schedule=std::move(encoded);e.loopEvents=true;}
  if(e.loopEvents){std::vector<Byte> decoded;unsigned pc=0,count=0;while(pc<e.schedule.size()){auto b=e.schedule[pc++];if(b!=255)decoded.push_back(b);else{check(pc+1<e.schedule.size(),"truncated phrase marker");if(!count)count=e.schedule[pc];if(--count)pc=e.schedule[pc+1];else pc+=2;}check(decoded.size()<=original.size(),"phrase expansion overflow");}check(decoded==original,"phrase compression round trip");}
 }return e;
}
inline Program makeProgram(Program p,const osc04::Plan& kp,const vib04::Plan& vp,const pitch02::SourceScore& score,const pitch02::GlidePlan& gl,const Events& ev,unsigned pre,unsigned body,unsigned repeat,unsigned tail,bool buffered){
 check(pre<256&&body+tail<65535&&repeat>=2&&repeat<255,"unsupported arrangement");std::vector<Frame> trace;for(unsigned i=0;i<p.monitor.frameCycles.size();++i)trace.push_back(p.writesAt(i));
 // Put the music kernels first after the fixed PRG/PSID entry routines. The
 // reset/prefetch and write-loop instruction sequence is the legacy one.
 Asm::stateFixes.clear();Asm::stateOps.clear();Asm::embeddedState.clear();Asm a;a.origin=loadAddress;check(ev.nibbleEvents,"zero-page-free profile needs nibble events"); a.labels.emplace("tick",tickZ);a.labels.emplace("tickHi",tickZ+1);a.labels.emplace("ready",readyZ);a.labels.emplace("size",sizeZ);a.labels.emplace("queue",queueZ);a.labels.emplace("queueValue",queueZ+1);auto lda=[&](unsigned z){a.e({0xa5,z});};auto sta=[&](unsigned z){a.e({0x85,z});};auto imm=[&](unsigned v){a.e({0xa9,v&255});};auto call=[&](const char* n){a.jump(0x20,n);};auto jmp=[&](const char* n){a.jump(0x4c,n);};auto eq16=[&](unsigned z,unsigned value,const std::string& no){lda(z);a.e({0xc9,value&255});a.branch(0xd0,no);lda(z+1);a.e({0xc9,value>>8});a.branch(0xd0,no);};
 // Both file formats use the same relocated musical image. The BASIC
 // entry is executed only by PRG, never by PSID Init/Play.
 constexpr unsigned playedTick=0x94,queueTemp=0x90,savedIndex=0x91;
 std::vector<unsigned> queueFixes;auto queueOp=[&](unsigned op){a.raw({op});queueFixes.push_back(unsigned(a.b.size()));a.raw({0,0});};
 a.raw({0x0b,0x08,10,0,0x9e,'2','0','6','1',0,0,0});
 a.raw({0x78,0xd8,0xa9,0x35,0x85,0x01,0xa9,0});call("init");
 if(p.config.projectMode==Config::ProjectMode::gameRaster){a.label("rasterWait");a.raw({0xad,0x11,0xd0});a.branch(0x10,"rasterWait");a.label("rasterWrap");a.raw({0xad,0x11,0xd0});a.branch(0x30,"rasterWrap");call("play");jmp("rasterWait");}else{a.label("rasterWait");a.raw({0xad,0x11,0xd0});a.branch(0x30,"rasterWait");a.raw({0xad,0x12,0xd0});a.branch(0xd0,"rasterWait");call("play");a.label("rasterLeave");a.raw({0xad,0x12,0xd0});a.branch(0xf0,"rasterLeave");jmp("rasterWait");}
 a.label("init");a.e({0x08,0xd8});imm(0);a.raw({0xa2});a.label("bssCount");a.raw({0});a.label("clearState");a.raw({0x9d});a.label("bssAddress");a.raw({0,0,0xca});a.branch(0x10,"clearState");a.e({0xa2,24});a.label("clear");a.abs(0x9d,0xd400);a.e({0xca});a.branch(0x10,"clear");imm(0);sta(tickZ);sta(tickZ+1);call("reset");if(buffered)call("decode");a.e({0x28,0x60});
 a.label("play");
 if(buffered){
  // Same cycle schedule as the Legacy writer, before any decode work.
  lda(readyZ);a.branch(0xd0,"haveFrame");a.e({0x60});a.label("haveFrame");lda(sizeZ);a.branch(0xf0,"noWrites");a.e({0xa0,0});a.label("output");queueOp(0xb9);a.e({0xaa,0xc8});queueOp(0xb9);a.e({0xea});a.abs(0x9d,0xd400);a.e({0xc8,0xc4,sizeZ});a.branch(0xd0,"output");a.label("noWrites");
  a.e({0xe6,playedTick});a.branch(0xd0,"playedReady");a.e({0xe6,playedTick+1});a.label("playedReady");a.e({0x08,0xd8});call("decode");a.e({0x28,0x60});
  a.label("decode");imm(0);sta(readyZ);sta(sizeZ);eq16(tickZ,pre+body*repeat+tail,"activeDecode");a.e({0x60});a.label("activeDecode");imm(1);sta(readyZ);call("body");a.e({0xe6,tickZ});a.branch(0xd0,"tickReady");a.e({0xe6,tickZ+1});a.label("tickReady");a.e({0x60});
  // Append a register/value pair, preserving the index used by the caller.
  a.label("appendX");sta(queueTemp);a.e({0x84,savedIndex,0xa4,sizeZ,0x8a});queueOp(0x99);a.e({0xc8});lda(queueTemp);queueOp(0x99);a.e({0xc8,0x84,sizeZ,0xa4,savedIndex,0x60});
  a.label("appendY");sta(queueTemp);a.e({0x86,savedIndex,0xa6,sizeZ,0x98});queueOp(0x9d);a.e({0xe8});lda(queueTemp);queueOp(0x9d);a.e({0xe8,0x86,sizeZ,0xa6,savedIndex,0x60});
 }else{a.e({0x08,0xd8});eq16(tickZ,pre+body*repeat+tail,"activePlay");a.e({0x28,0x60});a.label("activePlay");call("body");a.e({0xe6,tickZ});a.branch(0xd0,"tickReady");a.e({0xe6,tickZ+1});a.label("tickReady");a.e({0x28,0x60});}
 // Append independently assembled kernels. They have internal relocation.
 auto knobs=osc04::kernel(kp,a.origin+a.b.size());a.b.insert(a.b.end(),knobs.b.begin(),knobs.b.end());auto pitch=pitch02::kernel(score,gl,a.origin+a.b.size());a.b.insert(a.b.end(),pitch.b.begin(),pitch.b.end());auto vib=vib04::kernel(vp,local,a.origin+a.b.size(),pitch.labels.at("freqNormalized"));a.b.insert(a.b.end(),vib.b.begin(),vib.b.end());
 a.label("reset");imm(0);a.e({0xa2,13});a.label("clearPrev");a.e({0x95,prev,0xca});a.branch(0x10,"clearPrev");for(unsigned j=0;j<ev.prep.size();++j)if(ev.prep[j]){imm(ev.prep[j]);sta(prev+j);}imm(0);sta(repeatZ);jmp("resetMusic");
 a.label("resetMusic");a.abs(0x20,knobs.labels.at("reset"));a.abs(0x20,vib.labels.at("reset"));imm(0);for(unsigned v=0;v<2;++v){sta(pitch02::target+v*pitch02::stride);sta(pitch02::left+v*pitch02::stride);}imm(0);sta(local);sta(local+1);sta(corr);call("loadCorr");
 // Pointers are stored in the emitted image, then copied to ZP. The event
 // decoder can run arbitrary sparse lists, not just hard-coded tick positions.
 if(ev.nibbleEvents){imm(0);sta(ptr);sta(ptr+1);if(ev.loopEvents)sta(eventLoop);}else{a.jump(0xad,"eventAddress");sta(ptr);a.jump(0xad,"eventAddressHi");sta(ptr+1);}call("readEvent");a.e({0x60});
 a.label("body");lda(tickZ+1);a.branch(0xd0,"music");lda(tickZ);a.e({0xc9,pre});a.branch(0xb0,"music");a.e({0xaa});a.jump(0xbd,"prepIds");sta(packetId);jmp("emitPacket");
 a.label("music");eq16(local,body+tail,"go");a.e({0x60});a.label("go");
 a.abs(0x20,knobs.labels.at("play"));a.abs(0x20,pitch.labels.at("play"));a.abs(0x20,vib.labels.at("play"));
 // Exact frequency residuals: all three voices share one correction stream.
 lda(corrWait);a.branch(0xf0,"correctPitch");a.e({0xc9,255});a.branch(0xf0,"afterCorr");a.e({0xc6,corrWait});jmp("afterCorr");a.label("correctPitch");lda(corrFlags);a.e({0xa2,pitch02::freqOut,0xa0,3});a.abs(0x20,knobs.labels.at("adjust"));call("loadCorr");a.label("afterCorr");
 lda(osc04::output+8);a.e({0x29,7});sta(cutLo);lda(osc04::output+9);for(unsigned j=0;j<3;++j)a.e({0x4a,0x66,osc04::output+8});lda(osc04::output+8);sta(cutHi);lda(osc04::output);sta(osc04::output+8);lda(osc04::output+1);sta(osc04::output+9);
 // Pick a sparse musical event. The repeated Song shares its event list.
 lda(local);a.e({0x05,local+1});a.branch(0xd0,"laterEvent");a.e({0xa6,repeatZ});a.jump(0xbd,"firstIds");sta(packetId);jmp("advance");a.label("laterEvent");lda(waitZ);a.branch(0xf0,"eventNow");a.e({0xc9,255});a.branch(0xf0,"noEvent");a.e({0xc6,waitZ});lda(waitZ);a.branch(0xf0,"eventNow");a.label("noEvent");imm(0);sta(packetId);jmp("advance");a.label("eventNow");lda(pendingId);sta(packetId);call("readEvent");a.e({0xe6,waitZ}); // countdown starts at next tick; undo overflow for sentinel below
 lda(waitZ);a.branch(0xd0,"advance");a.e({0xc6,waitZ});a.label("advance");for(unsigned k=0;k<ev.overrides.size();++k){auto o=ev.overrides[k];auto skip="skipOverride"+std::to_string(k);eq16(local,o.tick,skip);lda(repeatZ);a.e({0xc9,o.repeat});a.branch(0xd0,skip);imm(o.id);sta(packetId);a.label(skip);}a.e({0xe6,local});a.branch(0xd0,"noLocalCarry");a.e({0xe6,local+1});a.label("noLocalCarry");
 // Native kernels write into a contiguous register shadow (ordinary RAM in the protected profile).
 // X indexes the musical registers; the SID packet is emitted directly.
 // Raw exceptional frames must replace, not append to, the native writes.
 // Always update the previous-register shadow, even on a raw frame.
 a.e({0xa4,packetId});a.jump(0xb9,"packetHeaders");a.branch(0x10,"directStage");jmp("rawShadow");a.label("directStage");
 for(unsigned i=0;i<2;++i){auto next="directNext"+std::to_string(i);lda(pitch02::freqOut+i);a.e({0xc5,prev+i});a.branch(0xf0,next);sta(prev+i);if(buffered){a.e({0xa2,regs[i]});call("appendX");}else a.abs(0x8d,0xd400+regs[i]);a.label(next);}a.e({0xa2,2});a.label("writeLoop");a.e({0xb5,pitch02::freqOut,0xd5,prev});a.branch(0xf0,"writeNext");a.e({0x95,prev});a.jump(0xbc,"registerMap");if(buffered)call("appendY");else a.abs(0x99,0xd400);a.label("writeNext");a.e({0xe8,0xe0,unsigned(regs.size())});a.branch(0xd0,"writeLoop");jmp("emitPacket");
 a.label("rawShadow");a.e({0xa2,unsigned(regs.size()-1)});a.label("shadowLoop");a.e({0xb5,pitch02::freqOut,0x95,prev,0xca});a.branch(0x10,"shadowLoop");
 a.label("emitPacket");a.e({0xa4,packetId});a.jump(0xb9,"packetHeaders");a.e({0x29,127});a.branch(0xf0,"done");a.e({0xaa});a.jump(0xb9,"packetLo");a.jump(0x8d,"regOperand");a.jump(0xb9,"packetHi");a.jump(0x8d,"regOperandHi");a.jump(0xb9,"valueLo");a.jump(0x8d,"valueOperand");a.jump(0xb9,"valueHi");a.jump(0x8d,"valueOperandHi");a.e({0x8a,0xa8,0x88});a.label("copy");a.raw({0xbe});a.label("regOperand");a.raw({0});a.label("regOperandHi");a.raw({0});a.raw({0xb9});a.label("valueOperand");a.raw({0});a.label("valueOperandHi");a.raw({0});if(buffered)call("appendX");else a.abs(0x9d,0xd400);a.e({0x88});a.branch(0x10,"copy");a.label("done");eq16(local,body,"noReset");lda(repeatZ);a.e({0xc9,repeat-1});a.branch(0xf0,"noReset");a.e({0xe6,repeatZ});jmp("resetMusic");a.label("noReset");a.e({0x60});a.label("readEvent");if(ev.nibbleEvents){
 // The two-byte cursor contains a packed-byte index and nibble phase.
 a.label("eventFetch");a.e({0xa6,ptr});a.jump(0xbd,"packedEvents");a.e({0xa4,ptr+1});a.branch(0xd0,"highNibble");
 if(ev.loopEvents){a.e({0xc9,255});a.branch(0xd0,"notLoop");a.e({0xe8,0xa4,eventLoop});a.branch(0xd0,"loopCount");a.jump(0xbd,"packedEvents");sta(eventLoop);a.label("loopCount");a.e({0xe8,0xc6,eventLoop});a.branch(0xf0,"loopEnd");a.jump(0xbd,"packedEvents");sta(ptr);jmp("eventFetch");a.label("loopEnd");a.e({0xe8,0x86,ptr});jmp("eventFetch");a.label("notLoop");}
 a.e({0xe6,ptr+1,0x29,15});a.branch(0x10,"eventLookup");a.label("highNibble");a.e({0x4a,0x4a,0x4a,0x4a,0xc6,ptr+1,0xe6,ptr});a.label("eventLookup");a.e({0xaa});a.jump(0xbd,"eventAlphabet");a.e({0xc9,255});a.branch(0xf0,"eventWait");a.e({0x48,0x29,15});sta(pendingId);a.e({0x68,0x4a,0x4a,0x4a,0x4a});a.label("eventWait");sta(waitZ);a.e({0x60});
 }else{a.e({0xa0,0,0xb1,ptr,0xc9,255});a.branch(0xd0,"notEndEvent");sta(waitZ);a.e({0x60});a.label("notEndEvent");a.e({0xc9,240});a.branch(0xf0,"longEvent");a.e({0x48,0x29,15});sta(pendingId);a.e({0x68,0x4a,0x4a,0x4a,0x4a});sta(waitZ);imm(1);jmp("advanceEvent");a.label("longEvent");a.e({0xc8,0xb1,ptr});sta(waitZ);a.e({0xc8,0xb1,ptr});sta(pendingId);imm(3);a.label("advanceEvent");a.e({0x18,0x65,ptr});sta(ptr);a.branch(0x90,"noEventCarry");a.e({0xe6,ptr+1});a.label("noEventCarry");a.e({0x60});}
 a.label("loadCorr");a.e({0xa6,corr});a.jump(0xbd,"packedCorr");a.e({0xc9,255});a.branch(0xd0,"corrPresent");sta(corrWait);a.e({0x60});a.label("corrPresent");a.e({0xe8,0xc9,0});a.branch(0xf0,"corrExtended");a.e({0x48,0x29,7,0xa8});a.jump(0xb9,"corrCodes");sta(corrFlags);a.e({0x68,0x4a,0x4a,0x4a});sta(corrWait);a.e({0x86,corr,0x60});a.label("corrExtended");a.jump(0xbd,"packedCorr");sta(corrWait);a.e({0xe8});a.jump(0xbd,"packedCorr");sta(corrFlags);a.e({0xe8,0x86,corr,0x60});a.data=true;a.labels.emplace("registerMap",a.origin+a.b.size()-2);for(unsigned i=2;i<regs.size();++i)a.e({regs[i]});a.label("corrCodes");a.e({0,1,2,4,8,16,32,0});a.label("packedCorr");for(auto v:ev.packedCorrections)a.e({v});
 a.label("prepIds");for(auto v:ev.prepIds)a.e({v});a.label("firstIds");for(auto v:ev.firstIds)a.e({v});
 // Reversed structure-of-arrays packet layout; operand-patched indexed copy preserves order.
 a.label("packetHeaders");for(auto& packet:ev.packets)a.e({packet.at(0)});// Intern register and value strings independently. Reuse substrings and suffix/prefix overlaps.
 std::vector<std::vector<Byte>> parts;for(auto& packet:ev.packets){unsigned n=packet[0]&127;std::vector<Byte> r,v;for(unsigned i=n;i>0;--i){r.push_back(packet[2*i-1]);v.push_back(packet[2*i]);}parts.push_back(std::move(r));parts.push_back(std::move(v));}std::vector<unsigned> order(parts.size());std::iota(order.begin(),order.end(),0);std::stable_sort(order.begin(),order.end(),[&](unsigned x,unsigned y){return parts[x].size()>parts[y].size();});std::vector<Byte> pool;std::vector<unsigned> offsets(parts.size());for(auto i:order){auto& row=parts[i];auto at=std::search(pool.begin(),pool.end(),row.begin(),row.end());if(row.empty()||at!=pool.end()){offsets[i]=unsigned(at-pool.begin());continue;}unsigned overlap=std::min(pool.size(),row.size());while(overlap&&!std::equal(pool.end()-overlap,pool.end(),row.begin()))--overlap;offsets[i]=unsigned(pool.size()-overlap);pool.insert(pool.end(),row.begin()+overlap,row.end());}unsigned pa=a.origin+a.b.size()+4*ev.packets.size();for(unsigned k=0;k<4;++k){a.label(k==0?"packetLo":k==1?"packetHi":k==2?"valueLo":"valueHi");for(unsigned i=0;i<ev.packets.size();++i)a.e({((pa+offsets[i*2+k/2])>>(8*(k&1)))&255});}a.b.insert(a.b.end(),pool.begin(),pool.end());
 if(ev.nibbleEvents){a.label("eventAlphabet");a.b.insert(a.b.end(),ev.eventAlphabet.begin(),ev.eventAlphabet.end());a.label("packedEvents");}else{unsigned evAddr=a.origin+a.b.size()+2;a.label("eventAddress");a.e({evAddr&255});a.label("eventAddressHi");a.e({evAddr>>8});}a.b.insert(a.b.end(),ev.schedule.begin(),ev.schedule.end());unsigned maxQueue=0;for(auto& f:trace)maxQueue=std::max(maxQueue,unsigned(f.size()*2));check(maxQueue<=56,"zero-page queue capacity exceeded");a.finish();
 
 p.image=std::move(a.b);p.image.insert(p.image.end(),biscot::nativeSidLengthTag.begin(),biscot::nativeSidLengthTag.end());p.image.resize(p.image.size()+8,0);unsigned imageEnd=loadAddress+p.image.size();auto allocated=Asm::allocateState(imageEnd);for(auto [at,z]:Asm::stateFixes){auto index=at-loadAddress;check(index+1<p.image.size(),"state fix outside image");unsigned address=Asm::embeddedState.count(z)?Asm::embeddedState.at(z):allocated.at(z);p.image[index]=Byte(address);p.image[index+1]=Byte(address>>8);}p.image[a.labels.at("bssCount")-loadAddress]=Byte(Asm::bssEnd-Asm::bssBegin-1);unsigned bssOperand=a.labels.at("bssAddress")-loadAddress;p.image[bssOperand]=Byte(Asm::bssBegin);p.image[bssOperand+1]=Byte(Asm::bssBegin>>8);if(buffered){const unsigned queue=(Asm::bssEnd+255)&~255u;for(auto at:queueFixes){p.image.at(at)=Byte(queue);p.image.at(at+1)=Byte(queue>>8);}Asm::bssEnd=queue+std::max(2u,maxQueue);}p.init=a.labels.at("init");p.play=a.labels.at("play");p.tickAddress=allocated.at(buffered?playedTick:tickZ);p.monitor.used=unsigned(p.image.size());p.monitor.peakCycles=0;p.independentStreams=true;p.streamFrames=std::move(trace);p.recordSteps.clear();for(unsigned i=0;i<p.streamFrames.size();++i)p.recordSteps.push_back(i);return p;
}

// Build the specialized musical model from typed source observations, not
// from files, filenames, a fixed MIDI pattern, or a prerecorded SID.
struct Arrangement {unsigned pre=0,body=0,repeat=0,tail=0;};
inline Arrangement arrangement(const NativeResolvedInput& in){
 check(!in.config.dual&&!in.config.ntsc&&in.loopSection<0&&!in.config.loop&&!in.mathTicks.empty(),"Research math requires a finite repeated single-SID PAL Song");
 check(in.sourceSpans.size()==in.sections.size()&&!in.sections.empty(),"Missing source spans");
 Arrangement a;const int song=in.sourceSpans.front().songSlot;unsigned begin=0;
 for(unsigned i=0;i<in.sections.size();++i){auto s=in.sections[i];auto span=in.sourceSpans[i];check(span.songSlot==song&&span.begin==begin&&span.end==s.end&&s.end>begin,"Multiple Song or invalid span");const auto n=s.end-begin;
  if(span.kind==NativeSpanKind::preparation){check(!a.body&&!a.pre&&s.repeats==1,"Unsupported preparation");a.pre=n;}
  else if(span.kind==NativeSpanKind::body){check(!a.tail&&(!a.body||a.body==n)&&span.sourceTickOffset==0,"Unsupported repeated body");a.body=n;a.repeat+=s.repeats;}
  else if(span.kind==NativeSpanKind::tail){check(a.body&&!a.tail&&s.repeats==1&&span.sourceTickOffset==int(a.body),"Unsupported tail");a.tail=n;}
  else check(false,"Unsupported source span");begin=s.end;
 }
 check(begin==in.frames.size()&&a.repeat>=2&&a.repeat<255&&a.pre<256&&a.body+a.tail==in.mathTicks.size()&&uint64_t(a.pre)+uint64_t(a.body)*a.repeat+a.tail<65535,"Research arrangement range");return a;
}
inline unsigned wordFrequency(const NativeMathVoice& v){return v.frequency;}
inline Source sourceModel(const NativeResolvedInput& in){
 constexpr double tau=6.2831853071795864769;Source s;const auto& ticks=in.mathTicks;check(!ticks.empty(),"Missing musical observations");const double increment=ticks.front().phase[0];check(increment>0.&&increment<.25,"Unsupported oscillator rate");s.increment=uint32_t(std::llround(increment*4294967296.));
 auto sameDouble=[](double a,double b){return std::isfinite(a)&&std::isfinite(b)&&std::abs(a-b)<1.e-8;};
 for(unsigned i=0;i<ticks.size();++i){const auto& t=ticks[i];check(t.filterPresent&&t.lfoPresent[0]&&t.lfoPresent[1]&&t.lfoPresent[2],"Incomplete LFO/filter observations");for(const auto& v:t.voice)check(v.present&&!v.fragment,"Fragment or missing voice");
  const double phase=std::fmod(increment*(i+1),1.);check(std::abs(phase-t.phase[0])<1.e-8&&std::abs(std::sin(tau*phase)-t.lfo[0])<1.e-6,"Nonconstant sine source");
  check(sameDouble(t.cutoffDepth[1],0)&&sameDouble(t.cutoffDepth[2],0),"Additional cutoff LFO");
  const std::array<double,3> bases{t.voice[0].pwmBase,t.voice[1].pwmBase,t.cutoffBase};const std::array<double,3> depths{t.voice[0].pwmDepth,t.voice[1].pwmDepth,t.cutoffDepth[0]};
  const std::array<unsigned,3> values{t.voice[0].pwm,t.voice[1].pwm,t.cutoff};
  check(sameDouble(t.voice[2].pwmBase,bases[0])&&sameDouble(t.voice[2].pwmDepth,depths[0])&&t.voice[2].pwm==values[0],"Unsupported PWM alias");
  for(unsigned k=0;k<3;++k){const auto base=std::lround(bases[k]);check(sameDouble(bases[k],double(base))&&base>=0&&base<4096,"Noninteger knob base");const unsigned max=k<2?4095:2047;if(!i)s.routes[k]={int(base),depths[k],max};check(s.routes[k].base==base&&sameDouble(s.routes[k].depth,depths[k]),"Variable modulation route");const unsigned want=unsigned(std::clamp(std::floor(base+t.lfo[0]*depths[k]+.5),0.,double(max)));check(want==values[k],"Additional nonlinear knob modulation");}
  s.expected.push_back(values);
 }
 return s;
}
inline vib04::Plan vibratoModel(const NativeResolvedInput& in){
 vib04::Plan p;const auto& ticks=in.mathTicks;const auto increment=ticks.front().phase[1];check(increment>0.&&increment<1.,"Unsupported vibrato rate");p.increment=uint32_t(std::llround(increment*4294967296.));check(p.increment!=0,"Invalid vibrato phase increment");uint32_t ph=0;
 for(unsigned i=0;i<ticks.size();++i){const auto& t=ticks[i];const auto& v=t.voice[1];check(v.present&&!v.fragment&&std::abs(v.vibratoDepth-.5)<1.e-10&&v.glide==0.,"Unsupported vibrato depth or glide");ph+=p.increment;const auto folded=vib04::folded(ph);check(std::abs(double(folded)/65536.*2.-1.-t.lfo[1])<.00005,"Nonconstant triangular vibrato");const double base=v.pitch-v.vibratoDepth*t.lfo[1];const auto note=std::lround(base);check(note>=0&&note<=127&&std::abs(base-note)<1.e-6,"Noninteger vibrato note");auto it=std::find(p.notes.begin(),p.notes.end(),unsigned(note));if(it==p.notes.end()){p.notes.push_back(unsigned(note));it=p.notes.end()-1;}const unsigned g=unsigned(it-p.notes.begin());if(p.sampleGroups.empty()||p.sampleGroups.back()!=g){p.starts.push_back(i);p.groups.push_back(g);}p.sampleGroups.push_back(g);p.samples.push_back(folded);p.expected.push_back(v.frequency);}
 check(p.notes.size()<=4&&p.starts.size()<255,"Research vibrato note range");vib04::fitTable(p);return p;
}
inline pitch02::SourceScore scoreModel(const NativeResolvedInput& in,const Arrangement& a,std::array<std::vector<unsigned>,2>& expected){
 pitch02::SourceScore score;const auto grid=unsigned(std::llround(in.config.stepFrames()*65536.));check(grid>=65536&&grid<255u*65536,"Research glide grid range");
 for(unsigned i=0;i<2;++i){const unsigned op=i*2;std::vector<unsigned> starts;int note=-999,pattern=-999,step=-999,row=-999;
  for(unsigned t=0;t<in.mathTicks.size();++t){const auto& v=in.mathTicks[t].voice[op];check(v.present&&!v.fragment,"Missing glide voice");expected[i].push_back(v.frequency);if(t<a.body&&(v.note!=note||v.pattern!=pattern||v.step!=step||v.row!=row)){check(v.note>=0&&v.pattern>=0&&v.step>=0&&v.glide>0.,"Unsupported glide source note");starts.push_back(t);note=v.note;pattern=v.pattern;step=v.step;row=v.row;}}
  check(!starts.empty()&&starts.front()==0,"Missing glide note start");unsigned frac=65535,at=0;for(auto start:starts){check(start==at,"Nonuniform source note grid");frac+=grid;const unsigned dur=frac>>16;frac&=65535;check(dur==6||dur==7,"Research glide duration range");score.durations[i].push_back(dur);at+=dur;}
  check(at+2<=expected[i].size(),"Missing glide release tail");
 }
 return score;
}
inline Program reference(const NativeResolvedInput& in){
 Program p;p.config=in.config;p.config.loop=false;p.arranged=true;p.independentStreams=true;p.streamFrames=in.frames;p.previewReleaseSeconds=.02;p.rowFrames=in.rowFrames;p.patternFrames=in.patternFrames;p.orderFrames=in.orderFrames;
 unsigned begin=0;for(auto sec:in.sections){for(unsigned rep=0;rep<sec.repeats;++rep)for(unsigned t=begin;t<sec.end;++t)p.recordSteps.push_back(t);begin=sec.end;}p.monitor.frameCycles.resize(p.recordSteps.size());return p;
}
inline Program build(const NativeResolvedInput& in,bool buffered){
 check(in.compiledTail,"Research math requires resolved release tail");const auto a=arrangement(in);auto s=sourceModel(in);auto kp=osc04::makePlan(s);auto vp=vibratoModel(in);std::array<std::vector<unsigned>,2> freq;auto score=scoreModel(in,a,freq);auto gl=pitch02::makeGlidePlan(score,freq);auto ref=reference(in);auto ev=planEvents(ref,s,vp,score,gl,a.pre,a.body,a.repeat,a.tail);
 
 Asm::embedCandidates.clear();Asm::embeddedState.clear();auto draft=makeProgram(ref,kp,vp,score,gl,ev,a.pre,a.body,a.repeat,a.tail,buffered);(void)draft;Asm::chooseEmbedded();auto p=makeProgram(std::move(ref),kp,vp,score,gl,ev,a.pre,a.body,a.repeat,a.tail,buffered);
 check(Asm::bssEnd<=0x9c00,"Mathematical kernel exceeds safe RAM");p.bssBytes=Asm::bssEnd-(loadAddress+unsigned(p.image.size()));p.freePageStart=uint8_t((Asm::bssEnd+255)>>8);p.freePageCount=uint8_t(0xa0-p.freePageStart);p.zeroPageBytes=0;p.monitor.used=unsigned(p.image.size())+p.bssBytes;p.monitor.total=0xa000-loadAddress;p.profile=buffered?ExportProfile::compact:ExportProfile::fast;p.config.bufferedWrites=buffered;return p;
}
} // namespace
