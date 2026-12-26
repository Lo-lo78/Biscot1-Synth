// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <juce_data_structures/juce_data_structures.h>
#include <juce_cryptography/juce_cryptography.h>
namespace biscot {
// Normalize the tree's music-relevant properties before calling this.
// Sorted properties, ordered children and XML-compatible textual values.
inline juce::String sidCanonicalTreeFingerprint(const juce::ValueTree& tree){
 juce::MemoryOutputStream out;
 const auto visit=[&](auto&& self,const juce::ValueTree& node)->void{
  out.writeString(node.getType().toString());
  juce::StringArray keys;for(int n=0;n<node.getNumProperties();++n)keys.add(node.getPropertyName(n).toString());keys.sort(false);
  out.writeInt(keys.size());for(const auto& key:keys){out.writeString(key);out.writeString(node.getProperty(juce::Identifier(key)).toString());}
  out.writeInt(node.getNumChildren());for(int i=0;i<node.getNumChildren();++i)self(self,node.getChild(i));
 };
 visit(visit,tree);return juce::MD5(out.getData(),out.getDataSize()).toHexString();
}
}
