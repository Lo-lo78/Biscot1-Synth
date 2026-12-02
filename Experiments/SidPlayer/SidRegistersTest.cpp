#include "SidRegisters.h"
#include <iostream>
using namespace biscot::sidexperiment;
constexpr auto sample = [] {
    RegisterImage r{};
    r[0]=0x34; r[1]=0x12; r[2]=0x56; r[3]=0xf8;
    r[4]=0xff; r[5]=0xa3; r[6]=0xc4;
    r[7]=0xff; r[8]=0xff; r[11]=0x20;
    r[14]=1; r[15]=0; r[18]=0x41;
    r[21]=0xff; r[22]=0xff; r[23]=0xa5; r[24]=0xbf;
    return decode(r);
}();
static_assert(sample.voices[0].frequencyWord == 0x1234);
static_assert(sample.voices[0].pulseWidth == 0x856);
static_assert(sample.voices[0].gate() && sample.voices[0].sync() && sample.voices[0].ring() && sample.voices[0].test());
static_assert(sample.voices[0].waveformMask() == 15);
static_assert(sample.voices[0].attack == 10 && sample.voices[0].decay == 3);
static_assert(sample.voices[0].sustain == 12 && sample.voices[0].release == 4);
static_assert(sample.voices[1].frequencyWord == 65535 && !sample.voices[1].gate());
static_assert(sample.voices[2].frequencyWord == 1 && sample.voices[2].gate());
static_assert(sample.cutoff == 2047 && sample.resonance == 10 && sample.routing == 5);
static_assert(sample.mode == 11 && sample.volume == 15 && sample.voice3Off());
static_assert(sample.voices[0].frequencyHz(16777216.0) == 4660.0);
static_assert(decode(RegisterImage{}).volume == 0);
int main() { std::cout << "SID register decoding: all compile-time checks passed\n"; }
