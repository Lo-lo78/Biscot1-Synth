// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "SidChipCapacity.h"
// Requires the INTERNAL headers and static library of libsidplayfp 2.16.1.
// One Biscot DSP device for every SID address in the original C64 program.
#include "SidRegisterSynth.h"
#include "BiscotOpl2.h"
#include <c64/Banks/Bank.h>
#include <optional>
#include "SidTrace.h"
#include "SidMultiTraceSession.h"
#include "SidDigiSampler.h"
#include <sidplayfp/sidplayfp.h>
#include <sidplayfp/SidTune.h>
#include <sidplayfp/SidTuneInfo.h>
#include <sidplayfp/sidbuilder.h>
#include <sidemu.h>
#include <array>
#include <memory>
#include <stdexcept>
#include "AdlibTimeline.h"
#include <vector>
#include <string>
#include <utility>
namespace biscot {
class NativeSidDevice final : public libsidplayfp::sidemu {
 SidRegisterSynth chip;
 std::unique_ptr<BiscotOpl2> opl;
 std::unique_ptr<std::array<std::array<float,2>,8192>> oplFrames;
 std::unique_ptr<std::array<OplVoiceTaps,8192>> oplVoiceFrames;
 SidDigiCapture* capture=nullptr;
 std::array<SidDigiCapture*,3> thcmCapture{};
 SidTraceRecorder* traceRecorder=nullptr;
 bool silentScan=false;
 std::uint64_t scanCycles=0;
 std::array<short,8192> pcm{};
 std::array<std::array<float,sidAudioFrameChannels>,8192> frames{};
 std::array<bool,8192> mainOnlyFrames{};
public:
 explicit NativeSidDevice(sidbuilder* b):sidemu(b){m_buffer=pcm.data();}
 void reset(std::uint8_t v) override {m_accessClk=0;m_bufferpos=0;chip.reset(v);if(opl)opl->reset();}
 void clock() override {
  if(!eventScheduler)return;
  const auto now=eventScheduler->getTime(libsidplayfp::EVENT_CLOCK_PHI1);
  if(now<m_accessClk){m_accessClk=now;return;}
  const auto elapsed=now-m_accessClk;m_accessClk=now;
  if(capture)capture->advance(static_cast<std::uint64_t>(now));
  for(auto* c:thcmCapture)if(c)c->advance(static_cast<std::uint64_t>(now));
  if(opl)opl->advanceTimers(double(elapsed)/chip.systemClock());
  if(silentScan&&opl){chip.clockFrame(static_cast<unsigned>(elapsed),[&](const SidAudioFrame&){opl->sample();});scanCycles+=static_cast<std::uint64_t>(elapsed);return;}
  if(silentScan){if(traceRecorder)traceRecorder->clockSilent(chip,static_cast<unsigned>(elapsed));else chip.clockSilent(static_cast<unsigned>(elapsed));scanCycles+=static_cast<std::uint64_t>(elapsed);return;}
  auto emit=[&](const SidAudioFrame& x){if(m_bufferpos<int(pcm.size())){if(opl)(*oplFrames)[m_bufferpos]=opl->sample(&(*oplVoiceFrames)[m_bufferpos]);mainOnlyFrames[m_bufferpos]=chip.mainOnlyRouting();for(unsigned c=0;c<sidAudioFrameChannels;++c)frames[m_bufferpos][c]=float(x[c]);pcm[m_bufferpos++]=static_cast<short>(std::lround(std::clamp((x[0]+x[1])*.5,-1.,1.)*32767.));}};
  if(traceRecorder)traceRecorder->clock(chip,static_cast<unsigned>(elapsed),emit);else chip.clockFrame(static_cast<unsigned>(elapsed),emit);
 }
 void enableOpl(){opl=std::make_unique<BiscotOpl2>();oplFrames=std::make_unique<std::array<std::array<float,2>,8192>>();oplVoiceFrames=std::make_unique<std::array<OplVoiceTaps,8192>>();}
 bool hasOpl()const{return bool(opl);}
 const BiscotOpl2* oplDevice()const{return opl.get();}
 void setOplControls(const OplControls& c){if(opl)opl->setControls(c);}
 std::array<float,2> oplFrame(unsigned i)const{return (*oplFrames)[i];}
 const OplVoiceTaps& oplVoiceFrame(unsigned i)const{return (*oplVoiceFrames)[i];}
 std::shared_ptr<const BiscotOpl2> saveOpl()const{return opl?std::make_shared<const BiscotOpl2>(*opl):nullptr;}
 void restoreOpl(const std::shared_ptr<const BiscotOpl2>& state){if(opl&&state){const auto controls=opl->getControls();*opl=*state;opl->setControls(controls);}}
 void oplPoke(uint_least16_t a,uint8_t v){if(!opl)return;clock();switch(a&0x70){case 0x40:opl->select(v);break;case 0x50:opl->data(v);break;default:break;}}
 uint8_t oplPeek(uint_least16_t a){if(!opl)return 0xff;clock();return (a&0x70)==0x60?opl->readStatus():0xff;}
 std::uint8_t read(uint_least8_t a) override {clock();return chip.read(a);}
 void write(uint_least8_t a,std::uint8_t v) override {clock();if(capture&&(a&31)==24)capture->write(static_cast<std::uint64_t>(m_accessClk),v);if((a&31)<21&&(a&31)%7==4){if(auto* c=thcmCapture[(a&31)/7]){const int sample=chip.thcmDacWrite(a,v);if(sample>=0)c->write(static_cast<std::uint64_t>(m_accessClk),unsigned(sample));}}if(traceRecorder)traceRecorder->write(chip,a&31,v);chip.write(a,v);}
 struct SeekState {SidRegisterSynth::NativeSeekState chip;libsidplayfp::event_clock_t access=0;std::array<uint8_t,32> last{};};
 SeekState saveSeekState()const noexcept {SeekState s;s.chip=chip.nativeSeekState();s.access=m_accessClk;getStatus(s.last.data());return s;}
 void restoreSeekState(const SeekState& s)noexcept {m_accessClk=s.access;m_bufferpos=0;silentScan=false;scanCycles=0;restoreSeekRegisters(s.last.data());chip.restoreNativeSeekState(s.chip);}
 void beginSilentScan(){silentScan=true;scanCycles=0;}
 std::uint64_t endSilentScan(){silentScan=false;return scanCycles;}
 void setDigiCapture(SidDigiCapture* c){capture=c;}
 void setThcmCapture(unsigned voice,SidDigiCapture* c){if(voice<3)thcmCapture[voice]=c;}
 void setTraceRecorder(SidTraceRecorder* t){traceRecorder=t;}
 void sampling(float c,float r,SidConfig::sampling_method_t,bool) override {chip.prepare(c,r);if(opl)opl->prepare(r);m_status=true;}
 void model(SidConfig::sid_model_t m,bool) override {chip.setModel(m==SidConfig::MOS6581);}
 void voiceGain(unsigned i,double level,bool mute,double pan,double ratio,unsigned wave,double pw){chip.setVoice(i,level,mute,pan,ratio,wave,pw);}
 void setNoise(double character,double pitch){chip.setNoise(character,pitch);}
 void setNoise(double character,double p1,double p2,double p3){chip.setNoise(character,p1,p2,p3);}
 void setNoiseFixed(unsigned i,bool fixed){chip.setNoiseFixed(i,fixed);}
 void setFragmentFixedHz(unsigned i,double hz){chip.setFragmentFixedHz(i,hz);}
 void setNoiseKeyRatio(unsigned i,double ratio){chip.setNoiseKeyRatio(i,ratio);}
 void setFragmentEnvelope(const SidFragmentEnvelopeBank& cfg){chip.setFragmentEnvelope(cfg);}
 void restartFragmentEnvelope(){chip.restartFragmentEnvelope();}
 void setWaveVolumes(unsigned i,const SidWaveVolumeGains& g){chip.setWaveVolumes(i,g);}
 void setNoiseSynthesis(unsigned i,SidNoiseSynthesis s,bool legacy=false){chip.setNoiseSynthesis(i,s,legacy);}
 void setVoiceShape(unsigned i,double d,double p,unsigned m,SidWaveReplacementMap w){chip.setVoiceShape(i,d,p,m,w);}
 void setCutoffDepth(double d){chip.setCutoffDepth(d);}
 void setEventPan(unsigned i,float a,float c,float e,float ec){chip.setEventPan(i,a,c,e,ec);}
 void setFilter(double c,double r,unsigned m,unsigned route,unsigned model,bool bypass){chip.setFilter(c,r,m,route,model,bypass);}
 void setFilterEngine(unsigned e){chip.setFilterEngine(e);}
 void setFilterIO(double input,double output){chip.setFilterIO(input,output);}
 void setFilterGains(double lp,double bp,double hp){chip.setFilterGains(lp,bp,hp);}
 void setDelaySends(double a,double b,double c,double d=0.){chip.setDelaySends(a,b,c,d);}
 void setDigiBoost(bool on){chip.setDigiBoost(on);}
 bool setOutputRouting(SidBusRouting routes){return chip.setOutputRouting(routes);}
 const std::array<float,sidAudioFrameChannels>& frame(unsigned i)const{return frames[i];}
 bool frameMainOnly(unsigned i)const noexcept{return mainOnlyFrames[i];}
 double systemClock()const{return chip.systemClock();}
 void setPlaybackRate(double r,double tempo=1.){chip.setPlaybackRate(r,tempo);if(opl)opl->setRate(r,tempo);}
};
class NativeSidBuilder final : public sidbuilder {
public:
 NativeSidDevice* device=nullptr;
 std::array<NativeSidDevice*,sidMaxChips> devices{};
 NativeSidBuilder():sidbuilder("Biscot1 native SID"){}
 ~NativeSidBuilder()override{remove();}
 unsigned availDevices()const override{return sidMaxChips;}
 unsigned create(unsigned count)override{
  if(count<1||count>sidMaxChips||device)return 0;
  for(unsigned i=0;i<count;++i){auto p=std::make_unique<NativeSidDevice>(this);sidobjs.insert(p.get());p.release();}
  // sidbuilder::lock visits this set in order, exactly as player.sidCreate does.
  unsigned i=0;for(auto* p:sidobjs)devices[i++]=static_cast<NativeSidDevice*>(p);device=devices[0];return count;
 }
 const char* credits()const override{return "Biscot1 Synth native DSP; libsidplayfp C64 execution";}
 void filter(bool)override{} // We use the original register routing; no builder override.
};
class SidNativeSession {
 struct ExpansionBank final:libsidplayfp::Bank {NativeSidDevice* device=nullptr;void poke(uint_least16_t a,uint8_t v)override{device->oplPoke(a,v);}uint8_t peek(uint_least16_t a)override{return device->oplPeek(a);}} expansion;
 std::vector<std::uint8_t> bytes;
 SidTune tune;
 NativeSidBuilder builder;
 sidplayfp player; // destroyed before builder/tune
 std::vector<std::array<float,sidAudioFrameChannels>> pending=std::vector<std::array<float,sidAudioFrameChannels>>(8192);
 std::vector<OplVoiceTaps> pendingOpl;
 unsigned readPos=0,writePos=0;
 double rate=44100, speed=1., pendingSpeed=1.;
 float oplDelaySend=0;
 unsigned selected=1,total=1,chips=1,controlChip=0;
 SidV5Positions authorPositions{};std::array<unsigned,sidMaxChips> positionOverrides{};
 std::array<float,sidMaxChips> chipGains=[] {std::array<float,sidMaxChips> a{};a.fill(1.f);return a;}();
 NativeSidDevice* activeDevice()const noexcept{return builder.devices[controlChip];}
 bool hasRendered=false;
 SidTraceSet traceSource;
 SidMixTraceSequence mixSource;
 std::unique_ptr<MultiSidTraceSession> captured;
 bool capturedNeedsReset=false;
 std::unique_ptr<AdlibStream> adlib;
public:
 SidNativeSession(std::vector<std::uint8_t> data,double sr,unsigned song=0):bytes(std::move(data)),tune(static_cast<const char*>(nullptr)),rate(sr){
  if(isAdlibTimeline(bytes)){if(song>1||sr<8000||sr>192000)throw std::runtime_error("Invalid AdLib session");adlib=std::make_unique<AdlibStream>(bytes,sr);return;}
  tune.read(bytes.data(),static_cast<uint_least32_t>(bytes.size()));
  if(!tune.getStatus())throw std::runtime_error(tune.statusString());
  if(rate<8000||rate>192000)throw std::runtime_error("Unsupported host sample rate");
  const int count=tune.getInfo()->sidChips();if(count<1||count>int(sidMaxChips))throw std::runtime_error("Unsupported SID count");chips=unsigned(count);
  if(sidIsV5Header(bytes.data(),bytes.size()))authorPositions=sidV5Positions(chips,headerFlags());
  else if(sidIsWebSidHeader(bytes.data(),bytes.size()))authorPositions=sidWebSidPositions(bytes.data(),bytes.size(),chips);
  total=tune.getInfo()->songs();if(song>total)throw std::runtime_error("Invalid subsong");selected=tune.selectSong(song);
  if(builder.create(chips)!=chips)throw std::runtime_error("Cannot create Biscot1 SID");
  if(headerVersion()==5&&(headerFlags()&0x0800)){builder.device->enableOpl();pendingOpl.resize(8192);expansion.device=builder.device;player.setExpansionBank(&expansion);}
  auto cfg=player.config();cfg.sidEmulation=&builder;cfg.frequency=static_cast<unsigned>(std::lround(rate));cfg.playback=SidConfig::MONO;
  cfg.defaultC64Model=SidConfig::PAL;cfg.forceC64Model=false;cfg.defaultSidModel=SidConfig::MOS6581;cfg.forceSidModel=false;cfg.powerOnDelay=0x1000;
  if(!player.config(cfg)||!player.load(&tune))throw std::runtime_error(player.error());
  if(player.installedSIDs()!=chips)throw std::runtime_error("Unexpected SID count");
 }
 // A captured playlist item needs no SID executable or C64 scheduling.
 SidNativeSession(SidTraceSet traces,double sr,unsigned=1):tune(static_cast<const char*>(nullptr)),rate(sr),traceSource(std::move(traces)){
  if(rate<8000||rate>192000)throw std::runtime_error("Unsupported host sample rate");
  captured=std::make_unique<MultiSidTraceSession>(traceSource,rate,1);chips=captured->chipCount();capturedNeedsReset=true;
 }
 SidNativeSession(const SidMixTraceSequence& sequence,double sr,unsigned=1):tune(static_cast<const char*>(nullptr)),rate(sr),mixSource(sequence){
  if(rate<8000||rate>192000)throw std::runtime_error("Unsupported host sample rate");captured=std::make_unique<MultiSidTraceSession>(sequence,rate,1);chips=captured->chipCount();capturedNeedsReset=true;
 }
 double seekMixBoundary(double target)noexcept{if(!isMix())return 0.;capturedNeedsReset=false;return captured->seekMixBoundary(target);}
 const SidMixTraceSequence& sourceMix()const noexcept{return mixSource;}
 bool isMix()const noexcept{return captured&&captured->isMix();}
 bool isAdlib()const noexcept{return bool(adlib);}
 double adlibDuration()const noexcept{return adlib?adlib->duration():0.;}
 bool hasOpl()const noexcept{return adlib||(!captured&&builder.device&&builder.device->hasOpl());}
 const BiscotOpl2* oplDevice()const noexcept{return adlib?&adlib->engine:hasOpl()?builder.device->oplDevice():nullptr;}
 void setOplControls(const OplControls& c){if(adlib)adlib->engine.setControls(c);else if(hasOpl())builder.device->setOplControls(c);}
 void setOplDelaySend(float send){oplDelaySend=std::clamp(send,0.f,1.f);}
 bool isCaptured()const noexcept{return bool(captured);}
 MultiSidTraceSession* capturedSession()noexcept{return captured.get();}
 void restoreCapturedPoint(const MultiSidTraceSession::ScrubPoint& point)noexcept{if(captured){captured->restoreScrubPoint(point);capturedNeedsReset=false;}}
 const SidTraceSet& sourceTraces()const noexcept{return traceSource;}
 void resetCapturedIfNeeded()noexcept{if(capturedNeedsReset){captured->resetTrace();capturedNeedsReset=false;}}
 std::string md5(){if(captured||adlib)return {};char hash[SidTune::MD5_LENGTH+1]{};const auto* h=tune.createMD5New(hash);return h?std::string(h):std::string();}
 void setPlaybackRate(double r,double tempo=1.){speed=std::clamp(r,.0625,4.);if(adlib){adlib->engine.setRate(speed,tempo);return;}if(captured){captured->setPlaybackRate(speed,tempo);return;}for(unsigned c=0;c<chips;++c)builder.devices[c]->setPlaybackRate(speed,tempo);}
 // Legacy accelerated audio sampling remains for Digi capture and diagnostics.
 void setScanRate(double r){speed=std::clamp(r,1.,64.);if(adlib){adlib->engine.setRate(speed);return;}if(captured){captured->setPlaybackRate(speed);return;}for(unsigned c=0;c<chips;++c)builder.devices[c]->setPlaybackRate(speed);}
 // Discard any final queued scan samples, accounting for the cycles already
 // executed. No accelerated sample can leak into normal playback.
 double discardPendingAudio() noexcept {if(captured)return capturedNeedsReset?0.:captured->discardPendingAudio();const double advanced=(writePos-readPos)*pendingSpeed;readPos=writePos=0;return advanced;}
 // Execute the real C64 event scheduler at full CPU speed, without audio.
 // player.play() takes an event budget, not an audio-frame count. Measure the
 // actual elapsed SID clock cycles, including intervals with no register writes.
 bool scanSilent(double sourceFrames,double& advanced) noexcept {
  advanced=0.;if(sourceFrames<=0)return true;
  if(adlib)return render(nullptr,nullptr,int(std::clamp(std::floor(sourceFrames/speed),1.,256.)),1.f,{},&advanced);
  if(captured){resetCapturedIfNeeded();return captured->render(nullptr,nullptr,int(std::clamp(std::floor(sourceFrames),1.,256.)),1.f,{},&advanced);}
  if(readPos!=writePos)return false; // caller must account for pending frames first
  const auto clock=builder.device->systemClock();
  const auto budget=unsigned(std::clamp(std::floor(sourceFrames*clock/rate),1.,20000.));
  hasRendered=true;for(unsigned c=0;c<chips;++c)builder.devices[c]->beginSilentScan();
  const int result=player.play(budget);
  const auto cycles=builder.device->endSilentScan();for(unsigned c=1;c<chips;++c)builder.devices[c]->endSilentScan();
  advanced=double(cycles)*rate/clock;return result>=0;
 }
 // Capture only at a silent-scan boundary; no PCM buffers are retained.
 struct SeekState {std::vector<uint8_t> machine;std::vector<NativeSidDevice::SeekState> devices;unsigned song=0,chips=0;double rate=0.;bool rendered=false;std::shared_ptr<const BiscotOpl2> opl;size_t adlibCursor=0;double adlibUs=0;};
 bool saveSeekState(SeekState& state) {
  if(adlib){state.machine={'O','P','L'};state.song=1;state.chips=0;state.rate=rate;state.rendered=hasRendered;state.opl=std::make_shared<const BiscotOpl2>(adlib->engine);state.adlibCursor=adlib->cursor;state.adlibUs=adlib->us;return true;}
  if(captured||readPos!=writePos||!player.saveSeekState(state.machine))return false;
  state.song=selected;state.chips=chips;state.rate=rate;state.rendered=hasRendered;state.devices.resize(chips);state.opl=builder.device->saveOpl();
  for(unsigned c=0;c<chips;++c)state.devices[c]=builder.devices[c]->saveSeekState();return true;
 }
 bool restoreSeekState(const SeekState& state) {
  if(adlib){if(state.chips||state.rate!=rate||!state.opl)return false;const auto c=adlib->engine.getControls();adlib->engine=*state.opl;adlib->engine.setControls(c);adlib->cursor=state.adlibCursor;adlib->us=state.adlibUs;hasRendered=state.rendered;speed=1.;return true;}
  if(captured||state.song!=selected||state.chips!=chips||state.rate!=rate||state.machine.empty()||state.devices.size()!=chips)return false;
  if(!player.restoreSeekState(state.machine)){hasRendered=true;return false;}
  for(unsigned c=0;c<chips;++c)builder.devices[c]->restoreSeekState(state.devices[c]);
  builder.device->restoreOpl(state.opl);
  readPos=writePos=0;hasRendered=state.rendered;speed=pendingSpeed=1.;setPlaybackRate(1.,state.devices[0].chip.tempo);return true;
 }
 const std::vector<std::uint8_t>& sourceBytes()const noexcept{return bytes;}
 const SidTuneInfo& info()const{if(captured||adlib)throw std::logic_error("Source has no executable SID header");return *tune.getInfo();}
 unsigned headerVersion()const noexcept{return bytes.size()>=6?(unsigned(bytes[4])<<8)|bytes[5]:0;}
 unsigned headerFlags()const noexcept{return headerVersion()>=2&&bytes.size()>=120?(unsigned(bytes[118])<<8)|bytes[119]:0;}
 double systemClock()const{return adlib?1000000.:captured?captured->systemClock():builder.device->systemClock();}
 void setDigiCapture(SidDigiCapture* c,unsigned index=0){if(!adlib&&!captured&&index<chips)builder.devices[index]->setDigiCapture(c);}
 void setThcmCapture(unsigned index,unsigned voice,SidDigiCapture* c){if(!adlib&&!captured&&index<chips)builder.devices[index]->setThcmCapture(voice,c);}
 void setChipTraceRecorder(unsigned index,SidTraceRecorder* t){if(captured){captured->setChipTraceRecorder(index,t);return;}if(t&&hasOpl())throw std::runtime_error("FM-YAM register capture is not supported");if(!adlib&&index<chips){if(t)t->setAuthorPosition(authorPositions[index]);builder.devices[index]->setTraceRecorder(t);}}
 void setTraceRecorder(SidTraceRecorder* t){if(t&&chips!=1)throw std::runtime_error("Multi-SID register capture is not supported yet");setChipTraceRecorder(0,t);}
 unsigned song()const{return selected;} unsigned songs()const{return total;}
 unsigned chipCount()const noexcept{return adlib?0:chips;}
 void selectChip(unsigned c)noexcept{controlChip=std::min(c,chips-1);if(captured)captured->selectChip(controlChip);}
 void setChipGain(float gain)noexcept{if(captured)captured->setChipGain(gain);else if(!adlib)chipGains[controlChip]=std::clamp(gain,0.f,2.f);}
 void setChipStereoPosition(unsigned choice)noexcept{if(captured)captured->setChipStereoPosition(choice);else positionOverrides[controlChip]=choice;}
 void setVoice(unsigned i,double gain,bool mute,double pan=0.,double ratio=1.,unsigned wave=0,double pw=0.){if(captured)captured->setVoice(i,gain,mute,pan,ratio,wave,pw);else if(!adlib)activeDevice()->voiceGain(i,gain,mute,pan,ratio,wave,pw);}
 void setNoise(double character,double pitch){if(captured)captured->setNoise(character,pitch);else if(!adlib)activeDevice()->setNoise(character,pitch);}
 void setNoise(double character,double p1,double p2,double p3){if(captured)captured->setNoise(character,p1,p2,p3);else if(!adlib)activeDevice()->setNoise(character,p1,p2,p3);}
 void setNoiseFixed(unsigned i,bool fixed){if(captured)captured->setNoiseFixed(i,fixed);else if(!adlib)activeDevice()->setNoiseFixed(i,fixed);}
 void setFragmentFixedHz(unsigned i,double hz){if(captured)captured->setFragmentFixedHz(i,hz);else if(!adlib)activeDevice()->setFragmentFixedHz(i,hz);}
 void setNoiseKeyRatio(unsigned i,double ratio){if(captured)captured->setNoiseKeyRatio(i,ratio);else if(!adlib)activeDevice()->setNoiseKeyRatio(i,ratio);}
 void setFragmentEnvelope(const SidFragmentEnvelopeBank& cfg){if(captured)captured->setFragmentEnvelope(cfg);else if(!adlib)activeDevice()->setFragmentEnvelope(cfg);}
 void restartFragmentEnvelope(){if(captured)captured->restartFragmentEnvelope();else if(!adlib)activeDevice()->restartFragmentEnvelope();}
 void setWaveVolumes(unsigned i,const SidWaveVolumeGains& g){if(captured)captured->setWaveVolumes(i,g);else if(!adlib)activeDevice()->setWaveVolumes(i,g);}
 void setNoiseSynthesis(unsigned i,SidNoiseSynthesis s,bool legacy=false){if(captured)captured->setNoiseSynthesis(i,s,legacy);else if(!adlib)activeDevice()->setNoiseSynthesis(i,s,legacy);}
 void setVoiceShape(unsigned i,double d,double p,unsigned m,SidWaveReplacementMap w){if(captured)captured->setVoiceShape(i,d,p,m,w);else if(!adlib)activeDevice()->setVoiceShape(i,d,p,m,w);}
 void setCutoffDepth(double d){if(captured)captured->setCutoffDepth(d);else if(!adlib)activeDevice()->setCutoffDepth(d);}
 void setEventPan(unsigned i,float a,float c,float e,float ec){if(captured)captured->setEventPan(i,a,c,e,ec);else if(!adlib)activeDevice()->setEventPan(i,a,c,e,ec);}
 void setFilter(double c,double r,unsigned m,unsigned route,unsigned model,bool bypass){if(captured)captured->setFilter(c,r,m,route,model,bypass);else if(!adlib)activeDevice()->setFilter(c,r,m,route,model,bypass);}
 void setFilterEngine(unsigned e){if(captured)captured->setFilterEngine(e);else if(!adlib)activeDevice()->setFilterEngine(e);}
 void setFilterIO(double input,double output){if(captured)captured->setFilterIO(input,output);else if(!adlib)activeDevice()->setFilterIO(input,output);}
 void setFilterGains(double lp,double bp,double hp){if(captured)captured->setFilterGains(lp,bp,hp);else if(!adlib)activeDevice()->setFilterGains(lp,bp,hp);}
 void setDelaySends(double a,double b,double c,double d=0.){if(captured)captured->setDelaySends(a,b,c,d);else if(!adlib)activeDevice()->setDelaySends(a,b,c,d);}
 void setDigiBoost(bool on){if(captured)captured->setDigiBoost(on);else if(!adlib)activeDevice()->setDigiBoost(on);}
 bool setOutputRouting(SidBusRouting routes,bool preservePending=false){if(adlib)return false;if(captured)return captured->setOutputRouting(routes,preservePending);if(!activeDevice()->setOutputRouting(routes))return false;if(!preservePending)readPos=writePos=0;return true;}
 // A live rate change must account for already generated frames at the old rate.
 std::uint64_t framesUntil(double sourceFrames)const noexcept {
  if(captured)return captured->framesUntil(sourceFrames);if(sourceFrames<=0)return 0;
  const auto queued=writePos-readPos;
  const double queuedSource=queued*pendingSpeed;
  if(sourceFrames<=queuedSource)return std::uint64_t(std::llround(sourceFrames/pendingSpeed));
  return queued+std::uint64_t(std::llround((sourceFrames-queuedSource)/speed));
 }
 bool restart() noexcept {if(adlib){adlib->restart();hasRendered=false;return true;}if(captured){capturedNeedsReset=true;return true;}readPos=writePos=0;if(!hasRendered)return true;try{const bool ok=player.reset();if(ok)hasRendered=false;return ok;}catch(...){return false;}}
 // The C64 drives the chip, not MIDI. Never call player.mix(): obtain ONLY the
 // samples produced by NativeSidDevice. Small bursts bound the audio queue.
 bool render(float* l,float* r,int n,float gain,const std::array<float*,12>& stems={},double* advanced=nullptr,const std::array<float*,2>& send={},const std::array<float*,sidFxTapChannels>& taps={}) noexcept {
  if(adlib){if(advanced)*advanced=n*speed;hasRendered|=n>0;for(int i=0;i<n;++i){OplVoiceTaps voiceTaps{};auto f=adlib->render(speed,&voiceTaps);if(l)l[i]=f[0]*gain;if(r)r[i]=f[1]*gain;for(auto p:stems)if(p)p[i]=0;for(unsigned c=0;c<2;++c)if(send[c])send[c][i]=f[c]*gain*oplDelaySend;for(unsigned c=0;c<taps.size();++c)if(taps[c])taps[c][i]=c<sidRegisterFxTapChannels?0.f:voiceTaps[c-sidRegisterFxTapChannels]*gain;}return true;}
  if(captured){resetCapturedIfNeeded();return captured->render(l,r,n,gain,stems,advanced,send,taps);}
  if(advanced)*advanced=0.;
  if(n>0)hasRendered=true;
  for(int i=0;i<n;++i){
   if(readPos==writePos){readPos=writePos=0;int count=0;
    for(int tries=0;tries<8&&count==0;++tries){
     unsigned cycles=static_cast<unsigned>(std::ceil(std::min(32,n-i)*builder.device->systemClock()*speed/rate));
     count=player.play(std::max(1u,cycles));if(count<0)return false;
    }
    if(count<=0||count>int(pending.size()))return false;
    short* buffers[sidMaxChips]{};player.buffers(buffers);if(!buffers[0])return false;
    if(chips==1&&authorPositions[0]==SidChipPosition::legacy&&positionOverrides[0]==0){for(int k=0;k<count;++k){pending[k]=builder.device->frame(k);if(chipGains[0]!=1.f)for(auto& sample:pending[k])sample*=chipGains[0];}}
    else {
     std::array<SidStereoMatrix,sidMaxChips> matrix{};
     const auto authorGain=sidAuthorMixGain(chips,authorPositions);
     for(unsigned c=0;c<chips;++c)matrix[c]=sidScaleStereoMatrix(sidStereoMatrix(chips,c,sidPositionOverride(positionOverrides[c],authorPositions[c]),authorGain),chipGains[c]);
     for(int k=0;k<count;++k){auto& out=pending[k];out.fill(0.f);
      for(unsigned c=0;c<chips;++c){const auto& frame=builder.devices[c]->frame(k);
       sidMixNativeFrame(out,frame,matrix[c],builder.devices[c]->frameMainOnly(k));}
     }
    }
    if(hasOpl())for(int k=0;k<count;++k){const auto fm=builder.device->oplFrame(k);pendingOpl[k]=builder.device->oplVoiceFrame(k);for(unsigned c=0;c<2;++c){pending[k][c]+=fm[c];pending[k][14+c]+=fm[c]*oplDelaySend;}}
    writePos=static_cast<unsigned>(count);pendingSpeed=speed;
   }
   const auto k=readPos++;const auto& frame=pending[k];if(advanced)*advanced+=pendingSpeed;if(l)l[i]=frame[0]*gain;if(r)r[i]=frame[1]*gain;for(unsigned c=0;c<stems.size();++c)if(stems[c])stems[c][i]=frame[c+2]*gain;for(unsigned c=0;c<2;++c)if(send[c])send[c][i]=frame[14+c]*gain;for(unsigned c=0;c<taps.size();++c)if(taps[c])taps[c][i]=(c<sidRegisterFxTapChannels?frame[sidFxTapFirst+c]:hasOpl()?pendingOpl[k][c-sidRegisterFxTapChannels]:0.f)*gain;
  }
  return true;
 }
};
}
