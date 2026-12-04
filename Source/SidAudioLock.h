// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <mutex>
namespace biscot {
// A failed try_lock during normal playback used to erase an entire host
// buffer. Wait for short session bookkeeping instead. Only an explicit seek
// is allowed to suspend rendering while the worker advances the C64.
inline std::unique_lock<std::mutex> sidLockAudio(std::mutex& mutex,bool seeking){
 std::unique_lock<std::mutex> lock(mutex,std::defer_lock);
 if(seeking)(void)lock.try_lock();else lock.lock();
 return lock;
}
}
