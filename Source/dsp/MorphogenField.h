#pragma once
// ============================================================================
// FractalBloom – Morphogen field (harmonic-index reaction-diffusion-drift state).
//
// Adapted from "Spectral Morphogenesis" / MorphogenCore v1.1.1 by Vasily Psykovsky
// (Harmonic DAW Research, DOI 10.5281/zenodo.22665327), used under the MIT License:
//
//   MIT License
//   Copyright (c) 2026 Vasily Psykovsky
//
//   Permission is hereby granted, free of charge, to any person obtaining a copy of this software and
//   associated documentation files (the "Software"), to deal in the Software without restriction,
//   including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense,
//   and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so,
//   subject to the following conditions:
//
//   The above copyright notice and this permission notice shall be included in all copies or substantial
//   portions of the Software.
//
//   THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND. IN NO EVENT SHALL THE AUTHORS BE
//   LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY ARISING FROM THE USE OF THE SOFTWARE.
//
// Kept from the original: two-species Gray-Scott field on harmonic indices h = 1..47 with reflected
// ends, central-difference drift (GRAVITY), regime table with GROWTH/DECAY/DIFFUSE scaling, persistent
// per-sample scheduler (FLOW = 2..24 updates/ms), transient deposition into h = 1..6 with ATTACK timing,
// harmonic-selective quadrature detectors at h*f0 (20 ms integration, 0.08 relative floor, squared
// weighting, 1e-4 absolute gate), true re-initialising SEED, per-sample coefficient smoothing.
// FractalBloom additions: continuous interpolation between regimes, per-cell feed bias from the
// memory layer, injection API for MIDI notes / tempo pulses, auto-reseed helper.
// ============================================================================

#include <array>
#include <cmath>
#include <algorithm>
#include <cstdint>

namespace bloom
{

class MorphogenField
{
public:
    static constexpr int kNH = 48;              // storage 0..47, active harmonics 1..47
    static constexpr int kActive = kNH - 1;

    struct Coeffs { float F, K, Du, Dv; };

    MorphogenField() { reset(); }

    void prepare (double sampleRate)
    {
        sr = sampleRate > 1.0 ? sampleRate : 44100.0;
        lpCoef = 1.0f - std::exp (-1.0f / (0.020f * (float) sr));
        reset();
        F = 0.03f; K = 0.06f; Du = 0.16f; Dv = 0.08f;
        setDetectorBase (110.0f);
    }

    void reset()
    {
        u.fill (1.0f); v.fill (0.0f); un.fill (1.0f); vn.fill (0.0f);
        injPend = 0.0f; envIn = 0.0f; rdCounter = 0;
        for (auto& d : det) { d.c = 1.0; d.s = 0.0; d.iLP = d.qLP = d.level = 0.0f; }
    }

    // SEED: true re-initialisation with a local seed on h = 2..7 (as in the original)
    void seedField()
    {
        u.fill (1.0f); v.fill (0.0f); un.fill (1.0f); vn.fill (0.0f);
        injPend = 0.0f; rdCounter = 0;
        for (int h = 2; h <= 7; ++h) { u[(size_t) h] = 0.5f; v[(size_t) h] = 0.27f; }
    }

    // ---------------------------------------------------------------- regimes
    static constexpr int kNumRegimes = 6;
    static const char* regimeName (int i)
    {
        static const char* n[] = { "Waves", "Spots", "Coral", "Amorphous", "Frozen", "Life" };
        return n[std::clamp (i, 0, kNumRegimes - 1)];
    }

