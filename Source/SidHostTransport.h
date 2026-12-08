#pragma once
namespace biscot {
// UI visibility is deliberately not an input to the host transport policy.
// Host mapping is stable: Off=0, Pause=1, Play=2 (normalized 0/.5/1).
// An active transport retains ownership even in Pause. If both request
// an idle transport in the same block, the tracker Song wins.
inline constexpr bool songHasTransportPriority(bool songActive,bool songRequested,bool sidEngaged) noexcept {
    return songActive || (!sidEngaged && songRequested);
}
enum class SidHostAction { none, stop, pause, play };
inline constexpr SidHostAction sidHostAction(int trigger, int previous,
                                            bool hostPlaying, bool hostWasPlaying,
                                            bool owned, bool manualCommand=false) noexcept {
    if (manualCommand) return SidHostAction::none;
    if (!hostPlaying)
        return hostWasPlaying && owned ? SidHostAction::stop : SidHostAction::none;
    if (trigger == previous && (hostWasPlaying || trigger == 0))
        return SidHostAction::none;
    return trigger == 2 ? SidHostAction::play : trigger == 1 ? SidHostAction::pause : SidHostAction::stop;
}
inline constexpr bool sidRenderRequested(bool panel, bool playing, bool owned,
                                         bool seeking, bool advancing) noexcept {
    return panel || playing || owned || seeking || advancing;
}
}
