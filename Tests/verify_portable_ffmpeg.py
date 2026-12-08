"""Source wiring regression, not a network or Windows runtime test."""
from pathlib import Path
root = Path(__file__).resolve().parents[1]
def read(p): return (root / p).read_text(encoding='utf-8')
installer = read('Source/PortableFfmpegInstaller.h')
app = read('Source/PortablePlayerMain.cpp')
paths = read('Source/PlayerPortablePaths.h')
export = read('Source/SidWavExport.h')
cmake = read('CMakeLists.txt')
assert 'https://www.gyan.dev/ffmpeg/builds/ffmpeg-release-essentials.zip' in installer
assert 'if (portableFfmpegFile().existsAsFile()) return;' in installer
assert 'withConnectionTimeoutMs(15000)' in installer and 'status == 200' in installer
assert installer.index('download(juce::String(packageUrl) + ".sha256"') < installer.index('download(packageUrl, archive') < installer.index('juce::SHA256(archive)') < installer.index('juce::ZipFile zip(archive)') < installer.index('std::filesystem::rename')
assert 'tools.getNonexistentChildFile' in installer and 'dir.deleteRecursively()' in installer
assert 'extracted.getChildFile(relative)' in installer and 'extracted.getChildFile(path).existsAsFile()' in installer
assert 'bin/ffmpeg.exe' in installer and 'bin/ffprobe.exe' in installer and 'bin/ffplay.exe' in installer and 'LICENSE' in installer
assert 'getChildFile(entry->filename)' not in installer and 'uncompressTo(' not in installer
assert 'getSpecialLocation' not in installer and 'ChildProcess' not in installer
assert 'ffmpegSetup->startThread()' in app and 'content->startFfmpegSetup()' in app and 'completed.load(std::memory_order_acquire)' in app
assert 'portableFfmpegFile()' in paths and 'FFmpeg/bin/ffmpeg.exe' in paths
assert '#if defined(BISCOT_PORTABLE_PLAYER)\n  auto exe=portableFfmpegFile()' in export
assert 'BISCOT_FFMPEG' in export and 'return "ffmpeg.exe"' in export
assert 'juce::juce_cryptography' in cmake.split('juce_add_gui_app(Biscot1Player', 1)[1]
assert 'verify_portable_ffmpeg.py' in read('.github/workflows/build-windows.yml')
print('OK portable FFmpeg bootstrap source wiring (Windows/network runtime not tested)')
