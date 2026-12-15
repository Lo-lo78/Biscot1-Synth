from pathlib import Path
r = Path(__file__).resolve().parents[1] / 'Source'
s = (r / 'PluginProcessor.cpp').read_text(encoding='utf-8')
follow = s.split('void BiscotProcessor::followNativeTrackerStep(',1)[1].split('juce::String BiscotProcessor::nativeTrackerMonitor(',1)[0]
assert 'seekNativeTracker(' not in follow
assert 'startNativeTracker(' not in follow
assert 'haltNativeTrackerPlayback()' in follow and 'nativeTrackerCursorRow=step' in follow
assert 'nativeTrackerAnchorSeconds=-1.' in follow
stop = s.split('void BiscotProcessor::haltNativeTrackerPlayback(',1)[1].split('void BiscotProcessor::stopNativeTracker(',1)[0]
assert 'nativeTrackerRunRequested.store(false' in stop and 'nativeTrackerSession.exchange({}' in stop
play = s.split('juce::String BiscotProcessor::toggleNativeTracker(',1)[1].split('juce::String BiscotProcessor::seekNativeTracker(',1)[0]
assert 'if(!pauseOnly){haltNativeTrackerPlayback();return {};}' in play
assert 'seekNativeTracker(pattern,0.,false,-1,lane,true)' in play
assert 'native->micro||nativeTrackerRunRequested.load' in s
for name in ('TrackerPatternPanel.cpp','TrackerSongPanel.cpp'):
    panel = (r/name).read_text(encoding='utf-8')
    assert 'if(moved)processor.followNativeTrackerStep(' in panel
print('C64 cursor movement, independent audition and manual Play/Stop wiring passed')
