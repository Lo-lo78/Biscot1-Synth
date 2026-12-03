#include "../Source/SidPlaylistMidiGate.h"
#include "../Source/SidPlayerParameters.h"
#include <cassert>
#include <iostream>
using namespace biscot;
int main(){
 static_assert(sidPlayerParameters[sidPlaylistMidiChannelIndex].initial==6);
 static_assert(sidPlayerParameters[sidPlaylistMidiExclusiveIndex].initial==0);
 static_assert(!sidIsMixParameter(sidPlaylistMidiChannelIndex)&&!sidIsMixParameter(sidPlaylistMidiExclusiveIndex));
 static_assert(sidPlayerParameters[sidPlaylistMidiChannelIndex].page==1&&sidPlayerParameters[sidPlaylistMidiExclusiveIndex].page==1);
 for(int ch=1;ch<=16;++ch){
  assert(sidSynthAcceptsChannel(0,ch)==(ch==1));
  assert(sidSynthAcceptsChannel(1,ch)==(ch==1));
  assert(sidSynthAcceptsChannel(2,ch)==(ch<=3));
  for(bool host:{false,true})for(bool editor:{false,true}){
   assert(sidPlaylistAcceptsNote(true,editor,host,ch,6)==(ch==6));
   assert(sidPlaylistAcceptsNote(false,editor,host,ch,6)==(host?ch==6:editor));
  }
  for(int n=0;n<128;++n){const auto token=sidMidiGateToken(1,ch,n);assert(sidMidiGateChannel(token)==ch&&sidMidiGateNote(token)==n&&sidMidiGateRelease(token,ch,n));}
 }
 const auto a=sidMidiGateToken(1,6,60),b=sidMidiGateToken(2,6,62),c=sidMidiGateToken(3,6,62);
 assert(a!=b&&b!=c);
 assert(sidMidiGateCanStart(a,a,0));
 assert(!sidMidiGateCanStart(0,a,0)); // release during load
 assert(!sidMidiGateCanStart(b,a,0)); // older load completed after new key
 assert(!sidMidiGateCanStart(b,b,b)); // natural end cannot retrigger
 assert(sidMidiGateCanStart(c,c,b)); // same key retrigger
 assert(!sidMidiGateRelease(b,6,60)&&!sidMidiGateRelease(b,5,62));
 assert(sidMidiGateRelease(b,6,62));
 std::cout<<"OK: synth channels 1/1-3, exclusive routing with editor/host closed, matching Note Off and stale-load cancellation\n";
}
