// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <juce_core/juce_core.h>
namespace biscot {
inline juce::File biscotDataRoot(){
#if defined(BISCOT_PORTABLE_PLAYER)
 return juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
#else
 return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("Biscot1-Synth");
#endif
}
#if defined(BISCOT_PORTABLE_PLAYER)
// Prefer an explicitly supplied legacy Tools/ffmpeg.exe; otherwise use the local automatic installation.
inline juce::File portableFfmpegFile(){const auto tools=biscotDataRoot().getChildFile("Tools");const auto manual=tools.getChildFile("ffmpeg.exe");return manual.existsAsFile()?manual:tools.getChildFile("FFmpeg/bin/ffmpeg.exe");}
inline juce::File portableSettings(){return biscotDataRoot().getChildFile("Settings");}
inline juce::File portableVstFolderFile(){return portableSettings().getChildFile("VST3Folder.txt");}
inline juce::File portableVstFolder(){const auto path=portableVstFolderFile().loadFileAsString().trim();return path.isEmpty()?biscotDataRoot().getChildFile("VST3"):juce::File::isAbsolutePath(path)?juce::File(path):biscotDataRoot().getChildFile(path);}
inline bool setPortableVstFolder(const juce::File& dir){return dir.isDirectory()&&portableSettings().createDirectory().wasOk()&&portableVstFolderFile().replaceWithText(dir==biscotDataRoot()?juce::String("."):dir.isAChildOf(biscotDataRoot())?dir.getRelativePathFrom(biscotDataRoot()):dir.getFullPathName());}
// Absolute legacy descriptors remain readable by the VST3; recover relocated modules uniquely by bundle name.
inline juce::String portablePluginPath(const juce::String& old){
 if(!juce::File::isAbsolutePath(old))return old;
 const juce::File previous(old);const auto root=portableVstFolder();
 if(previous.isAChildOf(biscotDataRoot())&&previous.exists())return old;
 juce::Array<juce::File> matches;for(const auto& folder:{root,biscotDataRoot().getChildFile("VST3")})if(folder.isDirectory())for(const auto& f:folder.findChildFiles(juce::File::findFilesAndDirectories,true,"*.vst3"))if(f.getFileName().equalsIgnoreCase(previous.getFileName())&&!matches.contains(f))matches.add(f);
 if(matches.size()==1)return matches[0].getFullPathName();return old;
}
#endif
}
