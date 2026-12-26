// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "SidImportFingerprint.h"
#include "SidPlayerParameters.h"
#include <unordered_map>
#include <vector>
#include <utility>
namespace biscot {
inline float sidEntryMixDefault(const juce::ValueTree& entry,size_t i){
 if(sidIsNoisePitch(i)&&i!=sidNoisePitchIndex&&!bool(entry.getProperty("noisePitchPerOperator",false)))return float(entry.getProperty("mix_sidNoisePitch",0.f));
 return sidStoredFilterDefault(i,bool(entry.getProperty("locked",false)));
}
inline const auto& sidPlaylistFilterKeys(){
 static const auto keys=[] {std::vector<std::pair<juce::Identifier,size_t>> out;for(size_t k=sidFilterEngineIndex;k<sidPlayerParameters.size();++k)if(sidIsFilterEngine(k))out.emplace_back(juce::Identifier(juce::String("mix_")+sidPlayerParameters[k].id),k);return out;}();
 return keys;
}
inline juce::ValueTree sidPlaylistComparison(juce::ValueTree tree,bool ignoreLocks=false){
 // Build identifiers once. Sparse locked imports carry only filter defaults;
 // visiting every one of the 1025 parameters per row makes portable undo expensive.
 struct MixKeys {
  std::unordered_map<std::string,size_t> indices;
  std::vector<std::pair<juce::Identifier,size_t>> noise;
  MixKeys(){for(size_t k=1;k<sidPlayerParameters.size();++k){
   const auto name=juce::String("mix_")+sidPlayerParameters[k].id;
   if(sidIsSongSetting(k))indices.emplace(name.toStdString(),k);
   if(k>sidNoisePitchIndex&&sidIsNoisePitch(k))noise.emplace_back(juce::Identifier(name),k);
  }}
 };
 static const MixKeys keys;
 auto copy=tree.createCopy();copy.removeProperty("selected",nullptr);copy.removeProperty("autosave",nullptr);copy.removeProperty("libraryFile",nullptr);copy.removeProperty("libraryPath",nullptr);copy.removeProperty("bundleTitle",nullptr);copy.removeProperty("explorerOpenPlaylist",nullptr);copy.removeProperty("trackerOpenPlaylist",nullptr);copy.removeProperty("importCleanHash",nullptr);copy.removeProperty("importContentHash",nullptr);copy.removeProperty("closeSetCleanHash",nullptr);if(copy.getNumChildren()==0)copy.removeProperty("lengthMode",nullptr);
 for(int i=0;i<copy.getNumChildren();++i){auto row=copy.getChild(i);
  if(!bool(row.getProperty("noisePitchPerOperator",false)))for(const auto& [key,k]:keys.noise){
   if(!row.hasProperty(key)){const auto value=sidEntryMixDefault(row,k);if(!sidIsSongSetting(k)||value!=sidStoredFilterDefault(k,bool(row.getProperty("locked",false))))row.setProperty(key,value,nullptr);}
  }
  row.removeProperty("noisePitchPerOperator",nullptr);row.removeProperty("resumeSeconds",nullptr);
  // Compare the effective mixer, not the protection bit. An old locked entry
  // has a different implicit filter default; materialise it before removing
  // the protection bit so unlocking/relocking never changes the digest.
  if(ignoreLocks){
   const bool locked=bool(row.getProperty("locked",false));
   if(locked)for(const auto& [key,k]:sidPlaylistFilterKeys()){
    if(!row.hasProperty(key))row.setProperty(key,sidStoredFilterDefault(k,true),nullptr);
   }
   row.removeProperty("locked",nullptr);
  }
  for(int n=row.getNumProperties();--n>=0;){const auto key=row.getPropertyName(n);const auto name=key.toString();if(!name.startsWith("mix_"))continue;const auto it=keys.indices.find(name.toStdString());if(it!=keys.indices.end()&&float(row.getProperty(key))==sidStoredFilterDefault(it->second,bool(row.getProperty("locked",false))))row.removeProperty(key,nullptr);}
  auto regions=row.getChildWithName("SIDRegions");if(!regions.isValid())continue;regions.removeProperty("selected",nullptr);regions.removeProperty("recallSlice",nullptr);regions.removeProperty("recallMode",nullptr);regions.removeProperty("recallLoop",nullptr);for(int j=0;j<regions.getNumChildren();++j)regions.getChild(j).removeProperty("saved",nullptr);}return copy;
}
// A persistent snapshot digest for unnamed, unedited imports. Canonical
// property ordering and text values survive ValueTree XML session round trips.
inline juce::String sidImportFingerprint(const juce::ValueTree& tree){
 return sidCanonicalTreeFingerprint(sidPlaylistComparison(tree));
}
inline bool sidImportUnchanged(const juce::ValueTree& tree){
 const auto original=tree.getProperty("importCleanHash").toString();
 if(original.isEmpty())return false;
 for(int i=0;i<tree.getNumChildren();++i)if(!bool(tree.getChild(i).getProperty("locked",false)))return false;
 return original==sidImportFingerprint(tree);
}
// Saved baselines are already normalized; do not re-expand legacy noise
// from a normalized tree where its migration flag was deliberately removed.
inline juce::ValueTree sidSavedContentComparison(const juce::ValueTree& baseline){
 auto tree=baseline.createCopy();for(int i=0;i<tree.getNumChildren();++i){auto row=tree.getChild(i);
  if(bool(row.getProperty("locked",false)))for(const auto& [key,k]:sidPlaylistFilterKeys()){
   const float value=float(row.getProperty(key,sidStoredFilterDefault(k,true)));
   if(value==sidPlayerParameters[k].initial)row.removeProperty(key,nullptr);else row.setProperty(key,value,nullptr);
  }
  row.removeProperty("locked",nullptr);
 }
 return tree;
}
inline juce::String sidPlaylistContentFingerprint(const juce::ValueTree& tree){
 return sidCanonicalTreeFingerprint(sidPlaylistComparison(tree,true));
}
inline bool sidImportContentUnchanged(const juce::ValueTree& tree){
 const auto content=tree.getProperty("importContentHash").toString();
 if(content.isNotEmpty())return content==sidPlaylistContentFingerprint(tree);
 // 0.99.94.2 imports were all protected. Reconstruct their protection
 // without changing their effective filter values, to read the old digest.
 const auto original=tree.getProperty("importCleanHash").toString();
 if(original.isEmpty())return false;
 auto locked=tree.createCopy();
 for(int i=0;i<locked.getNumChildren();++i){auto row=locked.getChild(i);for(const auto& [key,k]:sidPlaylistFilterKeys()){
  if(!row.hasProperty(key))row.setProperty(key,sidEntryMixDefault(row,k),nullptr);
 }row.setProperty("locked",true,nullptr);}
 return original==sidImportFingerprint(locked);
}
inline void rememberCleanSidImport(juce::ValueTree tree){tree.setProperty("importCleanHash",sidImportFingerprint(tree),nullptr);tree.setProperty("importContentHash",sidPlaylistContentFingerprint(tree),nullptr);}
}