    // morph01 sweeps continuously through the six regimes of the original table
    static Coeffs regimeCoeffs (float morph01, float growth01, float decay01, float diffuse01)
    {
        static constexpr Coeffs tab[kNumRegimes] = {
            { 0.025f, 0.055f, 0.16f, 0.08f },  // Waves
            { 0.035f, 0.065f, 0.16f, 0.08f },  // Spots
            { 0.0545f,0.062f, 0.16f, 0.08f },  // Coral
            { 0.026f, 0.051f, 0.19f, 0.05f },  // Amorphous
            { 0.040f, 0.060f, 0.16f, 0.08f },  // Frozen
            { 0.030f, 0.057f, 0.16f, 0.08f }   // Life
        };
        const float x = std::clamp (morph01, 0.0f, 1.0f) * (float) (kNumRegimes - 1);
        const int i = std::min ((int) x, kNumRegimes - 2);
        const float t = x - (float) i;
        const auto& a = tab[i];
        const auto& b = tab[i + 1];
        Coeffs c;
        c.F = (a.F + t * (b.F - a.F)) * (0.55f + 0.9f * std::clamp (growth01, 0.0f, 1.0f));
        c.K = (a.K + t * (b.K - a.K)) * (0.7f + 0.6f * std::clamp (decay01, 0.0f, 1.0f));
        const float d = 0.4f + 1.4f * std::clamp (diffuse01, 0.0f, 1.0f);
        c.Du = (a.Du + t * (b.Du - a.Du)) * d;
        c.Dv = (a.Dv + t * (b.Dv - a.Dv)) * d;
        return c;
    }

    // ---------------------------------------------------------------- per-sample operation
    void setTargets (const Coeffs& c) noexcept { target = c; }
    void setFlow (float flow01) noexcept
    {
        const float rate = 2.0f + std::clamp (flow01, 0.0f, 1.0f) * 22.0f;            // updates per ms
        rdEvery = std::max (1, (int) std::lround (sr / (1000.0 * (double) rate)));
    }
    void setGravity (float g) noexcept { gdrift = std::clamp (g, -1.0f, 1.0f) * 0.30f; }
    void setInject (float x) noexcept { inject = std::clamp (x, 0.0f, 1.0f); }
    void setAttack (float a01) noexcept { attackSamp = 1.0f + std::clamp (a01, 0.0f, 1.0f) * 0.15f * (float) sr; }
    void setBias (const std::array<float, kNH>& b, float strength) noexcept { bias = b; biasStrength = strength; }

    void setDetectorBase (float f0)
    {
        if (f0 == detBase) return;
        detBase = f0;
        for (int h = 1; h < kNH; ++h)
        {
            auto& d = det[(size_t) h];
            const double df = (double) h * (double) f0;
            d.active = df > 0.0 && df < 0.475 * sr;
            if (d.active) { const double w = 6.283185307179586 * df / sr; d.rc = std::cos (w); d.rs = std::sin (w); }
            else d.iLP = d.qLP = d.level = 0.0f;
        }
    }

    // Excitation from a MIDI note or a tempo pulse: delivered like an input transient.
    void addTransient (float amount) noexcept { injPend += std::max (0.0f, amount); }

    // Process one sample of (optional) input. Returns true when the field was updated.
    bool tick (float inMono, float inAbs, bool haveInput, bool frozen) noexcept
    {
        constexpr float coeffSc = 0.006f;
        F  += (target.F  - F ) * coeffSc;
        K  += (target.K  - K ) * coeffSc;
        Du += (target.Du - Du) * coeffSc;
        Dv += (target.Dv - Dv) * coeffSc;

        if (haveInput)
        {
            envIn = 0.999f * envIn + 0.001f * inAbs;
            const bool trig = (inAbs - envIn > 0.02f);
            updateDetectors (inMono);
            if (trig && ! frozen) injPend += inject * std::min (1.0f, inAbs * 4.0f);
        }

        if (frozen) return false;

        const float deliver = injPend / attackSamp;
        injPend = std::max (0.0f, injPend - deliver);
        if (deliver > 1.0e-7f)
            for (int h = 1; h <= 6; ++h)
                v[(size_t) h] = std::min (1.2f, v[(size_t) h] + deliver * 0.35f);

        if (++rdCounter >= rdEvery)
        {
            rdCounter = 0;
            if (haveInput) depositDetectedHarmonics();
            stepField();
            return true;
        }
        return false;
    }

    // plant activator around harmonic index h (used for auto-reseed / reseed button)
    void plant (int hCentre, float amount)
    {
        for (int h = std::max (1, hCentre - 2); h <= std::min (kActive, hCentre + 2); ++h)
        {
            const float w = 1.0f - 0.3f * (float) std::abs (h - hCentre);
            v[(size_t) h] = std::min (1.2f, v[(size_t) h] + amount * w);
            u[(size_t) h] = std::max (0.0f, u[(size_t) h] - 0.5f * amount * w);
        }
    }

