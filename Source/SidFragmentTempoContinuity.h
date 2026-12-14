// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
namespace biscot {
// A DAW can re-chase the same held MIDI note when its tempo map is edited.
// A matched off/on at a discontinuous host block boundary is not a new
// musical gate. Never infer a continuation from a lone Note On/Off, a
// different note, a changed velocity, a pedal event or a panic command.
struct SidFragmentTempoBoundary {
 int events=0;
 bool valid=true;
 void noteOff(bool sameNote) noexcept {valid=valid&&sameNote&&events==0;++events;}
 void noteOn(bool sameNoteAndVelocity) noexcept {valid=valid&&sameNoteAndVelocity&&events==1;++events;}
 void invalidate() noexcept {valid=false;}
 bool continuation() const noexcept {return valid&&events==2;}
};
}
