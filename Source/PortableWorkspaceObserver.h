// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <juce_data_structures/juce_data_structures.h>
#include "SidWorkspaceHistory.h"

namespace biscot {
// Observe only the playlist subtree, not APVTS synth/transport properties.
// A bulk append triggers a single pending capture, not one per added row.
class PortableWorkspaceObserver final : private juce::ValueTree::Listener {
 juce::ValueTree root;
 SidWorkspaceChangeGate gate;
 static bool workspaceNode(const juce::ValueTree& node){return node.hasType("SIDPlaylist")||node.hasType("SIDPlaylistTabs");}
 static bool inWorkspace(juce::ValueTree node){for(;node.isValid();node=node.getParent())if(workspaceNode(node))return true;return false;}
 void structureChanged(const juce::ValueTree& parent,const juce::ValueTree& child){if(!gate.pending()&&(workspaceNode(child)||inWorkspace(parent)))gate.mark();}
 void valueTreePropertyChanged(juce::ValueTree& node,const juce::Identifier& property) override {
  if(gate.pending())return;
  // Playback cursor and editing selection are not musical changes. They are
  // captured on explicit undo/redo and normal session save, not during playback.
  if(node.hasType("SIDPlaylist")&&(property==juce::StringRef("selected")||property==juce::StringRef("autosave")))return;
  if(node.hasType("SID")&&property==juce::StringRef("resumeSeconds"))return;
  if(node.hasType("SIDRegions")&&(property==juce::StringRef("selected")||property==juce::StringRef("recallSlice")||property==juce::StringRef("recallMode")||property==juce::StringRef("recallLoop")))return;
  if(node.hasType("Region")&&property==juce::StringRef("saved"))return;
  if(inWorkspace(node))gate.mark();
 }
 void valueTreeChildAdded(juce::ValueTree& parent,juce::ValueTree& child) override {structureChanged(parent,child);}
 void valueTreeChildRemoved(juce::ValueTree& parent,juce::ValueTree& child,int) override {structureChanged(parent,child);}
 void valueTreeChildOrderChanged(juce::ValueTree& parent,int,int) override {if(!gate.pending()&&inWorkspace(parent))gate.mark();}
 void valueTreeRedirected(juce::ValueTree&) override {gate.mark();}
public:
 explicit PortableWorkspaceObserver(juce::ValueTree& tree):root(tree){root.addListener(this);}
 ~PortableWorkspaceObserver() override {root.removeListener(this);}
 bool pending() const noexcept {return gate.pending();}
 bool take() noexcept {return gate.take();}
};
} // namespace biscot
