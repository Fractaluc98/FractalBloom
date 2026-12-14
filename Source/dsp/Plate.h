#pragma once
// FractalBloom – compact plate reverb after Dattorro (1997, "Effect Design Part 1").
// Own implementation of the published topology.

#include <vector>
#include <cmath>
#include <algorithm>

namespace bloom
{

class DelayLine
{
public:
    void prepare (int maxSamples)
    {
        int n = 1;
        while (n < maxSamples + 2) n <<= 1;
        buf.assign ((size_t) n, 0.0f);
        mask = n - 1;
        w = 0;
    }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); }
    void push (float x) noexcept { buf[(size_t) w] = x; w = (w + 1) & mask; }
    // delay >= 1: sample written 'delay' pushes ago
    float tap (int delay) const noexcept { return buf[(size_t) ((w - delay) & mask)]; }
    float tapFrac (float delay) const noexcept
    {
        const int i = (int) delay;
        const float f = delay - (float) i;
        return tap (i) + f * (tap (i + 1) - tap (i));
    }
private:
    std::vector<float> buf;
    int mask = 0, w = 0;
};

class Allpass
{
public:
    void prepare (int len, int extra = 0) { d.prepare (len + extra + 4); length = len; }
    void clear() { d.clear(); }
    float process (float x, float g) noexcept
    {
        const float delayed = d.tap (length);
        const float v = x + g * delayed;
        d.push (v);
        return delayed - g * v;
    }
    float processMod (float x, float g, float delay) noexcept
    {
        const float delayed = d.tapFrac (delay);
        const float v = x + g * delayed;
        d.push (v);
        return delayed - g * v;
    }
    float tap (int i) const noexcept { return d.tap (i); }
    int length = 1;
private:
    DelayLine d;
};

class Plate
{
public:
    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        scale = sr / 29761.0f;
        auto S = [this] (int n) { return std::max (1, (int) std::lround ((float) n * scale)); };

        predelay.prepare (S (4000));
        in1.prepare (S (142)); in2.prepare (S (107)); in3.prepare (S (379)); in4.prepare (S (277));
        apL.prepare (S (672), S (32)); apR.prepare (S (908), S (32));
        dL1.prepare (S (4453)); dL2.prepare (S (3720));
        dR1.prepare (S (4217)); dR2.prepare (S (3163));
        ap2L.prepare (S (1800)); ap2R.prepare (S (2656));
        lenL1 = S (4453); lenL2 = S (3720); lenR1 = S (4217); lenR2 = S (3163);
        modBaseL = (float) S (672); modBaseR = (float) S (908); excursion = 12.0f * scale;

        t[0] = S (266); t[1] = S (2974); t[2] = S (1913); t[3] = S (1996); t[4] = S (1990); t[5] = S (187); t[6] = S (1066);
        t[7] = S (353); t[8] = S (3627); t[9] = S (1228); t[10] = S (2673); t[11] = S (2111); t[12] = S (335); t[13] = S (121);
        clear();
    }

    void clear()
    {
        predelay.clear(); in1.clear(); in2.clear(); in3.clear(); in4.clear();
        apL.clear(); apR.clear(); dL1.clear(); dL2.clear(); dR1.clear(); dR2.clear(); ap2L.clear(); ap2R.clear();
        bwState = dampL = dampR = 0.0f; lfoPhase = 0.0f; fbL = fbR = 0.0f;
    }

    // size01: 0 small room-like plate .. 1 long shimmering plate
    void setSize (float size01) noexcept
    {
        decay = 0.45f + 0.5f * std::clamp (size01, 0.0f, 1.0f);   // 0.45 .. 0.95
        damping = 0.45f - 0.35f * size01;                           // brighter tails when big
        predelaySamples = std::clamp (2.0f + 0.03f * sr * size01, 1.0f, (float) (4000.0f * scale - 2.0f));
    }

    void process (float inL, float inR, float& outL, float& outR) noexcept
    {
        const float x = 0.5f * (inL + inR);
        predelay.push (x);
        float s = predelay.tapFrac (predelaySamples);

        bwState += 0.9995f * (s - bwState);  // input bandwidth (nearly open)
        s = bwState;
        s = in1.process (s, 0.75f);
        s = in2.process (s, 0.75f);
        s = in3.process (s, 0.625f);
        s = in4.process (s, 0.625f);

        lfoPhase += 1.0f / sr;
        if (lfoPhase > 1.0f) lfoPhase -= 1.0f;
        const float m1 = std::sin (6.2831853f * lfoPhase) * excursion;
        const float m2 = std::cos (6.2831853f * lfoPhase) * excursion;

        // left tank
        float l = s + fbR;
        l = apL.processMod (l, -0.7f, modBaseL + m1);
        dL1.push (l);
        float l2 = dL1.tap (lenL1);
        dampL += (1.0f - damping) * (l2 - dampL);
        l2 = dampL * decay;
        l2 = ap2L.process (l2, 0.5f);
        dL2.push (l2);
        const float leftOut = dL2.tap (lenL2) * decay;

        // right tank
        float r = s + fbL;
        r = apR.processMod (r, -0.7f, modBaseR + m2);
        dR1.push (r);
        float r2 = dR1.tap (lenR1);
        dampR += (1.0f - damping) * (r2 - dampR);
        r2 = dampR * decay;
        r2 = ap2R.process (r2, 0.5f);
        dR2.push (r2);
        const float rightOut = dR2.tap (lenR2) * decay;

        fbL = leftOut;
        fbR = rightOut;

        float yl = dR1.tap (t[0]) + dR1.tap (t[1]) - ap2R.tap (t[2]) + dR2.tap (t[3]) - dL1.tap (t[4]) - ap2L.tap (t[5]) - dL2.tap (t[6]);
        float yr = dL1.tap (t[7]) + dL1.tap (t[8]) - ap2L.tap (t[9]) + dL2.tap (t[10]) - dR1.tap (t[11]) - ap2R.tap (t[12]) - dR2.tap (t[13]);
        outL = yl * 0.6f;
        outR = yr * 0.6f;
    }

private:
    float sr = 48000.0f, scale = 1.0f;
    DelayLine predelay, dL1, dL2, dR1, dR2;
    Allpass in1, in2, in3, in4, apL, apR, ap2L, ap2R;
    int lenL1 = 1, lenL2 = 1, lenR1 = 1, lenR2 = 1;
    int t[14] {};
    float modBaseL = 1, modBaseR = 1, excursion = 1;
    float decay = 0.7f, damping = 0.3f, predelaySamples = 10.0f;
    float bwState = 0, dampL = 0, dampR = 0, lfoPhase = 0, fbL = 0, fbR = 0;
};

} // namespace bloom
