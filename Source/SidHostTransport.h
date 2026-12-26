#pragma once
namespace biscot {
enum class DawTransportTarget { synth=0, player=1, tracker=2 };
inline constexpr DawTransportTarget dawTransportTarget(int raw) noexcept {
 return raw==1?DawTransportTarget::player:raw==2?DawTransportTarget::tracker:DawTransportTarget::synth;
}
struct DawTransportRoute {
 bool playerHost=false, trackerHost=false, nativeTrackerHost=false;
 // A selected workspace owns DAW playback; stopped host leaves local
 // transports available. Native tracker is independently prepared.
 bool allowLocalPlayer=true,allowLocalTracker=true;
};
inline constexpr DawTransportRoute dawTransportRoute(DawTransportTarget target,bool running,bool nativeProject,bool portable=false) noexcept {
 if(portable||!running)return {};
 return {target==DawTransportTarget::player,target==DawTransportTarget::tracker,
         target==DawTransportTarget::tracker&&nativeProject,
         target==DawTransportTarget::player,target==DawTransportTarget::tracker};
}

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
// Selected Player starts at a host Play edge even if its old automation
// parameter was Off. Explicit Pause and subsequent envelope edges still work.
inline constexpr SidHostAction sidDawHostAction(int trigger,int previous,bool hostPlaying,bool hostWasPlaying,bool owned,bool manualCommand=false) noexcept {
 if(manualCommand)return SidHostAction::none;
 if(hostPlaying&&!hostWasPlaying)return trigger==1?SidHostAction::pause:SidHostAction::play;
 return sidHostAction(trigger,previous,hostPlaying,hostWasPlaying,owned);
}
inline constexpr bool sidRenderRequested(bool panel, bool playing, bool owned,
                                         bool seeking, bool advancing) noexcept {
    return panel || playing || owned || seeking || advancing;
}
}
