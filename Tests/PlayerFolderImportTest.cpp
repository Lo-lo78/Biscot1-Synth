// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../Source/PlayerFolderImport.h"
#include "../Source/SidPlaylistContent.h"
#include <iostream>
using namespace biscot;
int main(){
 const auto root=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("biscot-folder-test","",false);
 struct Cleanup{juce::File path;~Cleanup(){path.deleteRecursively();}} cleanup{root};
 auto fixture=[&](const char* path){const auto f=root.getChildFile(path);return f.getParentDirectory().createDirectory().wasOk()&&f.replaceWithText("test fixture");};
 if(!fixture("MUSICIANS/A/Alpha/a.sid")||!fixture("MUSICIANS/A/Alpha/b.sid")||!fixture("MUSICIANS/Z/Zeta/song.vgz")||!fixture("GAMES/A/Game/game.sid")||!fixture("Ignore/readme.txt")||!fixture("root.sid"))return 1;
 const auto groups=scanPlayerFolders(root,"*.sid;*.vgz");
 if(groups.size()!=4||groups[0].title!="Alpha"||groups[0].files.size()!=2||groups[0].files[0].getFileName()!="a.sid")return 2;
 int total=0;for(const auto& group:groups)total+=group.files.size();if(total!=5)return 3;
 if(!scanPlayerFolders(root,"*.sid;*.vgz",[]{return true;}).empty())return 4;
 juce::ValueTree original("SIDPlaylist"),a("SID"),b("SID");a.setProperty("locked",true,nullptr);a.setProperty("file","a.sid",nullptr);b.setProperty("file","b.sid",nullptr);b.setProperty("locked",true,nullptr);original.addChild(a,-1,nullptr);original.addChild(b,-1,nullptr);
 const auto fingerprint=sidCanonicalTreeFingerprint(original);auto xml=original.createXml();
 auto restored=juce::ValueTree::fromXml(*xml);if(sidCanonicalTreeFingerprint(restored)!=fingerprint)return 5;
 restored.getChild(0).setProperty("locked",false,nullptr);if(sidCanonicalTreeFingerprint(restored)==fingerprint)return 6;
 restored.getChild(0).setProperty("locked",true,nullptr);if(sidCanonicalTreeFingerprint(restored)!=fingerprint)return 7;
 restored.getChild(0).setProperty("fadeInMs",100,nullptr);if(sidCanonicalTreeFingerprint(restored)==fingerprint)return 8;
 restored.getChild(0).removeProperty("fadeInMs",nullptr);restored.moveChild(0,1,nullptr);if(sidCanonicalTreeFingerprint(restored)==fingerprint)return 9;
 // Close-all uses content comparison, not the protection bit alone.
 rememberCleanSidImport(original);
 auto work=original.createCopy();
 auto row=work.getChild(0);
 // Materialise the exact values that the production Unlock command retains.
 for(size_t k=1;k<sidPlayerParameters.size();++k)if(sidIsSongSetting(k)){const juce::Identifier key(juce::String("mix_")+sidPlayerParameters[k].id);if(!row.hasProperty(key))row.setProperty(key,sidEntryMixDefault(row,k),nullptr);}
 row.setProperty("locked",false,nullptr);
 if(!sidImportContentUnchanged(work)||sidImportUnchanged(work))return 10;
 auto legacy=work.createCopy();legacy.removeProperty("importContentHash",nullptr);if(!sidImportContentUnchanged(legacy))return 11;
 row.setProperty("mix_sidChipVolume",50.f,nullptr);if(sidImportContentUnchanged(work))return 12;
 row.setProperty("locked",true,nullptr);if(sidImportContentUnchanged(work))return 13;
 row.setProperty("mix_sidChipVolume",100.f,nullptr);if(!sidImportContentUnchanged(work))return 14;
 work.moveChild(0,1,nullptr);if(sidImportContentUnchanged(work))return 15;
 work.moveChild(1,0,nullptr);if(!sidImportContentUnchanged(work))return 16;
 work.removeChild(1,nullptr);if(sidImportContentUnchanged(work))return 17;
 // Save a set and round-trip the content hash through XML.
 auto clean=original.createCopy();clean.setProperty("closeSetCleanHash",sidPlaylistContentFingerprint(clean),nullptr);
 auto setXml=clean.createXml();auto setRoundTrip=juce::ValueTree::fromXml(*setXml);
 if(setRoundTrip.getProperty("closeSetCleanHash").toString()!=sidPlaylistContentFingerprint(setRoundTrip))return 18;
 if(!sidPlaylistComparison(original,true).isEquivalentTo(sidSavedContentComparison(sidPlaylistComparison(original))))return 19;
 std::cout<<"PlayerFolderImportTest passed\n";return 0;
}
