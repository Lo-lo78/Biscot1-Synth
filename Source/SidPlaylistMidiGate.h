#pragma once
#include <cstdint>
namespace biscot {
// Latest mapped note wins. The serial distinguishes repeated Note Ons on the
// same key, including a retrigger while a previous tune is being prepared.
using SidMidiGateToken=std::uint64_t;
inline constexpr SidMidiGateToken sidMidiGateToken(std::uint64_t serial,int channel,int note) noexcept {
 return (serial<<12)|(std::uint64_t(channel)<<7)|std::uint64_t(note);
}
inline constexpr int sidMidiGateChannel(SidMidiGateToken token) noexcept {return int((token>>7)&31);}
inline constexpr int sidMidiGateNote(SidMidiGateToken token) noexcept {return int(token&127);}
inline constexpr bool sidMidiGateRelease(SidMidiGateToken token,int channel,int note) noexcept {
 return token!=0&&sidMidiGateChannel(token)==channel&&sidMidiGateNote(token)==note;
}
inline constexpr bool sidPlaylistAcceptsNote(bool exclusive,bool panel,bool hostRunning,int channel,int configured) noexcept {
 return (exclusive||hostRunning)?channel==configured:panel;
}
inline constexpr bool sidSynthAcceptsChannel(int mode,int channel) noexcept {
 return channel==0||(mode==2?channel>=1&&channel<=3:channel==1);
}
inline constexpr bool sidMidiGateCanStart(SidMidiGateToken requested,SidMidiGateToken ready,SidMidiGateToken started) noexcept {
 return requested!=0&&requested==ready&&requested!=started;
}
}
