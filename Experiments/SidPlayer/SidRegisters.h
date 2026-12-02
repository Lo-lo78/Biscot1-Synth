// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <array>
#include <cstdint>

namespace biscot::sidexperiment {
using RegisterImage = std::array<std::uint8_t, 32>;
struct VoiceRegisters {
    std::uint16_t frequencyWord{}, pulseWidth{};
    std::uint8_t control{}, attack{}, decay{}, sustain{}, release{};
    constexpr bool gate() const { return (control & 1u) != 0; }
    constexpr bool sync() const { return (control & 2u) != 0; }
    constexpr bool ring() const { return (control & 4u) != 0; }
    constexpr bool test() const { return (control & 8u) != 0; }
    constexpr unsigned waveformMask() const { return control >> 4; }
    constexpr double frequencyHz(double clockHz) const { return frequencyWord * clockHz / 16777216.0; }
    constexpr double dutyFraction() const { return pulseWidth / 4096.0; }
};
struct SidRegisters {
    std::array<VoiceRegisters, 3> voices{};
    std::uint16_t cutoff{};
    std::uint8_t resonance{}, routing{}, mode{}, volume{};
    constexpr bool voice3Off() const { return (mode & 8u) != 0; }
};
constexpr SidRegisters decode(const RegisterImage& r) {
    SidRegisters s{};
    for (unsigned v = 0; v < 3; ++v) {
        const auto i = v * 7;
        s.voices[v] = {
            static_cast<std::uint16_t>(r[i] | (r[i+1] << 8)),
            static_cast<std::uint16_t>(r[i+2] | ((r[i+3] & 15u) << 8)),
            r[i+4], static_cast<std::uint8_t>(r[i+5] >> 4),
            static_cast<std::uint8_t>(r[i+5] & 15u),
            static_cast<std::uint8_t>(r[i+6] >> 4),
            static_cast<std::uint8_t>(r[i+6] & 15u)
        };
    }
    s.cutoff = static_cast<std::uint16_t>((r[21] & 7u) | (r[22] << 3));
    s.resonance = r[23] >> 4; s.routing = r[23] & 15u;
    s.mode = r[24] >> 4; s.volume = r[24] & 15u;
    return s;
}
// Raw events for the future exact write tap, not reconstructed from snapshots.
struct RegisterWrite {
    std::uint64_t cycle{};
    std::uint8_t chip{}, address{}, value{};
};
} // namespace biscot::sidexperiment
