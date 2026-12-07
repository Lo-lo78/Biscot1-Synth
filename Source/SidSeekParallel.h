// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "SidSeekCache.h"
#include <atomic>
#include <chrono>
#include <future>
#include <thread>
#include <vector>
namespace biscot {
// At most ONE extra scan lane process-wide, even when many plugin instances
// are open. Only the seek worker owns this object, never the audio callback.
inline std::atomic<bool> sidExtraScanBusy{false};
template<class Session> class SidSeekParallel {
 using Point=typename SidSeekCache<Session>::Point;
 struct Result {SidSeekKey key{};Point point;};
 std::future<Result> job;
 std::shared_ptr<std::atomic<bool>> cancelled;
 SidSeekKey jobKey{};double jobTarget=-1.;
public:
 ~SidSeekParallel(){cancel();if(job.valid())job.wait();}
 void cancel() noexcept {if(cancelled)cancelled->store(true);}
 bool busy()const noexcept{return job.valid();}
 double target()const noexcept{return jobTarget;}
 void cancelIfDifferent(const SidSeekKey& key){if(busy()&&!(key==jobKey))cancel();}
 bool collect(const SidSeekKey& key,Point& point){
  if(!job.valid()||job.wait_for(std::chrono::milliseconds(0))!=std::future_status::ready)return false;
  try{auto result=job.get();if(result.key==key&&!cancelled->load())point=std::move(result.point);}catch(...){}
  cancelled.reset();jobTarget=-1.;return true;
 }
 // Seek has priority over speculation. During playback this second lane
 // sleeps regularly and pauses entirely during an explicit seek.
 bool start(const SidSeekKey& key,double target,const std::vector<std::uint8_t>& bytes,unsigned song,
            const std::atomic<bool>& playing,const std::atomic<std::int64_t>& seek,const std::atomic<bool>& exit){
  if(busy()||target<=0||std::thread::hardware_concurrency()<4)return false;
  bool free=false;if(!sidExtraScanBusy.compare_exchange_strong(free,true))return false;
  try{
   cancelled=std::make_shared<std::atomic<bool>>(false);jobKey=key;jobTarget=target;
   job=std::async(std::launch::async,[key,target,bytes,song,stop=cancelled,&playing,&seek,&exit]() -> Result {
    struct Release {~Release(){sidExtraScanBusy.store(false);}} release;
    const auto stopped=[&]{return stop->load()||exit.load();};
    if(stopped())return {};
    auto session=std::make_unique<Session>(bytes,key.rate,song);
    for(unsigned c=0;c<session->chipCount();++c){session->selectChip(c);if constexpr(requires {session->setNoise(1.,key.noisePitch[c*3],key.noisePitch[c*3+1],key.noisePitch[c*3+2]);})session->setNoise(1.,key.noisePitch[c*3],key.noisePitch[c*3+1],key.noisePitch[c*3+2]);for(unsigned i=0;i<3;++i)session->setVoice(i,1.,false,0.,key.pitch[c*3+i]);}session->selectChip(0);
    session->setPlaybackRate(1.,key.tempo);
    double frame=0.;auto start=std::chrono::steady_clock::now();
    while(frame<target){
     if(stopped())return {};
     if(seek.load()>=0){std::this_thread::sleep_for(std::chrono::milliseconds(2));start=std::chrono::steady_clock::now();continue;}
     double advanced=0.;if(!session->scanSilent(target-frame,advanced)||advanced<0.)return {};
     frame+=advanced;
     if(std::chrono::steady_clock::now()-start>=std::chrono::milliseconds(playing.load()?5:15)){
      std::this_thread::sleep_for(std::chrono::milliseconds(playing.load()?5:1));start=std::chrono::steady_clock::now();
     }
    }
    return {key,{frame,std::move(session)}};
   });
   return true;
  }catch(...){sidExtraScanBusy.store(false);cancelled.reset();jobTarget=-1.;return false;}
 }
};
}
