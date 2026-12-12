// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "PlayerPortablePaths.h"
#include <juce_cryptography/juce_cryptography.h>
#include <array>
#include <atomic>
#include <filesystem>
#include <stdexcept>

namespace biscot {
// Standalone only. No shell, PATH, registry, system installer, or external temp directory.
class PortableFfmpegInstaller final : public juce::Thread {
 static constexpr const char* packageUrl = "https://www.gyan.dev/ffmpeg/builds/ffmpeg-release-essentials.zip";
 static constexpr juce::int64 maxArchive = 512ll * 1024 * 1024;
 static constexpr juce::int64 maxExpanded = 1024ll * 1024 * 1024;
 void check() { if (threadShouldExit()) throw std::runtime_error("FFmpeg download cancelled"); }
 static void require(bool good, const char* message) { if (!good) throw std::runtime_error(message); }
 void copyStream(juce::InputStream& in, const juce::File& destination, juce::int64 limit, juce::int64 expected = -1, bool showProgress = false) {
  require(destination.getParentDirectory().createDirectory().wasOk(), "Cannot create FFmpeg directory");
  require(!destination.exists(), "Duplicate FFmpeg file");
  juce::FileOutputStream out(destination);
  require(out.openedOk(), "Cannot create FFmpeg file");
  std::array<char, 65536> buffer{};
  juce::int64 total = 0;
  for (;;) {
   check();
   const int count = in.read(buffer.data(), static_cast<int>(buffer.size()));
   if (count <= 0) break;
   total += count;
   require(total <= limit, "FFmpeg file exceeds size limit");
   require(out.write(buffer.data(), static_cast<size_t>(count)), "Cannot write FFmpeg file");
   if(showProgress&&expected>0)progress.store(int(std::min<juce::int64>(99,total*100/expected)));
  }
  out.flush();
  require(out.getStatus().wasOk() && total > 0 && (expected < 0 || total == expected), "Incomplete FFmpeg file");
 }
 void download(const juce::String& address, const juce::File& destination, juce::int64 limit, bool showProgress = false) {
  check();
  int status = 0;
  auto in = juce::URL(address).createInputStream(juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress)
       .withConnectionTimeoutMs(15000).withNumRedirectsToFollow(5).withStatusCode(&status));
  require(in != nullptr && status == 200, "FFmpeg server unavailable");
  const auto expected = in->getTotalLength();
  require(expected < 0 || expected <= limit, "FFmpeg download exceeds size limit");
  copyStream(*in, destination, limit, expected, showProgress);
 }
 void install() {
  if (portableFfmpegFile().existsAsFile()) return;
  const auto tools = biscotDataRoot().getChildFile("Tools");
  require(tools.createDirectory().wasOk(), "Cannot create Tools folder");
  const auto target = tools.getChildFile("FFmpeg");
  require(!target.exists(), "Tools/FFmpeg already exists without ffmpeg.exe; check the folder before retrying");
  const auto stage = tools.getNonexistentChildFile(".ffmpeg-download", "", false);
  require(stage.createDirectory().wasOk(), "Cannot create local FFmpeg staging directory");
  struct Cleanup { juce::File dir; ~Cleanup() { dir.deleteRecursively(); } } cleanup{stage};
  const auto archive = stage.getChildFile("ffmpeg.zip"), checksum = stage.getChildFile("ffmpeg.sha256");
  download(juce::String(packageUrl) + ".sha256", checksum, 4096);
  const auto hash = checksum.loadFileAsString().trim().substring(0, 64).toLowerCase();
  require(hash.length() == 64 && hash.containsOnly("0123456789abcdef"), "Invalid FFmpeg SHA-256 checksum");
  download(packageUrl, archive, maxArchive, true);
  progress.store(100);
  check();
  require(juce::SHA256(archive).toHexString().equalsIgnoreCase(hash), "FFmpeg SHA-256 verification failed");
  check();
  const auto extracted = stage.getChildFile("FFmpeg");
  require(extracted.createDirectory().wasOk(), "Cannot create FFmpeg folder");
  // Fixed output names: no archive path can escape the portable root. Keep all
  // three command-line programs and the upstream licensing/readme files.
  {
   juce::ZipFile zip(archive);
   require(zip.getNumEntries() > 0 && zip.getNumEntries() < 10000, "Invalid FFmpeg ZIP");
   juce::int64 expanded = 0;
   for (int i = 0; i < zip.getNumEntries(); ++i) {
    check();
    const auto* entry = zip.getEntry(i);
    if (!entry) continue;
    const auto path = entry->filename.replaceCharacter('\\', '/');
    const auto leaf = path.fromLastOccurrenceOf("/", false, false);
    juce::String relative;
    if (path.endsWithIgnoreCase("/bin/ffmpeg.exe")) relative = "bin/ffmpeg.exe";
    else if (path.endsWithIgnoreCase("/bin/ffprobe.exe")) relative = "bin/ffprobe.exe";
    else if (path.endsWithIgnoreCase("/bin/ffplay.exe")) relative = "bin/ffplay.exe";
    else if (leaf.equalsIgnoreCase("LICENSE")) relative = "LICENSE";
    else if (leaf.equalsIgnoreCase("README.txt")) relative = "README.txt";
    else continue;
    require(entry->uncompressedSize > 0 && entry->uncompressedSize <= maxExpanded - expanded, "FFmpeg ZIP exceeds extraction limit");
    expanded += entry->uncompressedSize;
    std::unique_ptr<juce::InputStream> input(zip.createStreamForEntry(i));
    require(input != nullptr, "Cannot read FFmpeg ZIP entry");
    copyStream(*input, extracted.getChildFile(relative), entry->uncompressedSize, entry->uncompressedSize);
   }
  }
  for (const char* path : {"bin/ffmpeg.exe", "bin/ffprobe.exe", "bin/ffplay.exe", "LICENSE"})
   require(extracted.getChildFile(path).existsAsFile(), "Required FFmpeg component missing from ZIP");
  require(extracted.getChildFile("Source.txt").replaceWithText(juce::String(packageUrl) + "\nSHA-256: " + hash + "\nhttps://www.gyan.dev/ffmpeg/builds/\nhttps://ffmpeg.org/\n"), "Cannot record FFmpeg source");
  check();
  // Publish only the fully verified and extracted installation. Never replace a
  // manually installed encoder or a directory created while downloading.
  if (portableFfmpegFile().existsAsFile()) return;
  require(!target.exists(), "FFmpeg destination already exists");
  std::filesystem::rename(std::filesystem::u8path(extracted.getFullPathName().toStdString()),
                          std::filesystem::u8path(target.getFullPathName().toStdString()));
 }
public:
 juce::String error;
 std::atomic<bool> completed{false};
 std::atomic<int> progress{-1};
 PortableFfmpegInstaller() : juce::Thread("Portable FFmpeg setup") {}
 ~PortableFfmpegInstaller() override { signalThreadShouldExit(); stopThread(-1); }
 void run() override { try { install(); } catch (const std::exception& e) { error = juce::String::fromUTF8(e.what()); } completed.store(true, std::memory_order_release); }
};
}
