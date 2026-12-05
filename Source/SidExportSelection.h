// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <algorithm>
#include <vector>
namespace biscot {
inline std::vector<int> sidExportRows(std::vector<int> marked,int current,int count){
 // The current song is always eligible, even if it is not marked.
 if(current>=0&&current<count)marked.push_back(current);
 marked.erase(std::remove_if(marked.begin(),marked.end(),[count](int i){return i<0||i>=count;}),marked.end());
 std::sort(marked.begin(),marked.end());marked.erase(std::unique(marked.begin(),marked.end()),marked.end());return marked;
}
inline std::vector<int> sidExportRates(int format){
 return format==4||format==5?std::vector<int>{44100,48000}:std::vector<int>{44100,48000,88200,96000,176400,192000};
}
inline bool sidExportRateValid(int format,int rate){const auto rates=sidExportRates(format);return format>=1&&format<=5&&std::find(rates.begin(),rates.end(),rate)!=rates.end();}
}
