// SPDX-License-Identifier: AGPL-3.0-or-later
#include "PresetManager.h"
#include "PresetBrowserMemory.h"
#include "PluginProcessor.h"
#include <algorithm>

namespace biscot
{
namespace
{
constexpr auto header = "Biscot1 Patch Snapshot";
const juce::Identifier currentKey { "currentPresetRelativePath" };
const juce::Identifier folderKey { "presetBrowserDirectory" };
const juce::Identifier rowKey { "presetBrowserRow" };
constexpr auto browserSettingsName = "Biscot1 Synth Preset Browser";
// JUCE XML state is already used by REAPER; preserving its binary blob also
// preserves every synth parameter, plus host snapshot metadata.
}

PresetManager::PresetManager (BiscotProcessor& p)
    : processor (p),
      library (juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                   .getChildFile ("Biscot1-Synth")) {}

juce::Result PresetManager::ensureLibrary() const
{
    return library.createDirectory();
}

bool PresetManager::inside (const juce::File& file) const
{
    return file == library || file.isAChildOf (library);
}

bool PresetManager::validPreset (const juce::File& file) const
{
    return inside (file) && file.existsAsFile() && file.hasFileExtension ("biscot");
}

std::vector<PresetManager::BrowserEntry> PresetManager::list (const juce::File& folder) const
{
    std::vector<BrowserEntry> entries;
    if (! inside (folder) || ! folder.isDirectory()) return entries;
    const auto dirs = folder.findChildFiles (juce::File::findDirectories | juce::File::ignoreHiddenFiles,
                                             false, "*", juce::File::FollowSymlinks::no);
    for (const auto& d : dirs)
        if (inside (d)) entries.push_back ({ d, d.getFileName(), true });
    const auto files = folder.findChildFiles (juce::File::findFiles | juce::File::ignoreHiddenFiles,
                                              false, "*.biscot", juce::File::FollowSymlinks::no);
    for (const auto& f : files)
        if (validPreset (f)) entries.push_back ({ f, f.getFileNameWithoutExtension(), false });
    std::sort (entries.begin(), entries.end(), [] (const auto& a, const auto& b)
    {
        if (a.directory != b.directory) return a.directory;
        return a.name.compareNatural (b.name, false) < 0;
    });
    return entries;
}

std::vector<juce::File> PresetManager::allPresets() const
{
    std::vector<juce::File> files;
    if (! library.isDirectory()) return files;
    for (const auto& f : library.findChildFiles (juce::File::findFiles | juce::File::ignoreHiddenFiles,
                                                 true, "*.biscot", juce::File::FollowSymlinks::no))
        if (validPreset (f)) files.push_back (f);
    std::sort (files.begin(), files.end(), [this] (const auto& a, const auto& b)
    {
        return a.getRelativePathFrom (library).compareNatural (
                   b.getRelativePathFrom (library), false) < 0;
    });
    return files;
}

PresetManager::Snapshot PresetManager::capture() const
{
    Snapshot snapshot;
    processor.getSynthPresetInformation (snapshot.data);
    return snapshot;
}

void PresetManager::restore (const Snapshot& snapshot) const
{
    if (snapshot.valid())
        processor.setSynthPresetInformation (snapshot.data.getData(),
                                       static_cast<int> (snapshot.data.getSize()));
}

juce::Result PresetManager::readState (const juce::File& file, juce::MemoryBlock& state) const
{
    if (! validPreset (file)) return juce::Result::fail ("Invalid Biscot1 preset");
    if (file.getSize() > 256 * 1024 * 1024)
        return juce::Result::fail ("Preset file is too large");
    auto lines = juce::StringArray::fromLines (file.loadFileAsString());
    if (lines.isEmpty() || lines[0].trim() != header)
        return juce::Result::fail ("Not a Biscot1 .biscot preset");
    juce::String encoded;
    for (const auto& line : lines)
        if (line.startsWith ("State: ")) encoded = line.fromFirstOccurrenceOf ("State: ", false, false).trim();
    if (encoded.isEmpty()) return juce::Result::fail ("Preset has no instrument state");
    juce::MemoryOutputStream decoded;
    if (! juce::Base64::convertFromBase64 (decoded, encoded))
        return juce::Result::fail ("Corrupt preset data");
    state = decoded.getMemoryBlock();
    // Validate the XML envelope BEFORE changing the processor state.
    const auto xml = juce::AudioProcessor::getXmlFromBinary (
        state.getData(), static_cast<int> (state.getSize()));
    if (state.getSize() == 0 || xml == nullptr
        || ! xml->hasTagName (processor.state.state.getType()))
        return juce::Result::fail ("Invalid Biscot1 preset state");
    return juce::Result::ok();
}

juce::Result PresetManager::preview (const juce::File& file)
{
    juce::MemoryBlock state;
    auto result = readState (file, state);
    if (result.wasOk()) processor.setSynthPresetInformation (state.getData(), static_cast<int> (state.getSize()));
    return result;
}

void PresetManager::remember (const juce::File& file)
{
    processor.state.state.setProperty (currentKey, file.getRelativePathFrom (library), nullptr);
}

juce::Result PresetManager::commit (const juce::File& file)
{
    if (! validPreset (file)) return juce::Result::fail ("Preset is not available");
    remember (file);
    preset_browser_memory::remember (library, file, browserSettingsName);
    return juce::Result::ok();
}

juce::Result PresetManager::load (const juce::File& file)
{
    auto result = preview (file);
    if (result.wasOk())
    {
        remember (file);
        preset_browser_memory::remember (library, file, browserSettingsName);
    }
    return result;
}

juce::String PresetManager::cleanName (const juce::String& name)
{
    return juce::File::createLegalFileName (name.trim()).trim();
}

juce::Result PresetManager::save (const juce::File& folder, const juce::String& name,
                                  juce::File& destination, bool overwrite)
{
    auto result = ensureLibrary();
    if (result.failed()) return result;
    if (! inside (folder) || ! folder.isDirectory())
        return juce::Result::fail ("Invalid preset folder");
    const auto clean = cleanName (name);
    if (clean.isEmpty() || clean == "." || clean == "..")
        return juce::Result::fail ("Enter a valid preset name");
    destination = folder.getChildFile (clean).withFileExtension (".biscot");
    if (! inside (destination)) return juce::Result::fail ("Invalid preset path");
    if (destination.existsAsFile() && ! overwrite)
        return juce::Result::fail ("Preset exists");
#if defined(BISCOT_NATIVE_SID_PLAYER)
    if (processor.digiPendingJobs.load()>0) return juce::Result::fail("Digi extraction is still running; save again when finished");
#endif
    auto snapshot = capture();
    if (! snapshot.valid()) return juce::Result::fail ("Cannot capture instrument state");
    const auto text = juce::String (header) + "\nVersion: 1\nName: " + clean
        + "\nState: " + juce::Base64::toBase64 (snapshot.data.getData(), snapshot.data.getSize()) + "\n";
    if (text.getNumBytesAsUTF8() > 256u * 1024u * 1024u) return juce::Result::fail ("Preset file is too large");
    if (! destination.replaceWithText (text))
        return juce::Result::fail ("Cannot write preset file");
    // Saving a patch is not confirming a preset load in the browser.
    // The persistent browse pointer only advances on commit() or load().
    remember (destination);
    return juce::Result::ok();
}

juce::Result PresetManager::remove (const juce::File& file)
{
    if (! validPreset (file)) return juce::Result::fail ("Select a preset to delete");
    if (! file.deleteFile()) return juce::Result::fail ("Cannot delete preset");
    preset_browser_memory::remove (library, file, browserSettingsName);
    if (currentFile() == file) forgetCurrent();
    return juce::Result::ok();
}

juce::Result PresetManager::rename (const juce::File& file, const juce::String& name,
                                    juce::File& result)
{
    if (! inside (file) || file == library || ! file.exists())
        return juce::Result::fail ("Invalid item");
    const auto clean = cleanName (name);
    if (clean.isEmpty() || clean == "." || clean == "..")
        return juce::Result::fail ("Invalid name");
    result = file.getSiblingFile (clean + (file.isDirectory() ? juce::String() : juce::String (".biscot")));
    if (! inside (result) || result.exists())
        return juce::Result::fail ("An item with this name already exists");
    const auto current = currentFile();
    const auto wasCurrent = current == file;
    const auto currentInsideRenamedFolder = file.isDirectory() && current.isAChildOf (file);
    const auto childSuffix = currentInsideRenamedFolder ? current.getRelativePathFrom (file)
                                                         : juce::String();
    if (! file.moveFileTo (result)) return juce::Result::fail ("Cannot rename item");
    preset_browser_memory::renamed (library, file, result, browserSettingsName);
    if (wasCurrent) remember (result);
    else if (currentInsideRenamedFolder) remember (result.getChildFile (childSuffix));
    return juce::Result::ok();
}

juce::Result PresetManager::newFolder (const juce::File& folder,
                                       const juce::String& name, juce::File& result)
{
    if (! inside (folder) || ! folder.isDirectory())
        return juce::Result::fail ("Invalid folder");
    const auto clean = cleanName (name);
    if (clean.isEmpty() || clean == "." || clean == "..")
        return juce::Result::fail ("Invalid folder name");
    result = folder.getChildFile (clean);
    if (! inside (result) || result.exists())
        return juce::Result::fail ("Folder already exists");
    return result.createDirectory();
}

juce::File PresetManager::currentFile() const
{
    const auto name = processor.state.state.getProperty (currentKey).toString();
    if (name.isEmpty()) return {};
    const auto file = library.getChildFile (name);
    return inside (file) ? file : juce::File();
}

juce::File PresetManager::lastLoadedPresetAcrossSessions() const
{
    const auto file = preset_browser_memory::recalled (library, browserSettingsName);
    return validPreset (file) ? file : juce::File {};
}

juce::File PresetManager::savedBrowserDirectory() const
{
    const auto path = processor.state.state.getProperty (folderKey).toString();
    if (path.isEmpty() || path == ".") return library;
    const auto file = library.getChildFile (path);
    return inside (file) && file.isDirectory() ? file : library;
}
void PresetManager::saveBrowserDirectory (const juce::File& folder)
{
    if (! inside (folder) || ! folder.isDirectory()) return;
    processor.state.state.setProperty (folderKey,
       folder == library ? juce::String (".") : folder.getRelativePathFrom (library), nullptr);
}
int PresetManager::savedBrowserRow() const
{
    return static_cast<int> (processor.state.state.getProperty (rowKey, 0));
}
void PresetManager::saveBrowserRow (int row)
{
    processor.state.state.setProperty (rowKey, std::max (0, row), nullptr);
}

void PresetManager::forgetCurrent()
{
    processor.state.state.removeProperty (currentKey, nullptr);
}

juce::Result PresetManager::relative (int direction, juce::String& name)
{
    const auto files = allPresets();
    if (files.empty()) return juce::Result::fail ("No Biscot1 presets found");
    const auto current = currentFile();
    auto iterator = std::find (files.begin(), files.end(), current);
    int i = iterator == files.end() ? (direction > 0 ? -1 : 0)
                                    : static_cast<int> (std::distance (files.begin(), iterator));
    const int count = static_cast<int> (files.size());
    i = (i + (direction > 0 ? 1 : -1) + count * 2) % count;
    auto result = load (files[static_cast<size_t> (i)]);
    if (result.wasOk()) name = files[static_cast<size_t> (i)].getFileNameWithoutExtension();
    return result;
}
}
