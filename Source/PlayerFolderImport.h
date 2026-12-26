// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <juce_core/juce_core.h>
#include <algorithm>
#include <functional>
#include <map>
#include <vector>

namespace biscot {
struct PlayerFolderFiles {juce::String path,title;juce::Array<juce::File> files;};
inline std::vector<PlayerFolderFiles> scanPlayerFolders(const juce::File& root,const juce::String& wildcard,
                                                       const std::function<bool()>& cancelled={}){
 std::map<juce::String,juce::Array<juce::File>> parents;
 const auto extensions=wildcard.replace("*","");
 for(const auto& entry:juce::RangedDirectoryIterator(root,true,wildcard,juce::File::findFiles,juce::File::FollowSymlinks::no)){
  if(cancelled&&cancelled())return {};
  const auto file=entry.getFile();if(!file.hasFileExtension(extensions)||file.isSymbolicLink())continue;
  parents[file.getParentDirectory().getFullPathName()].add(file);
 }
 std::vector<PlayerFolderFiles> result;
 for(auto& [path,list]:parents){
  list.sort();
  for(int n=list.size()-1;n>0;--n)if(list[n]==list[n-1])list.remove(n);
  auto title=juce::File(path).getFileName();if(title.isEmpty())title=path;
  result.push_back({path,title,std::move(list)});
 }
 std::sort(result.begin(),result.end(),[](const auto& a,const auto& b){
  const int cmp=a.title.compareIgnoreCase(b.title);return cmp==0?a.path<b.path:cmp<0;
 });
 return result;
}
}
