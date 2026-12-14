#pragma once
// FractalBloom – 1D Gray-Scott reaction-diffusion field over harmonic index.
// Cell i of the field drives the amplitude of partial i.
// Own implementation (Pearson 1993 / Gray-Scott model), no third-party code.

#include <array>
#include <cmath>
#include <cstdint>
#include <algorithm>

namespace bloom
{

class GrayScottField
{
public:
    static constexpr int N = 128;

    GrayScottField() { reset(); }

    void reset()
    {
        u.fill (1.0f);
        v.fill (0.0f);
        driftPhase = 0.0f;
        seed (0.45f, 4.0f, 0.6f);
    }

    // --- parameters (set from the control thread before step()) ---
    // feed / kill are the raw Gray-Scott F and k.
    void setFeedKill (float F, float k) noexcept { feed = F; kill = k; }
    // 0.25 .. 2: scales both diffusion constants (pattern width)
    void setDiffusion (float d) noexcept { diffScale = std::clamp (d, 0.25f, 2.0f); }
    // 0..1: slow spatial modulation of feed -> keeps the pattern moving
    void setDrift (float d) noexcept { drift = std::clamp (d, 0.0f, 1.0f); }
    // 0..~0.05 cells per step: the pattern slowly sinks towards low partials
    void setGravity (float g) noexcept { gravity = std::clamp (g, 0.0f, 0.2f); }
    // per-cell feed bias (-1..1), written by the memory layer
    void setBias (const std::array<float, N>& b, float strength) noexcept { bias = b; biasStrength = strength; }

    // add activator directly (input inscription), values 0..1 per cell
    void inject (const std::array<float, N>& amount, float gain) noexcept
    {
        for (int i = 0; i < N; ++i)
        {
            const float g = amount[(size_t) i] * gain;
            if (g <= 0.0f) continue;
            v[(size_t) i] = std::min (1.0f, v[(size_t) i] + g);
            u[(size_t) i] = std::max (0.0f, u[(size_t) i] - 0.5f * g);
        }
    }

    // Inject activator v around a position (0..1 over the harmonic axis).
    void seed (float pos01, float widthCells, float amount) noexcept
    {
        const float c = std::clamp (pos01, 0.0f, 1.0f) * (float) (N - 1);
        const float w = std::max (1.0f, widthCells);
        for (int i = 0; i < N; ++i)
        {
            const float d = ((float) i - c) / w;
            const float g = std::exp (-0.5f * d * d) * amount;
            if (g < 1.0e-4f) continue;
            v[(size_t) i] = std::min (1.0f, v[(size_t) i] + g * 0.5f);
            u[(size_t) i] = std::max (0.0f, u[(size_t) i] - g * 0.5f);
        }
    }

    // Advance the simulation by n explicit Euler steps (dt = 1, stable for D <= 0.5).
    void step (int n) noexcept
    {
        const float Du = 0.2f * diffScale;
        const float Dv = 0.1f * diffScale;
        for (int s = 0; s < n; ++s)
        {
            driftPhase += 8.0e-5f * (0.2f + drift);
            if (driftPhase > 1.0f) driftPhase -= 1.0f;
            driftPhase2 -= 5.3e-5f * (0.2f + drift);
            if (driftPhase2 < 0.0f) driftPhase2 += 1.0f;
            const float dAmt = 0.45f * drift;

            for (int i = 0; i < N; ++i)
            {
                const int a = i > 0 ? i - 1 : 1;          // reflective boundaries
                const int b = i < N - 1 ? i + 1 : N - 2;
                const float ui = u[(size_t) i], vi = v[(size_t) i];
                const float lu = u[(size_t) a] + u[(size_t) b] - 2.0f * ui;
                const float lv = v[(size_t) a] + v[(size_t) b] - 2.0f * vi;
                const float x = (float) i / (float) N;
                const float Fi = feed * (1.0f + dAmt * (0.65f * sinTable (x * 1.5f + driftPhase) + 0.35f * sinTable (x * 3.7f + driftPhase2))
                                              + biasStrength * bias[(size_t) i]);
                const float r = ui * vi * vi;
                // gravity: upwind advection towards lower partial indices
                const int up = i < N - 1 ? i + 1 : i;
                const float gu = gravity * (u[(size_t) up] - ui);
                const float gv = gravity * (v[(size_t) up] - vi);
                nu[(size_t) i] = ui + Du * lu - r + Fi * (1.0f - ui) + gu;
                nv[(size_t) i] = vi + Dv * lv + r - (Fi + kill) * vi + gv;
            }
            u.swap (nu);
            v.swap (nv);
        }

        // keep values sane (denormals / numeric blow-up protection)
        float sum = 0.0f;
        for (int i = 0; i < N; ++i)
        {
            float& vi = v[(size_t) i];
            if (! (vi >= 0.0f)) vi = 0.0f;           // also catches NaN
            vi = std::min (vi, 1.0f);
            float& ui = u[(size_t) i];
            if (! (ui >= 0.0f)) ui = 0.0f;
            ui = std::min (ui, 1.0f);
            if (vi < 1.0e-12f) vi = 0.0f;
            sum += vi;
        }
        activity = sum / (float) N;
    }

    // If the pattern died out, plant a few new random spots.
    // Returns true when it re-seeded.
    bool autoReseed (float threshold = 0.004f) noexcept
    {
        if (activity >= threshold) return false;
        const int spots = 2 + (int) (rand01() * 3.0f);
        for (int s = 0; s < spots; ++s)
            seed (0.05f + 0.9f * rand01(), 2.0f + 3.0f * rand01(), 0.7f);
        return true;
    }

    float getActivity() const noexcept { return activity; }
    const std::array<float, N>& getV() const noexcept { return v; }

private:
    static float sinTable (float phase01) noexcept
    {
        return std::sin (6.28318530718f * phase01);
    }

    float rand01() noexcept
    {
        rngState = rngState * 1664525u + 1013904223u;
        return (float) (rngState >> 8) * (1.0f / 16777216.0f);
    }

    std::array<float, N> u {}, v {}, nu {}, nv {};
    std::array<float, N> bias {};
    float feed = 0.03f, kill = 0.058f, diffScale = 1.0f, drift = 0.3f, gravity = 0.0f, biasStrength = 0.0f;
    float driftPhase = 0.0f, driftPhase2 = 0.5f, activity = 0.0f;
    uint32_t rngState = 0x1234567u;
};

} // namespace bloom