    float activity() const noexcept
    {
        float e = 0.0f;
        for (int h = 1; h < kNH; ++h) e += v[(size_t) h];
        return e;
    }

    const std::array<float, kNH>& getV() const noexcept { return v; }
    float detectorLevel (int h) const noexcept { return det[(size_t) h].level; }

private:
    struct Detector
    {
        double c = 1.0, s = 0.0, rc = 1.0, rs = 0.0;
        float iLP = 0.0f, qLP = 0.0f, level = 0.0f;
        bool active = false;
    };

    void updateDetectors (float x) noexcept
    {
        for (int h = 1; h < kNH; ++h)
        {
            auto& d = det[(size_t) h];
            if (! d.active) continue;
            const double nc = d.c * d.rc - d.s * d.rs;
            const double ns = d.s * d.rc + d.c * d.rs;
            d.c = nc; d.s = ns;
            if ((renorm & 4095u) == 0u)
            {
                const double q = 1.0 / std::sqrt (d.c * d.c + d.s * d.s + 1.0e-30);
                d.c *= q; d.s *= q;
            }
            d.iLP += (x * (float) d.c - d.iLP) * lpCoef;
            d.qLP += (x * (float) d.s - d.qLP) * lpCoef;
            d.level = 2.0f * std::sqrt (d.iLP * d.iLP + d.qLP * d.qLP);
        }
        ++renorm;
    }

    void depositDetectedHarmonics() noexcept
    {
        float maxLevel = 1.0e-6f;
        for (int h = 1; h < kNH; ++h)
            if (det[(size_t) h].active) maxLevel = std::max (maxLevel, det[(size_t) h].level);
        if (maxLevel < 1.0e-4f) return;   // absolute activity gate
        const float amount = inject * 0.018f;
        for (int h = 1; h < kNH; ++h)
        {
            const auto& d = det[(size_t) h];
            if (! d.active) continue;
            const float rel = std::clamp (d.level / maxLevel, 0.0f, 1.0f);
            if (rel > 0.08f) v[(size_t) h] = std::min (1.2f, v[(size_t) h] + amount * rel * rel);
        }
    }

    void stepField() noexcept
    {
        for (int h = 1; h < kNH; ++h)
        {
            const int l = h > 1 ? h - 1 : 1;
            const int r = h < kNH - 1 ? h + 1 : kNH - 1;
            const float lapU = u[(size_t) l] - 2.0f * u[(size_t) h] + u[(size_t) r];
            const float lapV = v[(size_t) l] - 2.0f * v[(size_t) h] + v[(size_t) r];
            const float gradV = 0.5f * (v[(size_t) r] - v[(size_t) l]);
            const float drift = -gdrift * gradV;
            const float uvv = u[(size_t) h] * v[(size_t) h] * v[(size_t) h];
            const float Fh = F * (1.0f + biasStrength * bias[(size_t) h]);
            un[(size_t) h] = std::clamp (u[(size_t) h] + Du * lapU - uvv + Fh * (1.0f - u[(size_t) h]), 0.0f, 2.0f);
            vn[(size_t) h] = std::clamp (v[(size_t) h] + Dv * lapV + drift + uvv - (Fh + K) * v[(size_t) h], 0.0f, 2.0f);
        }
        un[0] = u[0];
        vn[0] = v[0];
        u.swap (un);
        v.swap (vn);
    }

    double sr = 44100.0;
    std::array<float, kNH> u {}, v {}, un {}, vn {}, bias {};
    std::array<Detector, kNH> det {};
    Coeffs target { 0.03f, 0.06f, 0.16f, 0.08f };
    float F = 0.03f, K = 0.06f, Du = 0.16f, Dv = 0.08f;
    float gdrift = 0.0f, inject = 0.6f, attackSamp = 1.0f, biasStrength = 0.0f;
    float envIn = 0.0f, injPend = 0.0f, lpCoef = 0.001f, detBase = -1.0f;
    int rdCounter = 0, rdEvery = 4;
    unsigned renorm = 0;
};

} // namespace bloom
