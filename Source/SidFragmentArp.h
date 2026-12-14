#pragma once
#include "SidQuantizedArp.h"
#include "SidMidiNoteState.h"
#include "ParameterCatalog.h"
namespace biscot {
// Single instrument arpeggiator. The captured register timeline never restarts
// at an arp edge. SID Seq is a separate recorder and is intentionally not exposed.
inline constexpr int fragmentArpBase=18200,fragmentArpFields=5;
inline constexpr bool fragmentArpControl(int id)noexcept{return id>=fragmentArpBase&&id<fragmentArpBase+fragmentArpFields;}
inline constexpr std::array<ParameterDef,fragmentArpFields> fragmentArpDefs{{
 {fragmentArpBase,"Fragment Arp Mode",0,5,1,0,"Off|Up|Down|Pendulum|Held Order|Random"},
 {fragmentArpBase+1,"Fragment Arp Rate",.125f,128,.125f,16,""},
 {fragmentArpBase+2,"Fragment Arp Octave Up",0,4,1,0,""},
 {fragmentArpBase+3,"Fragment Arp Octave Down",-4,0,1,0,""},
 {fragmentArpBase+4,"Fragment Arp Glide Depth",0,1,.001f,0,""}
}};
struct SidFragmentArpConfig {
 std::array<float,fragmentArpFields> values{0,16,0,0,0};
 bool operator==(const SidFragmentArpConfig&) const noexcept=default;
};
struct SidFragmentArp {
 SidQuantizedArp clock;
 SidHeldStack keys;
 std::array<int,SidQuantizedArp::capacity> pool{};
 int count=0,mode=0,elapsed=0;
 std::uint32_t seed=0x638d9237u;
 double pitch=60.;
 void reset()noexcept{clock.reset();keys.clear();count=mode=elapsed=0;pitch=60.;}
 void resetClock()noexcept{clock.reset();count=elapsed=0;}
 void build(const SidFragmentArpConfig& cfg)noexcept{
  count=0;const int low=std::clamp(int(cfg.values[3]),-4,0),high=std::clamp(int(cfg.values[2]),0,4);
  for(int j=0;j<keys.count;++j)for(int o=low;o<=high;++o){const int n=keys.notes[size_t(j)]+12*o;if(n>=0&&n<=127&&count<int(pool.size()))pool[size_t(count++)]=n;}
  if(mode!=4)std::sort(pool.begin(),pool.begin()+count);
 }
 // Called at the next output sample, after the previous chunk has elapsed.
 int begin(const SidFragmentArpConfig& cfg,double bpm,double sr,int available,double fallback)noexcept{
  const int next=std::clamp(int(cfg.values[0]),0,5);
  if(next!=mode){resetClock();mode=next;}
  if(!mode){pitch=fallback;return available;}
  // Pool is only rebuilt at a potential clock edge, or when starting.
  const double inc=std::max(.125,double(cfg.values[1]))*std::max(1.,bpm)/(240.*std::max(1.,sr));
  if(!clock.started||clock.phase+inc*elapsed>=1.-1.e-10)build(cfg);
  if(!clock.started||elapsed>0){const auto ev=clock.process(pool,count,mode+1,cfg.values[1],bpm,sr/std::max(1,elapsed),seed);if(ev.note>=0&&(ev.first||cfg.values[4]<=0))pitch=ev.note;elapsed=0;}
  if(clock.selected<0){pitch=fallback;return available;}
  const int toEdge=std::max(1,int(std::ceil((1.-1.e-10-clock.phase)/inc)));
  return std::min(available,std::min(toEdge,cfg.values[4]>0&&std::abs(pitch-clock.selected)>1.e-5?16:available));
 }
 void advance(const SidFragmentArpConfig& cfg,double sr,int n)noexcept{
  if(!mode)return;elapsed+=n;
  if(clock.selected>=0&&cfg.values[4]>0){const double a=std::clamp(1./(sr*(.002+cfg.values[4]*.3)),.0001,1.);pitch+=(clock.selected-pitch)*(1.-std::pow(1.-a,n));}
 }
};
}
