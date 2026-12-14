#pragma once
// FractalBloom – analyses the audio input onto the harmonic axis (WRITE).
// Radix-2 FFT (own implementation), Hann window, hop 512.

#include <array>
#include <vector>
#include <complex>
#include <cmath>
#include <algorithm>

namespace bloom
{

class InputAnalyser
{
public:
    static constexpr int kFft = 2048;
    static constexpr int kHop = 512;
    static constexpr int kCells = 128;

    InputAnalyser()
    {
        for (int i = 0; i < kFft; ++i)
            window[(size_t) i] = 0.5f - 0.5f * std::cos (6.2831853f * (float) i / (float) kFft);
        buf.assign ((size_t) kFft, std::complex<float> (0.0f, 0.0f));
    }

    void reset() { ring.fill (0.0f); pos = 0; hopCount = 0; ready = false; mags.fill (0.0f); }

    // push one mono sample; returns true when a new frame was analysed
    bool push (float x) noexcept
    {
        ring[(size_t) pos] = x;
        pos = (pos + 1) & (kFft - 1);
        if (++hopCount < kHop) return false;
        hopCount = 0;
        analyse();
        return true;
    }

    // magnitudes of the spectrum sampled at f0 * ratio[i] for the given partials,
    // normalised to the loudest partial (0..1). Returns false if the input is silent.
    bool sampleHarmonics (float f0, const float* ratios, int numPartials, float sampleRate,
                          std::array<float, kCells>& out) const noexcept
    {
        out.fill (0.0f);
        float maxMag = 0.0f;
        for (int i = 0; i < numPartials && i < kCells; ++i)
        {
            const float bin = f0 * ratios[i] * (float) kFft / sampleRate;
            if (bin >= (float) (kFft / 2 - 2)) break;
            const int b = (int) bin;
            float m = 0.0f;
            for (int k = std::max (1, b - 1); k <= b + 2; ++k) m = std::max (m, mags[(size_t) k]);
            out[(size_t) i] = m;
            maxMag = std::max (maxMag, m);
        }
        if (maxMag < silenceMag) { out.fill (0.0f); return false; }
        for (int i = 0; i < kCells; ++i)
        {
            float v = out[(size_t) i] / maxMag;
            v = std::max (0.0f, (v - 0.08f) / 0.92f);   // ignore the noise floor
            out[(size_t) i] = v * v;
        }
        return true;
    }

private:
    void analyse() noexcept
    {
        for (int i = 0; i < kFft; ++i)
            buf[(size_t) i] = { ring[(size_t) ((pos + i) & (kFft - 1))] * window[(size_t) i], 0.0f };
        fft (buf);
        for (int k = 0; k < kFft / 2; ++k) mags[(size_t) k] = std::abs (buf[(size_t) k]);
        ready = true;
    }

    static void fft (std::vector<std::complex<float>>& a) noexcept
    {
        const int n = (int) a.size();
        for (int i = 1, j = 0; i < n; ++i)
        {
            int bit = n >> 1;
            for (; j & bit; bit >>= 1) j ^= bit;
            j ^= bit;
            if (i < j) std::swap (a[(size_t) i], a[(size_t) j]);
        }
        for (int len = 2; len <= n; len <<= 1)
        {
            const float ang = -6.28318530718f / (float) len;
            const std::complex<float> wl (std::cos (ang), std::sin (ang));
            for (int i = 0; i < n; i += len)
            {
                std::complex<float> w (1.0f, 0.0f);
                for (int j = 0; j < len / 2; ++j)
                {
                    const auto u = a[(size_t) (i + j)];
                    const auto v = a[(size_t) (i + j + len / 2)] * w;
                    a[(size_t) (i + j)] = u + v;
                    a[(size_t) (i + j + len / 2)] = u - v;
                    w *= wl;
                }
            }
        }
    }

    std::array<float, kFft> ring {}, window {};
    std::array<float, kFft / 2> mags {};
    std::vector<std::complex<float>> buf;
    int pos = 0, hopCount = 0;
    bool ready = false;
    static constexpr float silenceMag = 0.5f;   // ~ -66 dBFS sine with this window/size
};

} // namespace bloom
