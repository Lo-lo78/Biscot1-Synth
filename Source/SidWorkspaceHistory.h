// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <cstddef>
#include <atomic>
#include <vector>
#include <utility>
namespace biscot {
// Coalesce a batch of workspace mutations into one history capture. A timer
// may service the latch but must never copy the workspace when it is clean.
class SidWorkspaceChangeGate {
 std::atomic<bool> changed{false};
public:
 void mark() noexcept {changed.store(true,std::memory_order_release);}
 bool pending() const noexcept {return changed.load(std::memory_order_acquire);}
 bool take() noexcept {return changed.exchange(false,std::memory_order_acq_rel);}
};
// Values are immutable snapshots. Navigation-only updates refresh the current
// snapshot without creating an undo entry or clearing the redo branch.
template<class State> class SidWorkspaceHistory {
 State current{};bool initialized=false;
 std::vector<State> undo,redo;
 std::size_t limit;
 void push(std::vector<State>& stack,State state){if(!limit)return;if(stack.size()>=limit)stack.erase(stack.begin());stack.push_back(std::move(state));}
public:
 explicit SidWorkspaceHistory(std::size_t maxEntries=24):limit(maxEntries){}
 void reset(State state){current=std::move(state);initialized=true;undo.clear();redo.clear();}
 template<class Same> void checkpoint(State state,Same same){
  if(initialized&&!same(current,state)){push(undo,current);redo.clear();}
  current=std::move(state);initialized=true;
 }
 const State& latest()const{return current;}
 const State* target(bool forward)const{const auto& stack=forward?redo:undo;return stack.empty()?nullptr:&stack.back();}
 // Commit only after the actual player restored the target successfully.
 void applied(bool forward,State restored){auto& from=forward?redo:undo;auto& to=forward?undo:redo;if(from.empty())return;push(to,current);from.pop_back();current=std::move(restored);}
 void refresh(State state){current=std::move(state);initialized=true;}
};
}
