// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "TrackerC64Session.h"
#include <chrono>
#include <stop_token>
namespace biscot::c64tracker {
// Musical cursor is independent of audio cursor. A pending scrub retains its
// logical row even before compilation/Play origin are available.
struct SongSeekPosition {
 int row=0; // -1: absolute elapsed seconds, otherwise F3 row + seconds
 double seconds=0.,delta=0.;
 bool operator==(const SongSeekPosition&)const=default;
};
inline std::optional<uint64_t> songRowSample(const Program& p,int row,int previewRow,double rate,uint64_t origin){
 if(row<0)return std::nullopt;
 if(p.orderFrames.empty())return row==0?std::optional<uint64_t>{0}:std::nullopt;
 if(size_t(row)>=p.orderFrames.size()||p.orderFrames[size_t(row)]<0.)return std::nullopt;
 if(row==0||row==previewRow)return 0;
 return uint64_t(std::floor(p.orderFrames[size_t(row)]*rate/p.config.frameRate()))+origin;
}
inline uint64_t songSeekSample(const Program& p,SongSeekPosition pos,int previewRow,double rate,uint64_t origin){
 const uint64_t duration=uint64_t(std::ceil(p.monitor.frameCycles.size()*rate/p.config.frameRate()))+origin;
 double base=0.;
 if(pos.row>=0)base=double(songRowSample(p,pos.row,previewRow,rate,origin).value_or(0));
 else base=pos.seconds*rate;
 const uint64_t loopSample=uint64_t(p.loopFrame*rate/p.config.frameRate())+origin;
 if(pos.row<0&&p.arranged&&p.config.loop&&duration>loopSample&&base>=double(duration))
  base=loopSample+std::fmod(base-loopSample,double(duration-loopSample));
 if(pos.row>=0)base+=pos.seconds*rate;
 base+=pos.delta*rate;
 return uint64_t(std::llround(std::clamp(base,0.,double(duration?duration-1:0))));
}
// One immutable compile and one sequential scanner per Song bank. Cursor
// changes update a goal; cancellation of a Play request does not discard the
// scanner or its history. No UI/host state or audio callback in this class.
class SongSeekArchive {
public:
 using Compiler=std::function<Program(std::stop_token)>;
 const double rate;
 const int previewRow;
 SeekIndex index;
 std::atomic<std::shared_ptr<const Program>> program{};
 std::atomic<bool> done{false},failed{false};
 std::atomic<int> selectedRow{0};
 std::atomic<uint64_t> urgentTarget{0}; // zero means no outstanding distant request
 std::atomic<uint64_t> scannedThrough{0};
 std::atomic<uint64_t> renderedSamples{0}; // diagnostics/test: one pass, no replay
private:
 mutable std::mutex errorMutex;
 std::string errorText;
 std::jthread worker; // last: joined before the data used by the worker is destroyed
 void fail(const std::string& msg){std::lock_guard lock(errorMutex);errorText=msg;failed.store(true,std::memory_order_release);}
 void run(Compiler compile,std::stop_token stop){
  try{
   auto p=std::make_shared<const Program>(compile(stop));
   if(stop.stop_requested()){done.store(true);return;}
   if(!p->fits())throw std::runtime_error("C64 RAM or CPU budget exceeded");
   program.store(p,std::memory_order_release);
   Session scan(*p,rate,true,false);
   auto checkpoint=[&](bool pinned){Session::SeekState point;if(!scan.saveSeekState(point))throw std::runtime_error("C64 checkpoint unavailable");index.put(std::move(point),pinned);};
   checkpoint(true);
   // Initial PSID driver startup belongs to the actual musical timeline.
   // Discover its origin before scheduling exact F3 boundary snapshots.
   while(!stop.stop_requested()&&scan.originSample()==std::numeric_limits<uint64_t>::max()&&scan.samplePosition.load()<uint64_t(rate)){
    if(!scan.render(nullptr,nullptr,32))throw std::runtime_error("C64 seek origin failed");
    renderedSamples.fetch_add(32);
   }
   if(stop.stop_requested()){done.store(true);return;}
   const auto origin=scan.originSample();
   if(origin==std::numeric_limits<uint64_t>::max())throw std::runtime_error("C64 seek origin unavailable");
   index.origin.store(origin,std::memory_order_release);
   const auto duration=scan.durationSamples()+origin;
   std::vector<uint64_t> rows;rows.reserve(p->orderFrames.size());
   for(int i=0;i<int(p->orderFrames.size());++i)if(auto sample=songRowSample(*p,i,previewRow,rate,origin);sample&&*sample<duration)rows.push_back(*sample);
   std::sort(rows.begin(),rows.end());rows.erase(std::unique(rows.begin(),rows.end()),rows.end());
   uint64_t position=scan.samplePosition.load(),stride=SeekIndex::stride(duration,rate),next=(position/stride+1)*stride;
   auto row=std::upper_bound(rows.begin(),rows.end(),position);
   checkpoint(false);scannedThrough.store(position,std::memory_order_release);
   auto slice=std::chrono::steady_clock::now();
   while(position<duration&&!stop.stop_requested()){
    const uint64_t urgent=urgentTarget.load(std::memory_order_acquire);
    const auto selected=songRowSample(*p,selectedRow.load(),previewRow,rate,origin).value_or(0);
    uint64_t boundary=std::min(duration,next);
    if(row!=rows.end())boundary=std::min(boundary,*row);
    if(urgent>position)boundary=std::min(boundary,urgent);
    const int count=int(std::min<uint64_t>(1024,boundary-position));
    if(count<=0)throw std::runtime_error("C64 seek index stalled");
    if(!scan.render(nullptr,nullptr,count))throw std::runtime_error("C64 seek index failed");
    position+=uint64_t(count);renderedSamples.fetch_add(uint64_t(count));
    const bool pinned=row!=rows.end()&&position==*row;
    if(pinned||position==next||position==urgent||position==duration)checkpoint(pinned);
    if(pinned)++row;if(position==next)next+=stride;
    scannedThrough.store(position,std::memory_order_release);
    // Urgent destination or current F3 row: continuous work on this worker,
    // just like the Player. Otherwise leave CPU time for the audio callback.
    const auto goal=std::max(urgentTarget.load(),selected);
    if(position>=goal&&std::chrono::steady_clock::now()-slice>=std::chrono::milliseconds(12)){
     std::this_thread::sleep_for(std::chrono::milliseconds(2));slice=std::chrono::steady_clock::now();
    }
   }
   index.complete.store(position>=duration,std::memory_order_release);
  }catch(const std::exception& e){if(!stop.stop_requested())fail(e.what());}
   catch(...){if(!stop.stop_requested())fail("C64 Song preparation failed");}
  done.store(true,std::memory_order_release);
 }
public:
 SongSeekArchive(double sr,int preview,Compiler compile):rate(sr),previewRow(preview),worker([this,compile=std::move(compile)](std::stop_token stop)mutable{run(std::move(compile),stop);}){}
 ~SongSeekArchive(){worker.request_stop();if(worker.joinable())worker.join();}
 SongSeekArchive(const SongSeekArchive&)=delete;SongSeekArchive& operator=(const SongSeekArchive&)=delete;
 void cancel()noexcept{worker.request_stop();}
 std::string error()const{std::lock_guard lock(errorMutex);return errorText;}
 // If the scanner already passed the destination, the closest archived state
 // is enough. Otherwise let the SAME scanner reach the urgent goal; do not
 // restart another emulator from zero on every key press.
 bool waitForProgram(std::stop_token stop)const{
  while(!stop.stop_requested()&&!program.load()&&!done.load())std::this_thread::sleep_for(std::chrono::milliseconds(1));
  return !stop.stop_requested()&&bool(program.load());
 }
 bool waitForOrigin(std::stop_token stop)const{
  while(!stop.stop_requested()&&index.origin.load()==std::numeric_limits<uint64_t>::max()&&!done.load())std::this_thread::sleep_for(std::chrono::milliseconds(1));
  return !stop.stop_requested()&&index.origin.load()!=std::numeric_limits<uint64_t>::max();
 }
 void waitForTarget(uint64_t target,std::stop_token stop){
  urgentTarget.store(target,std::memory_order_release);
  while(!stop.stop_requested()&&!done.load()&&scannedThrough.load()<target)std::this_thread::sleep_for(std::chrono::milliseconds(1));
  urgentTarget.store(0,std::memory_order_release);
 }
};
}
