/*
 * This file is part of libsidplayfp, a SID player engine.
 *
 * Copyright 2014 Leandro Nini <drfiemost@users.sourceforge.net>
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

#include "Integrator6581.h"

#include <cstdint>
#include <algorithm>

#ifdef SLOPE_FACTOR
#  include <cmath>
#  include "sidcxx11.h"
#endif

namespace reSIDfp
{

int Integrator6581::solve(int vi) const
{
    // Biscot's drive control can exceed normal voice voltage. Keep the
    // transistor and capacitor in their valid voltage domain at the rails.
    const unsigned int Vgst = vx < nVddt ? nVddt - vx : 0;
    const unsigned int Vgdt = vi < nVddt ? nVddt - vi : 0;

    const unsigned int Vgst_2 = Vgst * Vgst;
    const unsigned int Vgdt_2 = Vgdt * Vgdt;

    // "Snake" current, scaled by (1/m)*2^13*m*2^16*m*2^16*2^-15 = m*2^30
    const bool defaultRange = fmc.biscotDefaultRange();
    const auto snakeFactor = defaultRange ? fmc.biscotDefaultSnakeFactor() : fmc.getNormalizedCurrentFactor<13>(wlSnake);
    const auto n_I_snake = std::int64_t(snakeFactor) * ((std::int64_t(Vgst_2) - Vgdt_2) >> 15);

    // VCR gate voltage.       // Scaled by m*2^16
    // Vg = Vddt - sqrt(((Vddt - Vw)^2 + Vgdt^2)/2)
    const int nVg = static_cast<int>(fmc.getVcr_nVg((nVddt_Vw_2 + (Vgdt_2 >> 1)) >> 16));
#ifdef SLOPE_FACTOR
    const double nVp = static_cast<double>(nVg - nVt) / n; // Pinch-off voltage
    const int kVgt = static_cast<int>(nVp + 0.5) - nVmin;
#else
    const int kVgt = (nVg - nVt) - nVmin;
#endif

    // VCR voltages for EKV model table lookup.
    const int kVgt_Vs = std::clamp((kVgt - vx) - INT16_MIN, 0, int(UINT16_MAX));
    const int kVgt_Vd = std::clamp((kVgt - vi) - INT16_MIN, 0, int(UINT16_MAX));

    // VCR current, scaled by m*2^15*2^15 = m*2^30
    const auto* terms = fmc.biscotDefaultVcrIds();
    const unsigned int If = static_cast<unsigned int>(defaultRange ? terms[kVgt_Vs] : fmc.getVcr_n_Ids_term(kVgt_Vs)) << 15;
    const unsigned int Ir = static_cast<unsigned int>(defaultRange ? terms[kVgt_Vd] : fmc.getVcr_n_Ids_term(kVgt_Vd)) << 15;
#ifdef SLOPE_FACTOR
    const double iVcr = static_cast<double>(If - Ir);
    const int n_I_vcr = static_cast<int>(iVcr * n);
#else
    const auto n_I_vcr = std::int64_t(If) - Ir;
#endif

#ifdef SLOPE_FACTOR
    // estimate new slope factor based on gate voltage
    constexpr double gamma = 1.0;   // body effect factor
    constexpr double phi = 0.8;     // bulk Fermi potential
    const double Vp = nVp / fmc.getN16();
    n = 1. + (gamma / (2. * std::sqrt(Vp + phi + 4. * fmc.getUt())));
    assert((n > 1.2) && (n < 1.8));
#endif

    // Change in capacitor charge.
    vc = int(std::clamp(std::int64_t(vc)+n_I_snake+n_I_vcr, -std::int64_t(1<<30), std::int64_t((1<<30)-1)));

    // vx = g(vc)
    const int tmp = (vc >> 15) - INT16_MIN;
    assert(tmp <= UINT16_MAX);
    vx = fmc.getOpampRev(tmp);

    // Return vo.
    return vx - (vc >> 14);
}

} // namespace reSIDfp
