// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <algorithm>
#include <vector>
#include <string>
namespace biscot {
enum class SidExportMode { both, stereo, multitrack };
inline constexpr SidExportMode sidExportMenuMode(int row) noexcept {return row==0?SidExportMode::stereo:row==1?SidExportMode::multitrack:SidExportMode::both;}
// Keep stereo-only exports flat, group stems per song, and separate both
// formats when requested together. Path supports JUCE File and test doubles.
template<class Path> Path sidExportStereoFolder(const Path& audio,SidExportMode mode){
 return mode==SidExportMode::both?audio.getChildFile("stereo"):audio;
}
template<class Path,class Name> Path sidExportStemFolder(const Path& audio,SidExportMode mode,const Name& song){
 const auto root=mode==SidExportMode::both?audio.getChildFile("multitrack"):audio;
 return root.getChildFile(song);
}
inline std::vector<int> sidExportRows(std::vector<int> marked,int current,int count){
 // The current song is always eligible, even if it is not marked.
 if(current>=0&&current<count)marked.push_back(current);
 marked.erase(std::remove_if(marked.begin(),marked.end(),[count](int i){return i<0||i>=count;}),marked.end());
 std::sort(marked.begin(),marked.end());marked.erase(std::unique(marked.begin(),marked.end()),marked.end());return marked;
}
// Number in the original playlist, not the ordinal in the selected export batch.
// A fixed width across the whole playlist keeps names naturally ordered.
inline std::string sidExportPositionPrefix(int row,int playlistCount){
 auto number=std::to_string(row+1);
 const auto width=std::max({size_t(2),number.size(),std::to_string(playlistCount).size()});
 return std::string(width-number.size(),'0')+number+" - ";
}
inline std::vector<int> sidExportRates(int format){
 return format==4||format==5?std::vector<int>{44100,48000}:std::vector<int>{44100,48000,88200,96000,176400,192000};
}
inline bool sidExportRateValid(int format,int rate){const auto rates=sidExportRates(format);return format>=1&&format<=5&&std::find(rates.begin(),rates.end(),rate)!=rates.end();}
}
