/*
 * This file is part of libsidplayfp, a SID player engine.
 *
 * Copyright 2011-2025 Leandro Nini <drfiemost@users.sourceforge.net>
 * Copyright 2007-2010 Antti Lankila
 * Copyright 2004 Dag Lem <resid@nimrod.no>
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
 */

#ifndef FILTER_H
#define FILTER_H

#include "FilterModelConfig.h"
#include "Voice.h"

#include "siddefs-fp.h"

namespace reSIDfp
{

/**
 * SID filter base class
 */
class Filter
{
private:
    unsigned short* mixer;
    unsigned short* summer;
    unsigned short* resonance;
    unsigned short* volume;

    FilterModelConfig& fmc;

    /// Current filter/voice mixer setting.
    unsigned short* currentMixer = nullptr;

    /// Filter input summer setting.
    unsigned short* currentSummer = nullptr;

    /// Filter resonance value.
    unsigned short* currentResonance = nullptr;

    /// Current volume amplifier setting.
    unsigned short* currentVolume = nullptr;

protected:
    /// Filter highpass state.
    int Vhp = 0;

    /// Filter bandpass state.
    int Vbp = 0;

    /// Filter lowpass state.
    int Vlp = 0;

private:
    /// Filter external input.
    int Ve = 0;

    /// Filter cutoff frequency.
    unsigned int fc = 0;

    /// Routing to filter or outside filter
    //@{
    bool filt1 = false;
    bool filt2 = false;
    bool filt3 = false;
    bool filtE = false;
    //@}

    /// Switch voice 3 off.
    bool voice3off = false;

protected:
    /// Highpass, bandpass, and lowpass filter modes.
    //@{
    bool hp = false;
    bool bp = false;
    bool lp = false;
    //@}

private:
    /// Current volume.
    unsigned char vol = 0;

    /// Filter enabled.
    bool enabled = true;

    /// Selects which inputs to route through filter.
    unsigned char filt = 0;

private:
    inline int getNormalizedVoice(Voice& v) const
    {
        return fmc.getNormalizedVoice(v.output(), v.envelope()->output());
    }

    // If voice 3 is off we still need to clock the waveform generator
    inline int getSilentVoice(Voice& v) const
    {
        v.wave()->output();
        return 0;
    }

    // Tracker's monitor-only mute closes the analog voice amplitude, not
    // the oscillator or envelope. Keep the normal quiescent DC bias.
    inline int getMonitorMutedVoice(Voice& v) const
    {
        v.wave()->output();
        return fmc.getNormalizedVoice(0.f, 0);
    }

protected:
    /**
     * Update filter cutoff frequency.
     */
    virtual void updateCenterFrequency() = 0;

    /**
     * Update filter resonance.
     *
     * @param res the new resonance value
     */
    void updateResonance(unsigned char res) { currentResonance = resonance + (res * (1<<16)); }

    /**
     * Mixing configuration modified (offsets change)
     */
    void updateMixing();

    /**
     * Get the filter cutoff register value
     */
    inline unsigned int getFC() const { return fc; }

    virtual int solveIntegrators() = 0;

public:
    // RAM-only exact Tracker checkpoint; table pointers reference immutable
    // FilterModelConfig singleton tables, never another emulator instance.
    struct SeekState {
        int hpState,bpState,lpState,external;
        unsigned int cutoff;
        bool f1,f2,f3,fe,v3,h,b,l,en;
        unsigned char volumeValue,route;
        unsigned short *mix,*sum,*res,*amp;
    };
    SeekState saveTrackerSeekState() const noexcept {
        return {Vhp,Vbp,Vlp,Ve,fc,filt1,filt2,filt3,filtE,voice3off,hp,bp,lp,enabled,vol,filt,currentMixer,currentSummer,currentResonance,currentVolume};
    }
    void restoreTrackerSeekState(const SeekState& s) noexcept {
        Vhp=s.hpState;Vbp=s.bpState;Vlp=s.lpState;Ve=s.external;fc=s.cutoff;
        filt1=s.f1;filt2=s.f2;filt3=s.f3;filtE=s.fe;voice3off=s.v3;hp=s.h;bp=s.b;lp=s.l;enabled=s.en;vol=s.volumeValue;filt=s.route;
        currentMixer=s.mix;currentSummer=s.sum;currentResonance=s.res;currentVolume=s.amp;
    }
    Filter(FilterModelConfig& fmc);

    virtual ~Filter() = default;

    /**
     * SID clocking - 1 cycle
     *
     * @param v1 voice 1 in
     * @param v2 voice 2 in
     * @param v3 voice 3 in
     * @return filtered output, unsigned 16 bit
     */
    unsigned short clock(Voice& v1, Voice& v2, Voice& v3, unsigned monitorMute=0);

    /**
     * Enable filter.
     *
     * @param enable
     */
    void enable(bool enable);

    /**
     * SID reset.
     */
    void reset();

    /**
     * Write Frequency Cutoff Low register.
     *
     * @param fc_lo Frequency Cutoff Low-Byte
     */
    void writeFC_LO(unsigned char fc_lo);

    /**
     * Write Frequency Cutoff High register.
     *
     * @param fc_hi Frequency Cutoff High-Byte
     */
    void writeFC_HI(unsigned char fc_hi);

    /**
     * Write Resonance/Filter register.
     *
     * @param res_filt Resonance/Filter
     */
    void writeRES_FILT(unsigned char res_filt);

    /**
     * Write filter Mode/Volume register.
     *
     * @param mode_vol Filter Mode/Volume
     */
    void writeMODE_VOL(unsigned char mode_vol);

    /**
     * Apply a signal to EXT-IN
     *
     * @param input a signed 16 bit sample
     */
    void input(short input) { Ve = fmc.getNormalizedVoice(input/32768.f, 0); }
};

} // namespace reSIDfp

#if RESID_INLINING || defined(FILTER_CPP)

namespace reSIDfp
{

RESID_INLINE
unsigned short Filter::clock(Voice& voice1, Voice& voice2, Voice& voice3, unsigned monitorMute)
{
    const int V1 = (monitorMute&1u) ? getMonitorMutedVoice(voice1) : getNormalizedVoice(voice1);
    const int V2 = (monitorMute&2u) ? getMonitorMutedVoice(voice2) : getNormalizedVoice(voice2);
    // Voice 3 is silenced by voice3off if it is not routed through the filter.
    const int V3 = (filt3 || !voice3off) ? ((monitorMute&4u) ? getMonitorMutedVoice(voice3) : getNormalizedVoice(voice3)) : getSilentVoice(voice3);

    int Vsum = 0;
    int Vmix = 0;

    (filt1 ? Vsum : Vmix) += V1;
    (filt2 ? Vsum : Vmix) += V2;
    (filt3 ? Vsum : Vmix) += V3;
    (filtE ? Vsum : Vmix) += Ve;

    Vhp = currentSummer[currentResonance[Vbp] + Vlp + Vsum];

    Vmix += solveIntegrators();

    return currentVolume[currentMixer[Vmix]];
}

} // namespace reSIDfp

#endif

#endif
