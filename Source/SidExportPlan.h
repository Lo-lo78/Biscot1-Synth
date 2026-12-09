// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "SidCaptureRegions.h"
#include "SidMultiTraceSession.h"
#include "SidSongFade.h"
#include "SidPlayerFx.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <string>
namespace biscot {
struct SidExportTrack {
 std::string positionPrefix;
 SidTraceSet traces;SidMixTraceSequence sequence;juce::File source;juce::String title;unsigned song=1;int startMs=0,endMs=0;std::int64_t pauseMs=0,introMs=0;
 std::array<float,sidPlayerParameters.size()> mix{};
 std::vector<SidCaptureMarker> slices;
 SidPlayerFx::Snapshot effects{};
 SidSongFade fade{};
};
}
