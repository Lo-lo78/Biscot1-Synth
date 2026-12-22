#include "../Source/TrackerC64Song.h"
#include "TrackerC64FilterOwnershipRegression.h"
#include "../Source/TrackerC64Session.h"
#include <iostream>
#include <stdexcept>
#include <thread>
#include "../Source/SidNativeSession.h"
#include "../Source/SidPlayerParameters.h"
#include <builders/residfp-builder/residfp/EnvelopeGenerator.h>
using namespace biscot;
using namespace biscot::c64tracker;
static void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
// Reproduce the Player Original factory controls using the same NativeSidSession.
static void original(SidNativeSession& s){for(unsigned c=0;c<s.chipCount();++c){s.selectChip(c);const auto v=[&](size_t i){return sidPlayerParameters[sidChipParameter(i,c)].initial;};s.setChipStereoPosition(unsigned(v(sidStereoPositionIndex)));for(unsigned i=0;i<3;++i){const auto j=sidVoiceIndex(i);s.setVoice(i,v(j)/100.,false,0);const auto k=sidEventPanIndex(i);s.setEventPan(i,v(k),v(k+1),v(k+2),v(k+3));const auto sh=sidShapeIndex(i);s.setVoiceShape(i,v(sh+2)/100.,v(sh)/100.,unsigned(v(sh+1)),sidVoiceWaveReplacements(i,v));s.setNoiseSynthesis(i,sidPlayerNoiseSynthesis(i,v),true);}s.setVoice(3,sidPlayerDigiLevel(v(28),unsigned(v(sidFilterEngineIndex))),false);s.setDigiBoost(v(32)>0);s.setNoise(v(sidNoiseCharacterIndex),v(sidNoisePitchFor(0)),v(sidNoisePitchFor(1)),v(sidNoisePitchFor(2)));s.setDelaySends(0,0,0,0);s.setCutoffDepth(v(sidCutoffDepthIndex)/100.);s.setFilter(0,0,0,0,0,false);s.setFilterEngine(unsigned(v(sidFilterEngineIndex)));s.setFilterGains(v(47)/100.,v(48)/100.,v(49)/100.);s.setFilterIO(0,0);s.setOutputRouting({});}s.selectChip(0);}
int main(){try{
 testNativeSharedFilterLfo();
 auto b=initialBank();auto& p=b.at(0);p.length=4;
 p.cells(0,0)={{1,60},{2004,2},{2008,2},{2009,4},{2010,10},{2011,3},{2007,2048}};
 p.cells(1,0)={{1,64}};p.cells(2,0)={{1,67}};p.cells(3,0)={{1,72}};
 TrackerSong s;s.laneLengths={1,1,1};auto& e=s.atStep(0,0);e.insert(1);e.values[1]=0;e.values[6]=4;
 TrackerSong second=s;second.lanes[0][0].insert(3);second.lanes[0][0].values[3]=12;
 for(bool dual:{false,true})for(bool ntsc:{false,true}){
  Config c;c.dual=dual;c.ntsc=ntsc;c.model8580=false;c.second8580=true;c.title="Native test";
  auto out=compileSong(c,b,{&s,&second});check(out.fits(),"RAM");auto sid=out.sid();auto prg=out.prg();
  check(sid[5]==(dual?3:2)&&sid[0x7a]==(dual?0x42:0),"PSID header");
  check(prg[0]==1&&prg[1]==8&&out.monitor.used==out.image.size(),"PRG and RAM accounting");
  const int ms=static_cast<int>(std::ceil(1000.*(out.monitor.frameCycles.size()/c.frameRate()+out.previewReleaseSeconds)));
  check(sidV5EmbeddedLengthMs(sid.data(),sid.size(),1)==ms,"Finite native SID duration");
  auto damaged=sid;damaged.back()^=1;check(sidV5EmbeddedLengthMs(damaged.data(),damaged.size(),1)<0,"Reject damaged duration record");
  check(sidV5EmbeddedLengthMs(sid.data(),sid.size(),2)<0,"No phantom subsong duration");
  auto looping=out;looping.config.loop=true;auto loopSid=looping.sid();check(sidV5EmbeddedLengthMs(loopSid.data(),loopSid.size(),1)<0,"Infinite native SID has no finite duration");
  Session sess(std::move(out),44100);std::vector<float> l(44100),r(44100);
  for(size_t at=0;at<l.size();at+=128)check(sess.render(l.data()+at,r.data()+at,int(std::min<size_t>(128,l.size()-at))),"reSIDfp rendering");
  double energy=0,stereo=0;for(size_t i=0;i<l.size();++i){energy+=std::abs(l[i]);stereo+=std::abs(l[i]-r[i]);}
  check(sess.peakObserved.load()>0,"Observed CPU peak");check(energy>1.,"audible 6510 output");check(dual?stereo>1.:stereo==0.,"stereo routing");
  std::cout<<(dual?"Dual":"Single")<<" "<<(ntsc?"NTSC":"PAL")<<" RAM "<<sess.program.monitor.used<<" CPU peak "<<sess.program.monitor.cpuPeak(c)<<" energy "<<energy<<"\n";
 }
 // The offline backend receives note/instrument operands and LFO clocks
 // from the actual Pattern/Song compiler, not only from binary traces.
 {Config c;NativeMusicHints hints;std::vector<Frame> trace;
  compileSong(c,{&b,&b},{&s,&s},nullptr,&trace,true,nullptr,nullptr,nullptr,&hints);
  check(!trace.empty()&&!hints.notes.empty()&&!hints.instruments.empty()&&hints.clocks[0].ticks>1,"source musical operand and phase capture");}
 // Independent Pattern banks: slot 0 may contain different musical data
 // on each chip, and a copied Pattern must not share mutable cells.
 auto b2=b;Config dualCfg;dualCfg.dual=true;
 auto shared=compileSong(dualCfg,b,{&s,&s});
 auto cloned=compileSong(dualCfg,{&b,&b2},{&s,&s});
 check(shared.image==cloned.image,"legacy shared-bank migration");
 b2.at(0).cells(0,0)[0].value=72;
 check(b.at(0).view(0,0)[0].value==60,"independent Pattern copy");
 auto distinct=compileSong(dualCfg,{&b,&b2},{&s,&s});
 auto firstRegister=[&](unsigned reg){for(auto w:distinct.writesAt(0))if(w.reg==reg)return unsigned(w.value);return 0u;};
 check((firstRegister(0)|(firstRegister(1)<<8))==frequency(60,dualCfg),"SID 1 own Pattern frequency");
 check((firstRegister(32)|(firstRegister(33)<<8))==frequency(72,dualCfg),"SID 2 own Pattern frequency");
 b2.at(7)=b2.at(0);b2.at(7).cells(0,0)[0].value=55;
 check(b2.at(0).view(0,0)[0].value==72,"independent copied destination slot");
 std::cout<<"Independent SID Pattern banks passed\n";
 // Logical Song overlay: row six, not after the eight-step backing clip.
 TrackerPatternBank backing;for(int slot=0;slot<4;++slot)backing.patterns[slot]=TrackerPattern(false);
 for(int slot=0;slot<3;++slot){auto& pat=backing.at(slot);pat.length=8;for(int row=0;row<8;++row)pat.cells(row,0)={{1,double(40+slot*10+row)},{2,1},{2004,2}};}
 auto& chord=backing.at(3);chord.length=1;chord.cells(0,0)={{3040,1},{3041,72},{3042,1},{3045,76},{3046,1}};
 TrackerSong bg;bg.laneLengths={8,1,1};for(int op=0;op<3;++op){auto& e=bg.atStep(op,0);e.insert(1);e.values[1]=op;e.values[6]=8;}
 auto with=bg;auto& overlay=with.atStep(0,6);overlay.insert(1);overlay.values[1]=3;overlay.values[6]=1;
 Config cc;cc.bpm=120;auto baseline=compileSong(cc,backing,{&bg,&bg});auto arranged=compileSong(cc,backing,{&with,&bg});
 auto decode=[](const Program& prog){std::vector<std::array<unsigned,64>> result;std::array<unsigned,64> state{};for(size_t frame=0;frame<prog.monitor.frameCycles.size();++frame){for(auto w:prog.writesAt(frame))state[w.reg]=w.value;result.push_back(state);}return result;};
 auto normal=decode(baseline),layered=decode(arranged);const double grid=cc.frameRate()*15./cc.bpm;
 auto f=[](const auto& state,int op){return state[op*7]|(state[op*7+1]<<8);};
 const size_t start=size_t(std::ceil(6*grid)),end=size_t(std::ceil(7*grid));
 check(f(layered[start],0)==frequency(72,cc)&&f(layered[start],2)==frequency(76,cc),"overlay claims operators 1 and 3 at Song row six");
 check(f(layered[start],1)==f(normal[start],1),"unassigned operator 2 preserved");
 check(f(layered[end],0)==f(normal[end],0)&&f(layered[end],2)==f(normal[end],2),"underlying pattern resumes at advanced cursor");
 Config dc=cc;dc.dual=true;auto dualOverlay=decode(compileSong(dc,backing,{&with,&bg}));auto dualBase=decode(compileSong(dc,backing,{&bg,&bg}));
 for(size_t frame=start;frame<end;++frame)for(int reg=32;reg<57;++reg)check(dualOverlay[frame][reg]==dualBase[frame][reg],"other SID unchanged");
 chord.cells(0,0).push_back({3044,0});auto muted=decode(compileSong(cc,backing,{&with,&bg}));check((muted[start][11]&1)==0,"explicit gate off claims otherwise unassigned voice");
 // Full six-note chord, two independent hardware chips. Consecutive
 // identical full gates do not generate a low-high edge at the join.
 TrackerPatternBank chords;chords.patterns[0]=TrackerPattern(false);auto& cp=chords.at(0);cp.length=2;
 for(int row=0;row<2;++row)cp.cells(row,0)={{3040,1},{3041,60},{3042,1},{3043,64},{3044,1},{3045,67},{3046,1}};
 auto rightChords=chords;for(int row=0;row<2;++row)for(auto& cell:rightChords.at(0).cells(row,0))if(trackerPolyNote(cell.id))cell.value+=12;
 TrackerSong chordSong;chordSong.laneLengths={1,1,1};auto& cs=chordSong.atStep(0,0);cs.insert(1);cs.values[1]=0;cs.values[6]=2;
 auto six=compileSong(dc,{&chords,&rightChords},{&chordSong,&chordSong});auto decoded=decode(six);
 for(int chip=0;chip<2;++chip)for(int op=0;op<3;++op){const int reg=chip*32+op*7;const int note=std::array<int,3>{60,64,67}[op]+12*chip;
  check((decoded[0][reg]|(decoded[0][reg+1]<<8))==frequency(note,dc)&& (decoded[0][reg+4]&1),"six independent simultaneous notes");
  for(auto w:six.writesAt(size_t(std::ceil(grid))))check(w.reg!=reg+4||(w.value&1),"held chord does not retrigger");
 }
 Session chordSession(std::move(six),44100);std::vector<float> cl(44100),cr(44100);for(size_t at=0;at<cl.size();at+=128)check(chordSession.render(cl.data()+at,cr.data()+at,int(std::min<size_t>(128,cl.size()-at))),"chord rendering");
 double le=0,re=0;for(size_t i=0;i<cl.size();++i){le+=std::abs(cl[i]);re+=std::abs(cr[i]);}check(le>1&&re>1,"audible six-voice stereo output");
 std::cout<<"Selective polyphonic Song overlay passed\n";
 // Native Song automation is a separate, persistent layer above Pattern
 // values. Rows 1..4 act while the long held Pattern is still running.
 {
  const auto id=[](int patternId){return songCellOffset+patternId;};
  auto cell=[](TrackerSongStep& row,int key,double value){check(row.insert(key),"insert Song automation cell");row.values[key]=value;};
  TrackerPatternBank bank;bank.patterns[0]=TrackerPattern(false);auto& pat=bank.at(0);pat.length=8;
  pat.cells(0,0)={{1,60},{2,1},{2004,3},{2007,1024},{2011,5}};pat.cells(1,0)={{3,1}};
  pat.cells(2,0)={{2007,500}}; // Pattern write must not overwrite Song PWM
  pat.cells(0,1)={{3058,2}}; // Explicitly route this Table; dedicated F2 lane controls cutoff
  TrackerSong song;song.laneLengths={5,5,1};
  auto& startRow=song.atStep(0,0);cell(startRow,1,0);startRow.values[6]=8;
  cell(startRow,id(4),100);cell(startRow,3,0);cell(startRow,id(2007),1200);
  auto& endRow=song.atStep(0,4);cell(endRow,3,12);cell(endRow,id(2007),3200);
  auto& filt=song.atStep(1,0);cell(filt,10,2);cell(filt,11,1);cell(filt,id(4),100);cell(filt,id(1108),200);
  auto& filtEnd=song.atStep(1,4);cell(filtEnd,id(1108),1800);
  const auto readPW=[](const auto& r,unsigned base){return r[base+2]|((r[base+3]&15)<<8);};
  const auto cutoff=[](const auto& r,unsigned base){return (r[base+21]&7)|(r[base+22]<<3);};
  for(bool dual:{false,true})for(bool ntsc:{false,true}){
   Config cfg;cfg.dual=dual;cfg.ntsc=ntsc;cfg.bpm=120;
   auto program=compileSong(cfg,bank,{&song,&song});auto frames=decode(program);
   const auto at=[&](int row){return size_t(std::ceil(row*cfg.frameRate()*15./cfg.bpm-1.e-8));};
   for(unsigned base:{0u,32u}){if(base&&!dual)continue;
    auto freq=[&](size_t k){return frames[k][base]|(frames[k][base+1]<<8);};
    check(freq(0)==frequency(60,cfg)&&freq(at(4))==frequency(72,cfg),"Song transpose curve endpoints");
    check(freq(at(2))>freq(0)&&freq(at(2))<freq(at(4)),"Song transpose across empty rows");
    check(readPW(frames[0],base)==1200&&readPW(frames[at(4)],base)==3200&&readPW(frames[at(2)],base)>1200,"Song PWM priority over Pattern");
    check(cutoff(frames[0],base)==200&&cutoff(frames[at(4)],base)==1800&&cutoff(frames[at(2)],base)>200,"Song-only cutoff curve");
    for(size_t t=0;t<=at(4);++t)check((frames[t][base+4]&1)&&(frames[t][base+23]&7)==1,"Song automation keeps Gate and independent routing");
   }
   check(program.rowFrames[0][4]==double(at(4)),"automation cursor aligned to Song grid");
   // Run the exported 6510, not just the host-generated register trace.
   Session session(std::move(program),8000);bool reached=false;
   for(unsigned i=0;i<100000;++i){check(session.render(nullptr,nullptr,1),"Song automation 6510 render");if(session.currentFrame.load()>=at(4)){
    std::array<uint8_t,32> regs{};check(session.readRegisters(0,regs)&&readPW(regs,0)==3200&&cutoff(regs,0)==1800,"actual 6510 Song curve endpoint");reached=true;break;}}
   check(reached,"Song automation endpoint reached");
  }
  // Previous value and curve resolution/ratio retain the Pattern semantics.
  TrackerSong inherited;inherited.laneLengths={5,1,1};cell(inherited.atStep(0,0),id(2007),1000);
  auto& r=inherited.atStep(0,1);cell(r,id(3),1);cell(r,id(4),100);cell(r,id(8),8);cell(r,id(9),2);cell(r,id(2007),3000);
  cell(inherited.atStep(0,4),id(2007),2000);
  auto points=compileSongAutomation(inherited,0);check(points[1][0].from==1000&&points[1][0].to==2000&&points[1][0].targetStep==4&&points[1][0].resolution==8&&points[1][0].ratio==2,"Song inherited curve semantics");
  std::cout<<"Native Song automation, independent grid, curve markers, filter ownership and actual 6510 passed\n";
 }
 // A real hardware LFO destination must change the emitted writes, not just metadata.
 auto plain=compileSong(Config{},b,{&s,&second});
 p.cells(0,2)={{1123,4},{1124,0},{1133,12}};
 auto mod=compileSong(Config{},b,{&s,&second});check(mod.image!=plain.image,"LFO register writes");
 check(parameter(2003)==nullptr&&parameter(2007)->max==4095&&parameter(2008)->max==15,"native catalog");
 // 100 repetitions of the same 42-frame phrase: store the phrase once.
 std::vector<Frame> repeated;
 for(int i=0;i<100;++i){repeated.push_back({{0,12},{1,45}});for(int j=0;j<20;++j)repeated.push_back({});repeated.push_back({{0,34},{1,56}});for(int j=0;j<20;++j)repeated.push_back({});}
 auto packed=compile(Config{},repeated);size_t raw=0;for(const auto& frame:repeated)raw+=1+2*frame.size();
 check(packed.image.size()<raw/5,"repeated register blocks compress strongly");
 for(size_t i=0;i<repeated.size();++i){const auto writes=packed.writesAt(i);check(writes.size()==repeated[i].size(),"packed frame count");for(size_t j=0;j<writes.size();++j)check(writes[j].reg==repeated[i][j].reg&&writes[j].value==repeated[i][j].value,"ordered writes retained");}
 std::cout<<"Repeated phrase: "<<raw<<" uncompressed data bytes, "<<packed.image.size()<<" compressed program bytes\n";
 // Native optimizer: exact ordered host decode and actual 6510 state on
 // every tick, including affine wrap, constants, ADSR writes and sections.
 for(bool dual:{false,true})for(bool ntsc:{false,true}){
  Config cfg;cfg.dual=dual;cfg.ntsc=ntsc;
  std::vector<Frame> trace;
  for(unsigned i=0;i<320;++i){Frame f{{0,uint8_t(i*3)},{2,uint8_t(i*5)},{3,8}};if(dual)f.push_back({32,uint8_t(i*7)});trace.push_back(f);}
  for(unsigned i=0;i<200;++i){Frame f{{0,uint8_t(i*i)},{2,uint8_t(i*17+i/3)},{3,8},{5,0x0f},{4,0x41},{5,0x14},{6,0xc0}};if(dual)f.push_back({32,uint8_t(i*i+1)});trace.push_back(f);}
  const std::vector<Section> sections{{320,2},{520,1}};
  auto optimized=compile(cfg,trace,sections);auto oldCfg=cfg;oldCfg.optimize=false;auto legacy=compile(oldCfg,trace,sections);
  check(optimized.image.size()<legacy.image.size()/2,"native modulation and shared dictionary save RAM");
  const auto dictionaryProgram=compileVariant(cfg,trace,sections,-1,true,true,false,true);
  check(!dictionaryProgram.templateAddresses.empty(),"dictionary emitted by legacy backend");
  check(std::find(dictionaryProgram.recordSteps.begin(),dictionaryProgram.recordSteps.end(),100)!=dictionaryProgram.recordSteps.end(),"native affine loop emitted by legacy backend");
  std::array<uint8_t,64> expected{};Session session(std::move(optimized),8000);unsigned tick=0,last=unsigned(-1);
  for(unsigned i=0;i<200000&&tick<840;++i){check(session.render(nullptr,nullptr,1),"optimized 6510 render");auto now=session.currentFrame.load();if(now==last)continue;last=now;check(now==tick,"optimized tick continuity");
   const auto& original=trace[tick<640?tick%320:320+tick-640];const auto decoded=session.program.writesAt(tick);check(decoded.size()==original.size(),"optimized ordered count");
   for(size_t j=0;j<original.size();++j){check(decoded[j].reg==original[j].reg&&decoded[j].value==original[j].value,"optimized exact ordered write");expected[original[j].reg]=original[j].value;}
   for(unsigned chip=0;chip<(dual?2u:1u);++chip){std::array<uint8_t,32> regs{};check(session.readRegisters(chip,regs),"optimized SID readback");for(unsigned r=0;r<25;++r)check(regs[r]==expected[chip*32+r],"optimized real 6510 register value");}++tick;
  }check(tick==840,"all optimized ticks played");
 }
 // Independent register programs: simultaneous periods, mixed control
 // writes, second-order exact prediction, >255 tick blocks and loop resets.
 {
  std::vector<uint8_t> v;uint8_t x=19,d=7;uint32_t rng=1234;
  for(unsigned i=0;i<701;++i){rng=rng*1664525u+1013904223u;d=uint8_t(d+(rng>>28)%5-2);x=uint8_t(x+d);v.push_back(x);}
  auto encoded=packRegisterStream(v);check(encoded.size()<v.size()&&unpackRegisterStream(encoded)==v,"predictive register stream round trip");
  std::vector<uint8_t> affine,cyclic;for(unsigned i=0;i<6000;++i){affine.push_back(uint8_t(i*3));cyclic.push_back(uint8_t(i%37*5));}
  check(packRegisterStream(affine).size()==5&&unpackRegisterStream(packRegisterStream(affine))==affine,"16-bit affine duration");
  check(packRegisterStream(cyclic).size()<50&&unpackRegisterStream(packRegisterStream(cyclic))==cyclic,"16-bit cyclic duration");
  for(const auto* values:{&v,&affine,&cyclic}){auto native=packNativeStream(*values);check(native.size()<values->size()&&unpackNativeStream(native,values->size())==*values,"exact native occurrence stream round trip");}
  std::vector<Frame> longTrace;
  for(unsigned i=0;i<6000;++i){Frame f{{0,uint8_t(i%37*5)},{2,uint8_t(i%41*3)},{7,uint8_t(i%53*4)},{9,uint8_t(i%61*3)},{21,uint8_t(i%7)},{22,uint8_t(i%47*2)}};if(i%19==0)f.insert(f.end(),{{4,0x40},{5,0},{4,0x41},{6,0xc0}});longTrace.push_back(std::move(f));}
  Config c;auto opt=compile(c,longTrace);auto old=compileVariant(c,longTrace,{},-1,true,true,false,true);
  check(opt.independentStreams&&opt.image.size()<old.image.size()/4&&opt.fits(),"independent simultaneous modulation streams save RAM");
  std::cout<<"6000 ticks, previous "<<old.image.size()<<" bytes, independent streams "<<opt.image.size()<<" bytes\n";
  {Session session(std::move(opt),8000);unsigned tick=0,last=unsigned(-1);std::array<uint8_t,32> expected{};
   for(unsigned i=0;i<1100000&&tick<longTrace.size();++i){check(session.render(nullptr,nullptr,1),"long native stream render");auto now=session.currentFrame.load();if(now==last)continue;last=now;check(now==tick,"long stream no skipped tick");
    for(auto w:longTrace[tick])expected[w.reg]=w.value;std::array<uint8_t,32> regs{};check(session.readRegisters(0,regs),"long stream register readback");for(unsigned r=0;r<25;++r)check(regs[r]==expected[r],"long stream actual hardware value");++tick;
   }check(tick==longTrace.size(),"all 6000 long stream ticks played");}

  for(bool dual:{false,true})for(bool ntsc:{false,true}){
   Config cfg;cfg.dual=dual;cfg.ntsc=ntsc;std::vector<Frame> trace;
   for(unsigned i=0;i<701;++i){auto f=longTrace[i];f.push_back({14,v[i]});f.push_back({16,uint8_t(i*3)});if(i%13==0)f.push_back({15,uint8_t(i)});if(i%17==0)f.push_back({14,uint8_t(i*3)});if(dual)f.push_back({32,uint8_t(i%43*5)});trace.push_back(std::move(f));}
   trace[17].clear();trace[256].clear();
   const std::vector<Section> sections{{400,2},{701,1}};
   auto p=compileVariant(cfg,trace,sections,1,false,false,false,false,true,65534);
   check(p.independentStreams&&p.fits()&&p.loopFrame==800,"independent stream loop position");
   Session session(std::move(p),8000);std::array<uint8_t,64> expected{};unsigned tick=0,last=unsigned(-1);
   for(unsigned i=0;i<350000&&tick<1300;++i){check(session.render(nullptr,nullptr,1),"independent stream real render");auto now=session.currentFrame.load();if(now==last)continue;last=now;
    const auto timeline=tick<1101?tick:800+(tick-1101)%301;check(now==timeline,"independent 16-bit tick and loop reset");const auto& reference=trace[timeline<800?timeline%400:400+timeline-800];
    const auto decoded=session.program.writesAt(timeline);check(decoded.size()==reference.size(),"independent ordered write count");
    for(size_t j=0;j<reference.size();++j){check(decoded[j].reg==reference[j].reg&&decoded[j].value==reference[j].value,"independent exact ordered values");expected[reference[j].reg]=reference[j].value;}
    for(unsigned chip=0;chip<(dual?2u:1u);++chip){std::array<uint8_t,32> regs{};check(session.readRegisters(chip,regs),"independent register readback");for(unsigned r=0;r<25;++r)check(regs[r]==expected[chip*32+r],"independent actual 6510 value");}++tick;
   }check(tick==1300,"independent repeat and loop played");
  }
  std::cout<<"Independent register programs: predictor, >255 ticks, ordered writes, repeated sections, PAL/NTSC and Single/Dual SID passed\n";
 }
 // An image extending into BASIC ROM must restore the memory configuration
 // on each play call, while keeping I/O visible. Disable compression here
 // to force a large image and exercise the boundary in the actual emulator.
 {
  Config cfg;cfg.optimize=false;std::vector<Frame> trace;uint32_t rng=12345;
  for(unsigned i=0;i<2350;++i){Frame f;for(unsigned r:{0u,1u,2u,3u,7u,8u,9u,10u,14u}){rng=rng*1664525u+1013904223u;f.push_back({uint8_t(r),uint8_t(rng>>24)});}trace.push_back(f);}
  auto program=compile(cfg,trace);check(program.monitor.used>basicBoundary-loadAddress&&program.fits()&&program.monitor.total==51199,"extended BASIC RAM capacity");
  Session sess(std::move(program),8000);unsigned tick=0,last=unsigned(-1);for(unsigned i=0;i<500000&&tick<trace.size();++i){check(sess.render(nullptr,nullptr,1),"banked 6510 render");auto now=sess.currentFrame.load();if(now==last)continue;last=now;check(now==tick,"banked tick continuity");std::array<uint8_t,32> regs{};check(sess.readRegisters(0,regs),"banked SID readback");for(auto w:trace[tick])check(regs[w.reg]==w.value,"banked real register data");++tick;}check(tick==trace.size(),"banked image played through BASIC RAM");
 }
 std::cout<<"Native affine modulation, dictionary, ordered writes, repeated sections and extended BASIC RAM passed\n";
 // A real repeated block plays across the 8-bit counter rollover.
 Config echo;std::vector<Frame> pulse(80);const auto freq=frequency(60,echo);
 pulse[0]={{0,uint8_t(freq)},{1,uint8_t(freq>>8)},{2,0},{3,8},{5,0},{6,0xf0},{24,15},{4,0x41}};
 std::vector<Frame> longPulse=pulse;longPulse.resize(340);
 Session repeatSession(compile(echo,longPulse),44100);std::array<float,256> rl{},rr{};
 for(int i=0;i<1200;++i)check(repeatSession.render(rl.data(),rr.data(),256),"repeated driver rendering");
 check(repeatSession.currentFrame.load()>255&&repeatSession.currentFrame.load()<340,"frame counter across reused block and carry");
 // Execute the actual 6510 section commands, not just the host timeline.
 // A repeats 256 times, then B twice, then C; B and C loop forever.
 for(bool dual:{false,true})for(bool ntsc:{false,true}){
  Config cfg;cfg.dual=dual;cfg.ntsc=ntsc;
  std::vector<Frame> data;
  for(uint8_t v:{11,12,21,22,31,32}){Frame frame{{0,v}};if(dual)frame.push_back({32,uint8_t(v+60)});data.push_back(frame);}
  const std::vector<Section> sections{{2,256},{4,2},{6,1}};
  auto prog=compile(cfg,data,sections,1);
  check(prog.arranged&&prog.config.loop&&prog.loopFrame==512&&prog.monitor.frameCycles.size()==518,"section timeline");
  auto once=compile(cfg,data,{{2,1},{4,1},{6,1}},1);
  check(prog.image.size()==once.image.size()+8,"256 plays cost one four-byte descriptor");
  auto sid=prog.sid();check(sid[14]==0&&sid[15]==1,"arrangement single subsong");
  Session sess(std::move(prog),8000);unsigned tick=0,last=unsigned(-1);
  for(unsigned i=0;i<140000&&tick<540;++i){
   check(sess.render(nullptr,nullptr,1),"section driver render");const auto at=sess.currentFrame.load();if(at==last)continue;last=at;
   const unsigned expectedAt=tick<518?tick:512+(tick-518)%6;check(at==expectedAt,"section position / loop");
   const uint8_t expected=at<512?uint8_t(11+at%2):at<516?uint8_t(21+(at-512)%2):uint8_t(31+(at-516)%2);
   std::array<uint8_t,32> regs{};check(sess.readRegisters(0,regs)&&regs[0]==expected,"6510 register order across section repeat / jump");
   if(dual)check(sess.readRegisters(1,regs)&&regs[0]==expected+60,"dual SID section synchronization");
   ++tick;
  }
  check(tick==540&&!sess.finished.load(),"infinite section loop keeps playing");
  Session finite(compile(cfg,data,{{2,3},{4,2},{6,1}},-1),8000);for(int i=0;i<100;++i)check(finite.render(nullptr,nullptr,64),"finite arrangement render");
  check(finite.finished.load()&&finite.currentFrame.load()==11,"finite arrangement ends");
 }
 TrackerSongBank chain;chain.at(0)=s;chain.at(2)=s;chain.at(1)=s;chain.at(4)=s;chain.at(5)=s;
 chain.at(0).songEnd=2;chain.at(2).songEnd=1;chain.at(1).songEnd=4;chain.at(4).songEnd=5;chain.at(5).songEnd=4;
 auto plan=planArrangement(chain,0);check(plan.songs==std::vector<int>({0,2,1,4,5})&&plan.loopSection==3,"nonsequential chain");
 auto chainProgram=compileArrangement(Config{}, {&b,&b}, {&chain,&chain},0);
 check(chainProgram.fits()&&chainProgram.arranged&&chainProgram.config.loop,"compile reachable Songs");
 std::cout<<"Native Song chain, repeat 256, loop target, single/dual SID PAL/NTSC and stop passed\n";
 // Compare identical exported PSIDs through real reSIDfp and the Player Original engine.
 // One fixed coefficient per chip; no per-note or per-wave normalization.
 for(bool model8580:{false,true}){
  double sumDb=0.,maxDb=0.;unsigned count=0;
  for(int wave:{0x10,0x20,0x40,0x80})for(int note:{48,60,72}){
   Config conf;conf.model8580=model8580;auto frames=pulse;const auto f=frequency(note,conf);
   frames[0][0].value=uint8_t(f);frames[0][1].value=uint8_t(f>>8);frames[0].back().value=uint8_t(wave|1);
   auto program=compile(conf,frames);Session calibrated(program,44100,false);SidNativeSession ref(program.sid(),44100);original(ref);
   std::vector<float> l(44100),r(44100);check(calibrated.renderMonitor(l.data(),nullptr,44100),"calibrated monitor render");check(ref.render(r.data(),nullptr,44100,1.f),"Player Original render");
   double native=0,reference=0;for(size_t i=22050;i<l.size();++i){native+=l[i]*l[i];reference+=r[i]*r[i];}
   const auto db=10.*std::log10(native/reference);sumDb+=db;maxDb=std::max(maxDb,std::abs(db));++count;
  }
  check(std::abs(sumDb/count)<.2&&maxDb<.6,"C64 monitor vs Player Original RMS");
  std::cout<<(model8580?"8580":"6581")<<" Original RMS mean difference "<<sumDb/count<<" dB, worst "<<maxDb<<" dB\n";
 }
 // Verify mixed-model Dual SID monitor uses precisely the Player Original matrix,
 // without changing the raw per-chip output or the compiled register image.
 Config mixCfg;mixCfg.dual=true;mixCfg.model8580=false;mixCfg.second8580=true;
 auto mixFrames=pulse;const auto f2=frequency(72,mixCfg);auto secondFrame=pulse[0];secondFrame[0].value=uint8_t(f2);secondFrame[1].value=uint8_t(f2>>8);
 for(auto w:secondFrame){w.reg+=32;mixFrames[0].push_back(w);}
 const auto leftOnly=monitorStereo(1.f,0.f,true),rightOnly=monitorStereo(0.f,1.f,true);
 check(leftOnly[0]==sidChipMixGain(2,0,false)&&leftOnly[1]==sidChipMixGain(2,0,true),"Dual left calibration matrix");
 check(rightOnly[0]==sidChipMixGain(2,1,false)&&rightOnly[1]==sidChipMixGain(2,1,true),"Dual right calibration matrix");
 auto mixProg=compile(mixCfg,mixFrames);Session mon(mixProg,44100);SidNativeSession dualRef(mixProg.sid(),44100);original(dualRef);
 std::vector<float> ml(44100),mr(44100),pl(44100),pr(44100);
 check(mon.renderMonitor(ml.data(),mr.data(),44100),"monitor Dual");check(dualRef.render(pl.data(),pr.data(),44100,1.f),"Player Original Dual");
 auto rmsDb=[](const auto& a,const auto& b){double x=0,y=0;for(size_t i=22050;i<a.size();++i){x+=a[i]*a[i];y+=b[i]*b[i];}return 10.*std::log10(x/y);};
 const auto leftDb=rmsDb(ml,pl),rightDb=rmsDb(mr,pr);
 check(std::abs(leftDb)<.6&&std::abs(rightDb)<.6,"mixed-model Dual Original RMS");
 std::cout<<"Dual Original RMS differences L "<<leftDb<<" R "<<rightDb<<" dB\n";
 // Native ADSR is stored and edited as four 4-bit values, not the Synth seconds/level.
 for(int id=2008;id<=2011;++id){const auto* d=parameter(id);check(d&&d->min==0&&d->max==15&&d->step==1,"native ADSR integer range");check(clampValue(*d,7.6)==8&&clampValue(*d,99)==15,"native ADSR quantization");}
 TrackerPatternBank envBank=initialBank();auto& ep=envBank.at(0);ep.length=1;ep.cells(0,0)=defaultNativeStep();
 TrackerSong envSong;envSong.laneLengths={1,1,1};auto& ee=envSong.atStep(0,0);ee.insert(1);ee.values[1]=0;ee.values[6]=1;
 auto setEnv=[&](int a,int d,int sus,int rel){for(auto& cell:ep.cells(0,0)){if(cell.id==2008)cell.value=a;if(cell.id==2009)cell.value=d;if(cell.id==2010)cell.value=sus;if(cell.id==2011)cell.value=rel;}};
 setEnv(0,0,15,12);auto longRelease=compileSong(cc,envBank,{&envSong,&envSong});auto er=decode(longRelease);
 check(er[0][5]==0&&er[0][6]==0xfc,"native normal ADSR registers");check(longRelease.previewReleaseSeconds>3.,"audition retains long hardware release");
 setEnv(0,0,15,0);auto shortRelease=compileSong(cc,envBank,{&envSong,&envSong});check(shortRelease.previewReleaseSeconds<.1,"short release tail");
 Session longAudition(longRelease,44100,false,true),shortAudition(shortRelease,44100,false,true);std::vector<float> longAudio(44100),shortAudio(44100);
 check(longAudition.renderMonitor(longAudio.data(),nullptr,44100)&&shortAudition.renderMonitor(shortAudio.data(),nullptr,44100),"native ADSR audition render");
 double longEnergy=0.,shortEnergy=0.;for(size_t k=22050;k<longAudio.size();++k){longEnergy+=std::abs(longAudio[k]);shortEnergy+=std::abs(shortAudio[k]);}
 check(longEnergy>1.&&shortEnergy==0.,"audible release difference after 500 ms");
 setEnv(10,9,7,5);auto varied=decode(compileSong(cc,envBank,{&envSong,&envSong}));check(varied[0][5]==0xa9&&varied[0][6]==0x75,"all native ADSR edits reach hardware registers");
 // Test Attack, Decay and Sustain with a longer gate so their physical
 // timing is observable (a fast 1/16 note cannot complete a 1s attack).
 ee.values[2]=.25;
 auto audioFor=[&](int a,int d,int sus){setEnv(a,d,sus,0);Session preview(compileSong(cc,envBank,{&envSong,&envSong}),44100,false,true);std::vector<float> audio(22050);check(preview.renderMonitor(audio.data(),nullptr,int(audio.size())),"ADSR amplitude render");return audio;};
 auto fastAttack=audioFor(0,0,15),slowAttack=audioFor(12,0,15),lowSustain=audioFor(0,0,3),slowDecay=audioFor(0,12,3);
 auto energy=[](const auto& audio,size_t begin,size_t end){double sum=0;for(size_t i=begin;i<end;++i)sum+=double(audio[i])*audio[i];return sum;};
 check(energy(fastAttack,3000,6000)>2*energy(slowAttack,3000,6000),"Attack changes actual waveform amplitude");
 check(energy(fastAttack,8000,14000)>2*energy(lowSustain,8000,14000),"Sustain changes actual waveform amplitude");
 check(energy(slowDecay,8000,14000)>2*energy(lowSustain,8000,14000),"Decay changes actual waveform amplitude");
 std::cout<<"Native ADSR quantization, registers and audible release passed\n";
 // Gate-off must not freeze any native modulation, including a short lane
 // with a shared LFO owner different from the default, and the final tail.
 TrackerPatternBank tailBank=initialBank();auto& tp=tailBank.at(0);tp.length=1;
 tp.cells(0,0)={{1,60},{2,.5},{2004,4},{2007,2048},{2008,0},{2009,0},{2010,15},{2011,10},
  {2014,5},{2015,.15},{2016,1},{2017,.5},{2018,0},{2019,0},{2020,1},{2021,1}};
 tp.cells(0,1)={{1108,1024},{1117,200},{1118,0},{1119,0},{1120,1},{1121,1},{1114,1},{1115,1},{1116,1}};
 tp.cells(0,2)={{1123,4},{1124,0},{1132,.25},{1133,2},{1136,.4},{1146,3},{1156,1},{1159,.1},{1169,2},{1178,.1},{1182,.1}};
 TrackerSong tailSong;tailSong.laneLengths={4,1,1};auto& te=tailSong.atStep(2,0);te.insert(1);te.values[1]=0;te.values[6]=1;
 auto& tr=tailSong.atStep(0,0);tr.insert(10);tr.values[10]=3;tr.insert(11);tr.values[11]=4;
 for(bool dual:{false,true})for(bool ntsc:{false,true}){
  Config cfg=cc;cfg.dual=dual;cfg.ntsc=ntsc;
  std::vector<Frame> body;auto meta=compileSong(cfg,{&tailBank,&tailBank},{&tailSong,&tailSong},nullptr,&body,false);
  auto prog=compileSong(cfg,tailBank,{&tailSong,&tailSong});auto regs=decode(prog);
  check(regs.size()>body.size()+10,"terminal release compiled into SID");
  const unsigned laneEnd=unsigned(std::ceil(cfg.frameRate()*15./cfg.bpm));
  for(unsigned chip=0;chip<(dual?2u:1u);++chip){const unsigned o=chip*32+14,base=chip*32;
   for(auto interval:{std::pair<unsigned,unsigned>{laneEnd+1,unsigned(body.size())-1}, {unsigned(body.size()),unsigned(body.size())+10}}){
    const auto& a=regs[interval.first];bool pw=false,pitch=false,cutoff=false;
    for(unsigned i=interval.first;i<interval.second;++i){const auto& r=regs[i];
     check(!(r[o+4]&1)&&(r[o+4]&0xf0),"release has waveform but no Gate");
     check((r[base+23]&7)==4,"release keeps explicit routing");
     pw|=r[o+2]!=a[o+2]||r[o+3]!=a[o+3];pitch|=r[o]!=a[o]||r[o+1]!=a[o+1];cutoff|=r[base+21]!=a[base+21]||r[base+22]!=a[base+22];
    }check(pw&&pitch&&cutoff,"PWM, pitch and cutoff continue after lane and Song end");
   }
  }
  TrackerSongBank sb;sb.at(0)=tailSong;sb.at(0).songRepeat=2;
  auto repeatedTail=compileArrangement(cfg,{&tailBank,&tailBank},{&sb,&sb},0);
  check(repeatedTail.monitor.frameCycles.size()==prog.monitor.frameCycles.size()+body.size(),"terminal tail once after final repeat");
  sb.at(0).songEnd=0;auto looping=compileArrangement(cfg,{&tailBank,&tailBank},{&sb,&sb},0);
  check(looping.config.loop&&looping.monitor.frameCycles.size()==2*body.size(),"no terminal tail inside loop");
  Session sess(std::move(prog),8000);std::array<uint8_t,32> a{},z{};
  for(unsigned i=0;i<20000&&sess.currentFrame.load()!=body.size()+1;++i)check(sess.render(nullptr,nullptr,1),"modulated tail 6510 render");
  check(sess.currentFrame.load()==body.size()+1&&sess.readRegisters(0,a),"actual 6510 tail position");
  for(unsigned i=0;i<20000&&sess.currentFrame.load()!=body.size()+7;++i)check(sess.render(nullptr,nullptr,1),"continued 6510 tail render");
  check(sess.currentFrame.load()==body.size()+7&&sess.readRegisters(0,z),"actual 6510 later tail position");
  check(!(z[18]&1)&&(a[16]!=z[16]||a[17]!=z[17]),"actual SID PWM continues in Release");
 }
 std::cout<<"Native modulated Release after lane and Song end, repeat and loop timing passed\n";
 // Native trigger modes: exact register ordering, pre-roll and waveform gate.
 TrackerPatternBank hr;hr.patterns[0]=TrackerPattern(false);auto& hp=hr.at(0);hp.length=3;
 hp.cells(0,0)={{1,60},{2,1},{2004,2},{2008,1},{2009,4},{2010,12},{2011,3},{3050,2},{3051,2}};
 hp.cells(1,0)={{1,64},{2,1}};hp.cells(2,0)={{6,1}};
 TrackerSong hs;hs.laneLengths={1,1,1};auto& he=hs.atStep(0,0);he.insert(1);he.values[1]=0;he.values[6]=3;
 auto hardProgram=compileSong(cc,hr,{&hs,&hs});auto hard=decode(hardProgram);
 check(hard[0][5]==15&&!(hard[0][4]&1),"hard restart pre-roll ADSR and gate");
 check(hard[2][5]==0x14&&hard[2][6]==0xc3&&(hard[2][4]&1),"hard restart restores ADSR");
 const size_t secondStart=2+size_t(std::ceil(grid));
 check(!(hard[secondStart-2][4]&1)&&hard[secondStart-2][5]==15,"hard restart anticipates second note");
 check(hard[secondStart][5]==0x14&&(hard[secondStart][4]&1),"second note restored");
 // An HR preparation belongs to the transition, never to the beat count.
 for(bool dual:{false,true})for(bool ntsc:{false,true}){
  Config cfg=cc;cfg.dual=dual;cfg.ntsc=ntsc;
  TrackerSongBank chain;chain.at(0)=hs;chain.at(0).songRepeat=3;chain.at(0).songEnd=1;chain.at(1)=hs;chain.at(1).songEnd=0;
  std::vector<Frame> block,prep;unsigned musical=0;
  compileSong(cfg,{&hr,&hr},{&hs,&hs},nullptr,&block,false,&musical,&prep);
  auto program=compileArrangement(cfg,{&hr,&hr},{&chain,&chain},0);
  check(prep.size()==2&&program.loopFrame==prep.size()&&program.monitor.frameCycles.size()==prep.size()+4*(musical-prep.size()),"Hard Restart preparation does not extend repeats or jumps");
  auto rr=decode(program);const unsigned duration=musical-unsigned(prep.size());
  for(unsigned t=2;t<rr.size();t+=duration){check(rr[t][4]&1,"Hard Restart on exact Song beat");if(t>2)check(!(rr[t-1][4]&1),"Hard Restart prepared in preceding section");if(dual)check((rr[t][36]&1)&&!(rr[t-1][36]&1),"Dual SID boundary preparation");}
 }
 for(auto& cell:hp.cells(0,0))if(cell.id==3050)cell.value=4;
 auto wg=decode(compileSong(cc,hr,{&hs,&hs}));
 check(wg[0][4]==1&&wg[0][5]==0&&wg[0][6]==0xc0,"waveform gate precharge");
 check((wg[2][4]&0xf1)==0x41&&(wg[secondStart][4]&1),"waveform articulation");
 check(parameter(3050)&&parameter(1117)&&parameter(2014)&&!parameter(3015),"native controls without Hold");
 // The seek path discards samples rather than skipping hardware state.
 Session continuous(hardProgram,44100),seeked(hardProgram,44100);std::array<float,256> aa{},bb{};
 check(continuous.render(nullptr,nullptr,8192)&&seeked.render(nullptr,nullptr,4096)&&seeked.render(nullptr,nullptr,4096),"seek discard");
 check(continuous.render(aa.data(),nullptr,256)&&seeked.render(bb.data(),nullptr,256)&&continuous.samplePosition.load()==seeked.samplePosition.load()&&continuous.currentFrame.load()==seeked.currentFrame.load(),"seek preserves time and frame state");
 seeked.paused.store(true);check(seeked.renderMonitor(bb.data(),nullptr,256)&&seeked.samplePosition.load()==8448&&std::all_of(bb.begin(),bb.end(),[](float v){return v==0;}),"pause freezes cursor");
 std::cout<<"Hard Restart, Waveform Gate and exact temporal seek passed\n";
 // Explicit F2 permission is authoritative; dry or finished Tables do not
 // remain routed by the mask alone. Dual masks are independent.
 auto filterBank=backing;filterBank.at(1).cells(0,1)={{1114,1},{1115,1},{1116,1},{1108,55}};
 filterBank.at(2).cells(0,1)={{1108,1700}};
 auto filterSong=bg;auto& routing=filterSong.atStep(0,0);routing.insert(10);routing.values[10]=3;routing.insert(11);routing.values[11]=4;
 auto filtered=decode(compileSong(dc,filterBank,{&filterSong,&bg}));
 check((filtered.front()[23]&7)==4,"Song Operator 3 permission routes active filter");
 for(const auto& regs:filtered){check(!(regs[23]&3),"Song Operator 3 permission is exclusive");if(regs[23]&4)check((regs[21]|(regs[22]<<3))==1700,"explicit Song filter owner wins");if(regs[18]&1)check((regs[23]&7)==4,"active filtered Operator 3 remains routed");}
 check((filtered.front()[55]&7)==6,"other chip independent auto routing (only the two filtered Tables)");
 auto offSong=filterSong;offSong.atStep(0,0).values[11]=0;auto offFilter=decode(compileSong(cc,filterBank,{&offSong,&offSong}));check((offFilter.front()[23]&7)==0,"Song filter Off is authoritative");
 // The mask grants permission, not forced routing. A Table with no
 // filter is dry, even when it follows a filtered instrument.
 auto independentFilter=filterSong;independentFilter.atStep(0,0).values[10]=2;
 auto withoutFilter=filterBank;withoutFilter.at(2).cells(0,1).clear();
 auto independentRegs=decode(compileSong(cc,withoutFilter,{&independentFilter,&independentFilter}));
 check((independentRegs.front()[23]&7)==0,"authorized dry Table bypasses filter");
 // A Pattern-only controller can still drive an explicitly enabled Table
 // on another lane; the controller's oscillator need not enter the filter.
 withoutFilter.at(2).cells(0,1)={{3058,2}};
 auto& filterController=independentFilter.atStep(1,0);filterController.insert(songCellOffset+1108);filterController.values[songCellOffset+1108]=55;
 auto controlled=decode(compileSong(cc,withoutFilter,{&independentFilter,&independentFilter}));
 check((controlled.front()[23]&7)==4&&(controlled.front()[21]|controlled.front()[22]<<3)==55,"automation-only controller drives enabled voice");
 independentFilter.atStep(0,0).values[11]=1;
 auto movedRegs=decode(compileSong(cc,withoutFilter,{&independentFilter,&independentFilter}));
 check((movedRegs.front()[23]&7)==0,"moving permission does not filter a dry Table");
 // A hard-restart parameter alone activates HR, unless a Trigger Mode was
 // explicitly stored. The packed 6510 stream must preserve the temporary AD,
 // Gate edge, musical AD, and final SR order (not just final register bytes).
 auto implicit=hr;auto& cells=implicit.at(0).cells(0,0);cells.erase(std::remove_if(cells.begin(),cells.end(),[](auto cell){return cell.id==3050;}),cells.end());
 auto autoHR=compileSong(cc,implicit,{&hs,&hs});check(autoHR.patternFrames[0][0]==2,"HR settings opt into native HR");
 std::vector<std::pair<unsigned,unsigned>> ordered;
 for(auto w:autoHR.writesAt(2))if(w.reg>=4&&w.reg<=6)ordered.emplace_back(w.reg,w.value);
 check(ordered==std::vector<std::pair<unsigned,unsigned>>({{5,0x11},{4,0x41},{5,0x14},{6,0xc3}}),"transient equal AD and musical restore order retained by 6510 packer");
 cells.push_back({3050,0});auto noHR=compileSong(cc,implicit,{&hs,&hs});check(noHR.patternFrames[0][0]==0,"explicit Normal disables HR");
 // Real reSIDfp digital envelope: vary the previous release rate and
 // counter phase, with the same write order as the compiled 6510 driver.
 // Three PAL/NTSC frames allow the worst release-counter wrap to finish.
 unsigned cases=0;for(int cycles:{19656,17095})for(int rel:{0,1,3,7,10,15})for(int phase=0;phase<32768;phase+=997){
  reSIDfp::EnvelopeGenerator env;env.reset();auto clock=[&](int n){while(n-->0)env.clock();};clock(40000);
  env.writeATTACK_DECAY(0x0f);env.writeSUSTAIN_RELEASE(uint8_t(0xf0|rel));env.writeCONTROL_REG(1);clock(5000+phase);
  env.writeATTACK_DECAY(0x0f);clock(26);env.writeSUSTAIN_RELEASE(0);clock(26);env.writeCONTROL_REG(0);clock(cycles*3-52);
  check(env.output()==0,"three-frame HR discharges envelope");env.writeATTACK_DECAY(0);clock(26);env.writeCONTROL_REG(1);clock(26);env.writeATTACK_DECAY(4);clock(26);env.writeSUSTAIN_RELEASE(uint8_t(0xf0|rel));
  unsigned delay=0;while(env.output()<200&&delay<40000){env.clock();++delay;}check(delay<3000,"fast attack avoids ADSR comparator wrap");++cases;
 }
 std::cout<<"Explicit filter routing, implicit HR, ordered attack and "<<cases<<" reSIDfp envelope phases passed\n";

 // C64 Fragment voice selection: source chip's Op3 goes to target Op2;
 // Op1/Op3 and the other SID retain their own Pattern data.
 NativeFragmentBank fragments;NativeFragmentVoice voice;voice.sourceOperator=2;voice.sourceClock=cc.clock();voice.frames.resize(18);
 for(size_t tick=0;tick<voice.frames.size();++tick){auto& a=voice.frames[tick];const unsigned pitch=frequency(tick<9?55:57,cc);a[14]=uint8_t(pitch);a[15]=uint8_t(pitch>>8);a[16]=0x23;a[17]=0x08;a[18]=uint8_t(tick<15?0x45:0x44);a[19]=0x12;a[20]=0xa3;a[21]=3;a[22]=77;a[23]=0x94;a[24]=0x1f;}
 fragments.emplace(2,voice);TrackerSong fs=bg;fs.filterOwner=2;auto& slot=fs.atStep(1,0);check(slot.insert(24)&&!slot.contains(1),"Fragment replaces Pattern group");slot.values[24]=2;
 auto fragmentProgram=compileSong(dc,{&backing,&backing},{&fs,&bg},&fragments);auto fragmentDecoded=decode(fragmentProgram);auto baselineDual=decode(compileSong(dc,backing,{&bg,&bg}));
 check(f(fragmentDecoded[0],1)==frequency(55,cc)&&f(fragmentDecoded[9],1)==frequency(57,cc),"source Op3 maps to target Op2 pitch");
 check(fragmentDecoded[0][9]==0x23&&fragmentDecoded[0][10]==8&&fragmentDecoded[0][11]==0x45&&fragmentDecoded[0][12]==0x12&&fragmentDecoded[0][13]==0xa3,"Fragment PWM, waveform, ring, ADSR");
 check((fragmentDecoded[0][23]&2)!=0&&fragmentDecoded[0][22]==77,"Fragment filter owner and destination routing");
 check(!(fragmentDecoded[16][11]&1),"Fragment gate release");
 for(size_t frame=0;frame<18;++frame){for(unsigned reg:{0u,1u,2u,3u,4u,5u,6u,14u,15u,16u,17u,18u,19u,20u})check(fragmentDecoded[frame][reg]==baselineDual[frame][reg],"other operators preserved");for(unsigned reg=32;reg<57;++reg)check(fragmentDecoded[frame][reg]==baselineDual[frame][reg],"other SID preserved");}
 check(arranged.rowFrames[0][6]==std::ceil(6*grid-1e-8),"overlay seek coordinate");
 check(hardProgram.patternFrames[0][1]==secondStart,"Pattern seek coordinate includes hard restart preroll");
 TrackerSong seq=fs;seq.laneLengths[1]=2;auto& later=seq.atStep(1,1);later.insert(1);later.values[1]=1;later.values[6]=1;
 auto sequential=compileSong(cc,std::array<const TrackerPatternBank*,2>{&backing,&backing},{&seq,&bg},&fragments);
 check(sequential.rowFrames[1][1]==18,"next Pattern starts after fragment length");
 Session fragmentSession(fragmentProgram,44100);std::vector<float> fragmentAudio(22050);check(fragmentSession.render(fragmentAudio.data(),nullptr,int(fragmentAudio.size())),"real 6510 fragment playback");double fragmentEnergy=0.;for(auto x:fragmentAudio)fragmentEnergy+=std::abs(x);check(fragmentEnergy>1.,"audible fragment");
 // Compare audible render with silent seek across threads and deliberately
 // different ambient dither phases. Test both chips and mixed Dual SID.
 double diff=0.;
 for(bool dual:{false,true})for(bool model8580:{false,true}){
  auto seekConfig=cc;seekConfig.dual=dual;seekConfig.model8580=model8580;seekConfig.second8580=!model8580;
  auto seekProgram=compileSong(seekConfig,hr,{&hs,&hs});
  using Dither=reSIDfp::FilterModelConfig;
  const int originalPhase=Dither::biscotExchangeDitherPhase(37);
  Session played(seekProgram,44100);
  check(Dither::biscotExchangeDitherPhase(911)==37,"construction preserves ambient dither");
  Session skipped(seekProgram,44100);
  check(Dither::biscotExchangeDitherPhase(37)==911,"second construction preserves ambient dither");
  std::vector<float> discard(8192);std::array<float,256> ar{},br{};
  check(played.render(discard.data(),nullptr,8192),"continuous seek reference");
  bool workerOk=false;
  std::thread worker([&]{Dither::biscotExchangeDitherPhase(123);workerOk=skipped.render(nullptr,nullptr,4097)&&skipped.render(nullptr,nullptr,4095)&&Dither::biscotExchangeDitherPhase(0)==123;});worker.join();
  check(workerOk,"silent seek advance across worker thread");
  check(played.render(aa.data(),ar.data(),256)&&skipped.render(bb.data(),br.data(),256),"seek output");
  check(played.samplePosition.load()==8448&&skipped.samplePosition.load()==8448&&played.currentFrame.load()==skipped.currentFrame.load(),"seek position after thread migration");
  double caseDiff=0.;for(size_t i=0;i<aa.size();++i)caseDiff=std::max({caseDiff,double(std::abs(aa[i]-bb[i])),double(std::abs(ar[i]-br[i]))});
  std::cout<<"Silent seek "<<(dual?"Dual ":"Single ")<<(model8580?"8580":"6581")<<" max sample difference "<<caseDiff<<"\n";
  check(caseDiff<.0002,"silent seek sample continuity");diff=std::max(diff,caseDiff);
  check(Dither::biscotExchangeDitherPhase(originalPhase)==37,"render preserves ambient dither");
 }
 std::cout<<"Fragment mapping, filter ownership, gate, timeline and real playback passed; seek max sample difference "<<diff<<"\n";
 std::cout<<"Native C64 compiler and actual 6510/reSIDfp playback passed\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
