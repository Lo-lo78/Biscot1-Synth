// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../Source/SidPlaylistSelection.h"
#include "../Source/SidWorkspaceHistory.h"
#include "../Source/SidExportSelection.h"
#include <iostream>
#include <filesystem>
using namespace biscot;
int main(){
 SidPlaylistSelection m;m.resize(10);int r=4;
 for(int i=0;i<3;++i)r=m.extend(r,1);
 if(r!=7||m.rows()!=std::vector<int>{4,5,6})return 1;
 r=m.extend(r,-1);if(r!=6||m.rows()!=std::vector<int>{4,5})return 2;
 for(int i=0;i<3;++i)r=m.extend(r,-1);
 if(r!=3||m.rows()!=std::vector<int>{3,4})return 3;
 m.endRange();m.toggle(8);if(m.rows()!=std::vector<int>{3,4,8})return 4;
 r=m.extend(8,1);r=m.extend(r,1);if(r!=9||m.rows()!=std::vector<int>{3,4,8,9})return 5;
 r=m.extend(r,-1);if(r!=9||m.rows()!=std::vector<int>{3,4,8})return 6;
 m.endRange();m.toggle(8);if(m.rows()!=std::vector<int>{3,4})return 7;
 m.all();if(m.rows().size()!=10)return 8;m.clear();if(!m.rows().empty())return 9;
 m.toggle(0);m.resize(12);if(m.rows()!=std::vector<int>{0})return 10;
 m.clear();r=m.extend(0,-1);if(r!=0||m.rows()!=std::vector<int>{0})return 11;
 r=m.extend(r,1);if(r!=0||!m.rows().empty())return 12;
 // At the last row, the first Shift+Down marks it; repeated presses
 // must not be reported as a selection change. Reversal unmarks it.
 m.clear();bool changed=false;r=m.extend(11,1,&changed);if(r!=11||!changed||!m.marked(11))return 13;
 r=m.extend(r,1,&changed);if(r!=11||changed||!m.marked(11))return 14;
 r=m.extend(r,-1,&changed);if(r!=11||!changed||m.marked(11))return 15;
 m.clear();r=m.extend(0,-1,&changed);if(r!=0||!changed||!m.marked(0))return 16;
 r=m.extend(r,-1,&changed);if(r!=0||changed||!m.marked(0))return 17;
 r=m.extend(r,1,&changed);if(r!=0||!changed||m.marked(0))return 18;
 if(sidExportRows({},2,12)!=std::vector<int>{2})return 19;
 if(sidExportRows({8,2,6,2},6,12)!=std::vector<int>{2,6,8})return 20;
 if(sidExportRows({8,2,6},4,12)!=std::vector<int>{2,4,6,8})return 21;
 if(sidExportRows({-1,12,2},-1,12)!=std::vector<int>{2})return 22;
 if(!sidExportRows({},-1,0).empty())return 23;
 m.resize(12);m.all();if(sidExportRows(m.rows(),4,12).size()!=12)return 24;
 for(int f=1;f<=5;++f){for(int rate:{44100,48000,88200,96000,176400,192000})if(sidExportRateValid(f,rate)!=(f<=3||rate<=48000))return 25;
 if(sidExportRateValid(f,22050))return 26;}
 if(sidExportRateValid(0,44100)||sidExportRateValid(6,48000))return 27;
 m.clear();m.toggle(2);m.toggle(5);m.swapRows(2,3);if(m.rows()!=std::vector<int>{3,5})return 28;
 m.swapRows(5,4);if(m.rows()!=std::vector<int>{3,4})return 29;
 m.swapRows(3,4);if(m.rows()!=std::vector<int>{3,4})return 30;
 m.swapRows(-1,0);m.swapRows(11,12);if(m.rows()!=std::vector<int>{3,4})return 31;
 // History stores musical edits, not the current selection or playhead.
 struct Snapshot{int music=0,cursor=0;};SidWorkspaceHistory<Snapshot> history(2);
 const auto same=[](const Snapshot& a,const Snapshot& b){return a.music==b.music;};
 // A 30 Hz timer services changes, but even a very large idle workspace
 // must never invoke its snapshot builder. Bulk row notifications coalesce.
 SidWorkspaceChangeGate gate;int captures=0;
 auto service=[&](bool force=false){const bool changed=gate.take();if(changed||force)++captures;};
 for(int i=0;i<18000;++i)service();if(captures!=0)return 45;
 for(int i=0;i<60000;++i)gate.mark();service();if(captures!=1||gate.pending())return 46;
 for(int i=0;i<18000;++i)service();if(captures!=1)return 47;
 service(true);if(captures!=2)return 48;
 gate.mark();service();if(captures!=3)return 49;

 history.reset({0,0});history.checkpoint({0,28},same);if(history.target(false))return 32;
 history.checkpoint({1,28},same);history.checkpoint({2,29},same);history.checkpoint({3,30},same);
 if(!history.target(false)||history.target(false)->music!=2)return 33;
 auto restore=*history.target(false);history.applied(false,restore);if(history.latest().music!=2||history.target(true)->music!=3)return 34;
 history.checkpoint({2,42},same);if(!history.target(true))return 35;
 restore=*history.target(false);history.applied(false,restore);if(history.latest().music!=1||history.target(false))return 36;
 restore=*history.target(true);history.applied(true,restore);if(history.latest().music!=2||history.latest().cursor!=42)return 37;
 history.checkpoint({9,42},same);if(history.target(true)||history.target(false)->music!=2)return 38;
 if(sidExportPositionPrefix(8,12)!="09 - "||sidExportPositionPrefix(0,1)!="01 - ")return 39;
 if(sidExportPositionPrefix(8,100)!="009 - "||sidExportPositionPrefix(99,100)!="100 - ")return 40;
 const auto selected=sidExportRows({15,8,2},8,25);
 if(selected!=std::vector<int>{2,8,15}||sidExportPositionPrefix(selected[0],25)!="03 - "||sidExportPositionPrefix(selected[1],25)!="09 - "||sidExportPositionPrefix(selected[2],25)!="16 - ")return 41;
 static_assert(sidExportMenuMode(0)==SidExportMode::stereo&&sidExportMenuMode(1)==SidExportMode::multitrack&&sidExportMenuMode(2)==SidExportMode::both);
 // Exercise the same path helpers used by the JUCE exporter.
 struct TestPath {std::filesystem::path path;TestPath getChildFile(const std::string& child)const{return {path/child};}};
 const TestPath audio{"render/audio"};
 for(auto mode:{SidExportMode::stereo,SidExportMode::multitrack,SidExportMode::both}){
  const auto stereo=sidExportStereoFolder(audio,mode).path;
  if(stereo!=(mode==SidExportMode::both?audio.path/"stereo":audio.path))return 42;
  const auto root=mode==SidExportMode::both?audio.path/"multitrack":audio.path;
  for(const auto row:selected){const auto name=sidExportPositionPrefix(row,25)+"Same title";
   if(sidExportStemFolder(audio,mode,name).path!=root/name)return 43;
  }
  if(sidExportStemFolder(audio,mode,"03 - Same title").path==sidExportStemFolder(audio,mode,"09 - Same title").path)return 44;
 }
 std::cout<<"Mode-specific export layout OK\n";
 std::cout<<"Playlist mark/range reversal, independent toggles, all/clear, silent boundaries, export selection, original row numbering and sample rate validation OK\n";
}
