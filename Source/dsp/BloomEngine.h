#pragma once
// FractalBloom – complete synth engine (no JUCE dependency).
//
//  MIDI / audio input
//        |                         MEMORY (slow, persistent)
//        |  WRITE  ---------------->  memory layer  ---- bias ----+
//        v                              ^   (chemistry writes)    |
//  Gray-Scott field over harmonic index -+  <--------------------+
//        |  (MORPH, GROWTH, SPEED, DIFFUSION, DRIFT, GRAVITY)
//        v
//  additive partial bank per voice (TILT, BOND, BUZZ, UNISON, WIDTH, NOISE)
//        v
//  DRIVE -> PLATE -> MAIN -> safety soft-clip

#include "GrayScottField.h"
#include "MorphogenField.h"
#include "InputAnalyser.h"
#include "Params.h"
#include "Plate.h"

#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <algorithm>

namespace bloom
{

// ------------------------------------------------------------------ ADSR
class Adsr
{
public:
    void setSampleRate (float s) { sr = s; }
    void set (float a, float d, float s, float r)
    {
        atkInc = 1.0f / std::max (1.0f, a * sr);
        decCoef = std::exp (-1.0f / std::max (1.0f, d * sr * 0.25f));
        sus = s;
        relCoef = std::exp (-1.0f / std::max (1.0f, r * sr * 0.25f));
    }
    void noteOn() { stage = Attack; }
    void noteOff() { if (stage != Idle) stage = Release; }
    void kill() { stage = Idle; value = 0.0f; }
    bool active() const { return stage != Idle; }
    bool releasing() const { return stage == Release; }

    float next() noexcept
    {
        switch (stage)
        {
            case Attack:
                value += atkInc;
                if (value >= 1.0f) { value = 1.0f; stage = Decay; }
                break;
            case Decay:
                value = sus + (value - sus) * decCoef;
                break;
            case Release:
                value *= relCoef;
                if (value < 1.0e-4f) { value = 0.0f; stage = Idle; }
                break;
            case Idle: default: break;
        }
        return value;
    }
    float current() const { return value; }

private:
    enum Stage { Idle, Attack, Decay, Release };
    Stage stage = Idle;
    float sr = 48000.0f, value = 0.0f, atkInc = 0.01f, decCoef = 0.99f, sus = 0.8f, relCoef = 0.99f;
};

// ------------------------------------------------------------------ LFO
class Lfo
{
public:
    float valueAt (double phase01, int shape) noexcept   // bipolar -1..1
    {
        const float p = (float) (phase01 - std::floor (phase01));
        switch (shape)
        {
            case 0: return std::sin (6.2831853f * p);
            case 1: return 1.0f - 4.0f * std::abs (p - 0.5f);
            case 2: return 2.0f * p - 1.0f;
            case 3: return p < 0.5f ? 1.0f : -1.0f;
            case 4:
            {
                const long long cycle = (long long) std::floor (phase01);
                if (cycle != lastCycle) { lastCycle = cycle; held = rand11(); }
                return held;
            }
            default: return 0.0f;
        }
    }
    double phase = 0.0;
private:
    float rand11() { rng = rng * 1664525u + 1013904223u; return (float) (rng >> 8) * (2.0f / 16777216.0f) - 1.0f; }
    long long lastCycle = -1;
    float held = 0.0f;
    uint32_t rng = 0xBEEFu;
};

// ------------------------------------------------------------------ Engine
class BloomEngine
{
public:
    static constexpr int kVoices = 8;
    static constexpr int kN = GrayScottField::N;
    static constexpr int kMaxPartials = kN;
    static constexpr int kMaxUnison = 3;
    static constexpr int kBlock = 32;          // control-rate block
    static constexpr int kAudioVoiceNote = -100;

    // ---- thread-safe inputs (written by UI / host thread) ----
    std::array<std::atomic<float>, NumParams> base;                       // normalised 0..1
    std::array<std::array<std::atomic<float>, NumParams>, 2> modDepth;    // -1..1 per LFO and target

    // ---- outputs for the UI ----
    std::array<std::atomic<float>, kN> fieldSnapshot, memorySnapshot;
    std::array<std::atomic<float>, 2> lfoOut;
    std::array<std::atomic<float>, NumParams> modulated;                  // final normalised values
    std::atomic<float> outLevel { 0.0f }, inLevel { 0.0f };
    std::atomic<int> seedRequest { 0 }, clearRequest { 0 };
    std::atomic<int> snapshotCount { MorphogenField::kActive };   // cells used in fieldSnapshot

    BloomEngine()
    {
        for (int p = 0; p < NumParams; ++p)
        {
            base[(size_t) p].store (paramInfo (p).def01);
            modulated[(size_t) p].store (paramInfo (p).def01);
            modDepth[0][(size_t) p].store (0.0f);
            modDepth[1][(size_t) p].store (0.0f);
        }
        for (int i = 0; i < kN; ++i) { fieldSnapshot[(size_t) i].store (0.0f); memorySnapshot[(size_t) i].store (0.0f); }
        lfoOut[0].store (0.0f); lfoOut[1].store (0.0f);
    }

    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        for (auto& v : voices) { v.env.setSampleRate (sr); v.env.kill(); v.note = -1; }
        plate.prepare (sampleRate);
        field.reset();
        mfield.prepare (sampleRate);
        mfield.seedField();
        mAmp.fill (0.0f); mCoef.fill (0.0f);
        lastPulse = 0; pulseArmed = false; freePpq = 0.0; reseedHold = 0;
        memory.fill (0.0f);
        analyser.reset();
        stepAccum = 0.0;
        blockPos = kBlock;
        inEnvFast = inEnvSlow = 0.0f;
        audioGateHold = 0;
        initialised = false;
        updateControl (0.0);
    }

    void allNotesOff() { for (auto& v : voices) v.env.noteOff(); }

    void noteOn (int note, float velocity)
    {
        Voice& v = allocateVoice();
        startVoice (v, note, velocity);
        lastNoteHz = noteToHz (note);

        // every note plants a seed into the field
        const float seedAmt = cur (pSeed);
        if (morphMode)
        {
            // Morphogen: a note acts like an input transient, delivered into h = 1..6 with ONSET timing
            if (seedAmt > 0.001f) mfield.addTransient (seedAmt * (0.3f + 0.7f * velocity) * 0.8f);
        }
        else if (seedAmt > 0.001f)
        {
            const float pos = 0.03f + 0.28f * hashRand (++seedCounter * 2654435761u);
            field.seed (pos, 2.0f + 3.0f * seedAmt, (0.25f + 0.75f * velocity) * seedAmt);
        }
    }

    void noteOff (int note)
    {
        for (auto& v : voices)
            if (v.note == note && v.env.active() && ! v.env.releasing())
                v.env.noteOff();
    }

    void setPitchBend (float semis) { bendSemis = semis; }

    void setTransport (double bpm, bool playing, double ppq)
    {
        hostBpm = bpm > 1.0 ? bpm : 120.0;
        if (playing && (! hostPlaying || std::abs (ppq - hostPpq) > 0.01)) hostPpq = ppq;  // follow host jumps
        hostPlaying = playing;
    }

    // Render n samples. inL/inR may be null (no audio input).
    void render (float* outL, float* outR, const float* inL, const float* inR, int n)
    {
        double ppq = hostPpq;
        const double ppqPerSample = hostBpm / (60.0 * (double) sr);
        float peak = 0.0f, inPeak = 0.0f;

        for (int s = 0; s < n; ++s)
        {
            if (blockPos >= kBlock)
            {
                updateControl (ppq);
                blockPos = 0;
            }

            // --- audio input: follower + analyser (WRITE)
            float xm = 0.0f, xa = 0.0f;
            if (inL != nullptr)
            {
                const float xl = inL[s], xr = inR != nullptr ? inR[s] : xl;
                xm = 0.5f * (xl + xr);
                xa = 0.5f * (std::abs (xl) + std::abs (xr));
                const float x = std::abs (xm);
                inPeak = std::max (inPeak, x);
                inEnvFast += (x > inEnvFast ? 0.05f : 0.002f) * (x - inEnvFast);
                inEnvSlow += 0.0002f * (x - inEnvSlow);
                if (! morphMode && analyser.push (xm)) pendingAnalysis = true;
            }

            // --- Morphogen: per-sample field scheduler + bounded-coefficient read-out
            if (morphMode)
            {
                mfield.tick (xm, xa, inL != nullptr, frozenNow);
                const auto& MV = mfield.getV();
                float sq = 1.0e-6f;
                for (int i = 0; i < MorphogenField::kActive; ++i)
                {
                    const float target = MV[(size_t) (i + 1)];
                    float& a = mAmp[(size_t) i];
                    a += (target - a) * (target >= a ? 0.006f : ringRel);
                    sq += a * a;
                }
                const float inv = 0.5f / std::sqrt (sq);
                for (int i = 0; i < MorphogenField::kActive; ++i)
                    mCoef[(size_t) i] = mAmp[(size_t) i] < 1.0e-6f ? 0.0f : mAmp[(size_t) i] * inv * tiltGain[(size_t) i];
            }

            float l = 0.0f, r = 0.0f;
            for (auto& v : voices)
                if (v.env.active())
                    v.renderSample (l, r, blockPos, *this);

            if (driveGain > 1.001f)
            {
                l = std::tanh (l * driveGain) * driveMakeup;
                r = std::tanh (r * driveGain) * driveMakeup;
            }

            if (reverbMix > 0.0005f || reverbTail > 0)
            {
                float wl = 0.0f, wr = 0.0f;
                plate.process (l, r, wl, wr);
                const float dry = std::cos (reverbMix * 1.5707963f);
                const float wet = std::sin (reverbMix * 1.5707963f);
                l = l * dry + wl * wet;
                r = r * dry + wr * wet;
                if (reverbMix <= 0.0005f && reverbTail > 0) --reverbTail;
            }

            l = dcBlock (l, dcxL, dcyL) * masterGain;
            r = dcBlock (r, dcxR, dcyR) * masterGain;
            l = softClip (l);
            r = softClip (r);

            outL[s] = l;
            outR[s] = r;
            peak = std::max (peak, std::max (std::abs (l), std::abs (r)));

            ++blockPos;
            ppq += ppqPerSample;
        }
        hostPpq = ppq;
        outLevel.store (std::max (peak, outLevel.load() * 0.85f));
        inLevel.store (std::max (inPeak, inLevel.load() * 0.85f));
    }

    float cur (int p) const noexcept { return value01[(size_t) p]; }

private:
    // ------------------------------------------------------------ Voice
    struct Voice
    {
        Adsr env;
        int note = -1, age = 0;
        float velocity = 1.0f, f0 = 220.0f;
        bool pendingStart = false;
        std::array<std::array<double, kMaxPartials>, kMaxUnison> phase {};
        std::array<std::array<float, kMaxPartials>, kMaxUnison> cs {}, sn {}, rc {}, rs {};
        std::array<float, kMaxPartials> ampsPrev {}, ampsNow {};
        int buzzLimit = 0;                  // partials below this index get BUZZ
        float noiseLp = 0.0f, noiseBp = 0.0f;
        uint32_t noiseRng = 12345u;

        void beginBlock (BloomEngine& e)
        {
            const float pitch = f0 * std::pow (2.0f, (e.bendSemis + 12.0f * (float) e.octave) / 12.0f);
            const int P = e.numPartials;
            const float nyq = 0.46f * e.sr;
            const float topDetune = 1.0f + e.detuneRatio;

            pendingStart = false;
            ampsPrev = ampsNow;
            buzzLimit = 0;
            for (int i = 0; i < kMaxPartials; ++i)
            {
                float a = i < P ? e.partialAmp[(size_t) i] : 0.0f;
                const float f = pitch * e.partialRatio[(size_t) i] * topDetune;
                if (f > nyq) a = 0.0f;                                   // band-limit
                else if (f * 3.0f < nyq) buzzLimit = i + 1;              // room for buzz harmonics
                ampsNow[(size_t) i] = a;
            }

            for (int u = 0; u < e.unisonCount; ++u)
            {
                const float det = e.unisonDetune[(size_t) u];
                for (int i = 0; i < kMaxPartials; ++i)
                {
                    const double w = 6.283185307179586 * (double) (pitch * e.partialRatio[(size_t) i] * det) / (double) e.sr;
                    double& ph = phase[(size_t) u][(size_t) i];
                    if (ampsNow[(size_t) i] > 0.0f || ampsPrev[(size_t) i] > 0.0f)
                    {
                        cs[(size_t) u][(size_t) i] = (float) std::cos (ph);
                        sn[(size_t) u][(size_t) i] = (float) std::sin (ph);
                        rc[(size_t) u][(size_t) i] = (float) std::cos (w);
                        rs[(size_t) u][(size_t) i] = (float) std::sin (w);
                    }
                    ph += w * (double) kBlock;
                    if (ph > 6.283185307179586 * 1024.0) ph = std::fmod (ph, 6.283185307179586);
                }
            }
        }

        void renderSample (float& outL, float& outR, int posInBlock, BloomEngine& e)
        {
            if (pendingStart) return;           // started mid-block: begins cleanly at the next block
            const float t = (float) posInBlock * (1.0f / (float) kBlock);
            const float envV = env.next() * (0.35f + 0.65f * velocity);
            const int P = e.numPartials;
            const float beta = e.buzzBeta;
            const float beta2 = 0.5f * beta * beta;
            const int bl = beta > 0.001f ? std::min (buzzLimit, P) : 0;
            const bool mm = e.morphMode;

            float accL = 0.0f, accR = 0.0f;
            for (int u = 0; u < e.unisonCount; ++u)
            {
                float fund = 0.0f, odd = 0.0f, even = 0.0f, pl = 0.0f, pr = 0.0f;
                auto& c = cs[(size_t) u]; auto& s = sn[(size_t) u];
                const auto& kc = rc[(size_t) u]; const auto& ks = rs[(size_t) u];
                for (int i = 0; i < P; ++i)
                {
                    const float a0 = ampsPrev[(size_t) i], a1 = ampsNow[(size_t) i];
                    if (a0 == 0.0f && a1 == 0.0f) continue;
                    const float a = mm ? e.mCoef[(size_t) i] * a1 : a0 + (a1 - a0) * t;
                    const float si = s[(size_t) i], ci = c[(size_t) i];
                    // BUZZ: series expansion of per-partial self-FM sin(p + b*sin p):
                    // adds 2nd and 3rd harmonic of every partial, DC-free
                    float y = si;
                    if (i < bl) y = si + beta * si * ci - beta2 * si * si * si * 0.5f;
                    const float out = y * a;
                    c[(size_t) i] = ci * kc[(size_t) i] - si * ks[(size_t) i];
                    s[(size_t) i] = ci * ks[(size_t) i] + si * kc[(size_t) i];
                    if (mm) { pl += out * e.panL[(size_t) i]; pr += out * e.panR[(size_t) i]; }
                    else if (i == 0) fund += out;
                    else if ((i & 1) == 0) odd += out;   // partials 3, 5, 7 ...
                    else even += out;                    // partials 2, 4, 6 ...
                }
                const float pu = e.unisonPan[(size_t) u];
                const float gL = e.unisonGain * std::sqrt (0.5f * (1.0f - pu));
                const float gR = e.unisonGain * std::sqrt (0.5f * (1.0f + pu));
                const float wA = std::sqrt (0.5f * (1.0f + e.width)), wB = std::sqrt (0.5f * (1.0f - e.width));
                const float m = fund * 0.70710678f;
                accL += gL * (m + odd * wA + even * wB + pl);
                accR += gR * (m + odd * wB + even * wA + pr);
            }

            float nz = 0.0f;
            if (e.noiseAmt > 0.0005f)
            {
                noiseRng = noiseRng * 1664525u + 1013904223u;
                const float w = (float) (noiseRng >> 8) * (2.0f / 16777216.0f) - 1.0f;
                const float fc = std::clamp (f0 * e.centroid * std::pow (2.0f, (float) e.octave), 80.0f, e.sr * 0.4f);
                const float g = std::min (0.9f, 2.0f * std::sin (3.14159265f * fc / e.sr));
                const float hp = w - noiseLp - 0.6f * noiseBp;
                noiseBp += g * hp;
                noiseLp += g * noiseBp;
                nz = noiseBp * e.noiseAmt * 0.35f;
            }

            outL += (accL * e.voiceGain + nz) * envV;
            outR += (accR * e.voiceGain + nz) * envV;
        }
    };

    Voice& allocateVoice()
    {
        Voice* v = nullptr;
        for (auto& vc : voices) if (! vc.env.active() && vc.note != kAudioVoiceNote) { v = &vc; break; }
        if (v == nullptr) for (auto& vc : voices) if (! vc.env.active()) { v = &vc; break; }
        if (v == nullptr)
        {
            for (auto& vc : voices) if (vc.env.releasing() && (v == nullptr || vc.age > v->age)) v = &vc;
            if (v == nullptr) for (auto& vc : voices) if (v == nullptr || vc.age > v->age) v = &vc;
        }
        for (auto& vc : voices) ++vc.age;
        return *v;
    }

    void startVoice (Voice& v, int note, float velocity)
    {
        v.age = 0;
        v.note = note;
        v.velocity = velocity;
        v.f0 = note == kAudioVoiceNote ? noteToHz (map::rootNote (cur (pRoot))) : noteToHz (note);
        v.env.noteOn();
        v.ampsPrev.fill (0.0f);
        v.ampsNow.fill (0.0f);
        v.pendingStart = true;
        v.noiseLp = v.noiseBp = 0.0f;
        for (int u = 0; u < kMaxUnison; ++u)
            for (int i = 0; i < kMaxPartials; ++i)
                v.phase[(size_t) u][(size_t) i] = 6.283185307179586 * (double) hashRand ((uint32_t) (note * 977 + i * 131 + u * 7919) + seedCounter * 31u);
        ++seedCounter;
    }

    // ------------------------------------------------------------ control rate
    void updateControl (double ppq)
    {
        for (int p = 0; p < NumParams; ++p) baseNow[(size_t) p] = base[(size_t) p].load (std::memory_order_relaxed);

        // ---- LFOs
        const float dt = (float) kBlock / sr;
        for (int l = 0; l < 2; ++l)
        {
            const int rateP = l == 0 ? pLfo1Rate : pLfo2Rate;
            const int shapeP = l == 0 ? pLfo1Shape : pLfo2Shape;
            const int syncP = l == 0 ? pLfo1Sync : pLfo2Sync;
            const int shape = map::index (baseNow[(size_t) shapeP], 5);
            const bool sync = baseNow[(size_t) syncP] > 0.5f;
            const float rate01 = std::clamp (baseNow[(size_t) rateP]
                                             + lfoVal[(size_t) (1 - l)] * modDepth[(size_t) (1 - l)][(size_t) rateP].load (std::memory_order_relaxed), 0.0f, 1.0f);
            auto& lfo = lfos[(size_t) l];
            if (sync)
            {
                const double beats = map::syncBeats (map::syncIndex (rate01));
                if (hostPlaying) lfo.phase = ppq / beats;
                else lfo.phase += (double) dt * hostBpm / 60.0 / beats;
            }
            else
                lfo.phase += (double) dt * (double) map::lfoHz (rate01);
            if (lfo.phase > 1.0e6) lfo.phase -= 1.0e6;
            lfoVal[(size_t) l] = lfo.valueAt (lfo.phase, shape);
            lfoOut[(size_t) l].store (lfoVal[(size_t) l], std::memory_order_relaxed);
        }

        // ---- macro offsets (the macros themselves can be modulated by the LFOs)
        std::array<float, NumParams> macroOff {};
        {
            int mc = 0;
            const MacroTarget* mt = macroTargets (mc);
            for (int k = 0; k < mc; ++k)
            {
                const int m = mt[k].macro;
                const float mv = std::clamp (baseNow[(size_t) m]
                                             + lfoVal[0] * modDepth[0][(size_t) m].load (std::memory_order_relaxed)
                                             + lfoVal[1] * modDepth[1][(size_t) m].load (std::memory_order_relaxed), 0.0f, 1.0f);
                macroOff[(size_t) mt[k].param] += (mv - 0.5f) * 2.0f * mt[k].depth;
            }
        }

        // ---- modulated + smoothed parameter values
        for (int p = 0; p < NumParams; ++p)
        {
            float v = baseNow[(size_t) p];
            if (paramInfo (p).modulatable)
                v += lfoVal[0] * modDepth[0][(size_t) p].load (std::memory_order_relaxed)
                   + lfoVal[1] * modDepth[1][(size_t) p].load (std::memory_order_relaxed)
                   + macroOff[(size_t) p];
            v = std::clamp (v, 0.0f, 1.0f);
            if (paramInfo (p).kind == Kind::Continuous && initialised)
                v = value01[(size_t) p] + 0.35f * (v - value01[(size_t) p]);
            value01[(size_t) p] = v;
            modulated[(size_t) p].store (v, std::memory_order_relaxed);
        }
        initialised = true;

        const bool newMorph = map::morphogenEngine (cur (pEngine));
        if (newMorph != morphMode) { memory.fill (0.0f); mAmp.fill (0.0f); }
        morphMode = newMorph;
        octave = map::octave (cur (pOctave));
        const bool audioMode = map::index (cur (pMode), 2) == 1;
        const bool frozen = cur (pFreeze) > 0.5f;
        frozenNow = frozen;
        const float writeAmt = cur (pWrite);
        const float memAmt = cur (pMemory);
        const float memRate = map::memoryRate (memAmt);

        // ---- spectrum layout (needed by input analysis and voices)
        if (morphMode)
        {
            numPartials = MorphogenField::kActive;                       // 47 harmonic indices
            const float alpha = map::spreadAlpha (cur (pSpread));         // stretched 5-octave voice map
            for (int i = 0; i < kMaxPartials; ++i)
            {
                const float t = (float) std::min (i, numPartials - 1) / (float) (numPartials - 1);
                partialRatio[(size_t) i] = std::pow (2.0f, std::pow (t, alpha) * 5.0f);
            }
        }
        else
        {
            numPartials = map::partials (cur (pPartials));
            const float bondE = map::bondExponent (cur (pBond));
            const float jit = map::bondJitter (cur (pBond));
            for (int i = 0; i < kMaxPartials; ++i)
            {
                float r = std::pow ((float) (i + 1), bondE);
                if (i > 0 && jit > 0.0f) r *= 1.0f + jit * (bellJitter[(size_t) i]);
                partialRatio[(size_t) i] = r;
            }
        }

        if (clearRequest.exchange (0) != 0) { field.reset(); mfield.reset(); memory.fill (0.0f); mAmp.fill (0.0f); }
        if (seedRequest.exchange (0) != 0)
        {
            if (morphMode) mfield.seedField();
            else field.seed (0.04f + 0.5f * hashRand (++seedCounter * 747796405u), 3.0f, 0.9f);
        }

        // ---- audio mode: a held voice on ROOT that opens with the input
        // the audio voice stays open while input comes in OR the field is still alive on its own
        const bool fieldAlive = morphMode ? mfield.activity() > 0.5f : field.getActivity() > 0.01f;
        const bool inputPresent = inEnvFast > 0.0025f || (audioGateHold > 0 && fieldAlive && ! frozen);
        if (audioMode)
        {
            Voice* av = nullptr;
            for (auto& v : voices) if (v.note == kAudioVoiceNote && v.env.active()) av = &v;
            if (inputPresent)
            {
                audioGateHold = (int) (0.35f * sr / (float) kBlock);
                if (av == nullptr || av->env.releasing())
                {
                    if (av != nullptr) av->env.noteOn();
                    else startVoice (allocateVoice(), kAudioVoiceNote, 0.9f);
                }
            }
            else if (audioGateHold > 0 && --audioGateHold == 0 && av != nullptr)
                av->env.noteOff();
            if (av != nullptr) av->f0 = noteToHz (map::rootNote (cur (pRoot)));
        }
        else
            for (auto& v : voices) if (v.note == kAudioVoiceNote && v.env.active() && ! v.env.releasing()) v.env.noteOff();

        const float baseHz = (audioMode ? noteToHz (map::rootNote (cur (pRoot))) : lastNoteHz) * std::pow (2.0f, (float) octave);

        // ---- PULSE: tempo-synced excitation, the field blooms in the groove
        {
            const int pi = map::index (cur (pPulse), 7);
            if (! hostPlaying) freePpq += (double) kBlock / (double) sr * hostBpm / 60.0;
            if (pi > 0)
            {
                const double beats = map::pulseBeats (pi);
                const double pos = hostPlaying ? ppq : freePpq;
                const long long k = (long long) std::floor (pos / beats + 1.0e-6);
                if (k != lastPulse)
                {
                    if (pulseArmed)
                    {
                        const float amt = 0.2f + 0.6f * cur (pSeed);
                        if (morphMode) mfield.addTransient (amt);
                        else field.seed (0.03f + 0.35f * hashRand (++seedCounter * 3266489917u), 2.5f, amt);
                    }
                    lastPulse = k;
                    pulseArmed = true;
                }
            }
            else pulseArmed = false;
        }

        if (morphMode)
        {
            // ================= MORPHOGEN ENGINE =================
            mfield.setTargets (MorphogenField::regimeCoeffs (cur (pMorph), cur (pGrowth), cur (pFade), cur (pDiffusion)));
            mfield.setFlow (cur (pSpeed));
            mfield.setGravity (-cur (pGravity));          // GRAVITY pulls the pattern towards low partials
            mfield.setInject (writeAmt);
            mfield.setAttack (cur (pOnset));
            mfield.setDetectorBase (baseHz);

            // memory layer + DRIFT as slow feed bias over the harmonic indices
            const auto& MV = mfield.getV();
            constexpr int NH = MorphogenField::kNH;
            float memMean = 0.0f;
            for (int h = 1; h < NH; ++h)
            {
                float& m = memory[(size_t) h];
                m += memRate * (std::min (1.0f, MV[(size_t) h] * 1.6f) - m);
                m *= 0.99998f;
                memMean += m;
            }
            memMean /= (float) (NH - 1);
            driftPhase += 2.0e-4f * (0.2f + cur (pDrift));
            if (driftPhase > 1.0f) driftPhase -= 1.0f;
            const float dAmt = 0.5f * cur (pDrift);
            const float mStr = 0.25f + 0.9f * std::max (memAmt, writeAmt);
            for (int h = 0; h < NH; ++h)
            {
                const float x = (float) h / (float) NH;
                mBias[(size_t) h] = mStr * (memory[(size_t) h] - memMean)
                                  + dAmt * (0.65f * std::sin (6.2831853f * (x * 1.5f + driftPhase))
                                          + 0.35f * std::sin (6.2831853f * (x * 3.7f - driftPhase * 0.66f)));
            }
            mfield.setBias (mBias, 1.0f);

            // auto-reseed while notes are held and the field has died out
            if (! frozen && anyVoiceActive() && mfield.activity() < 0.25f && reseedHold <= 0)
            {
                mfield.plant (2 + (int) (hashRand (++seedCounter * 2654435761u) * 7.0f), 0.35f);
                reseedHold = (int) (0.3f * sr / (float) kBlock);
            }
            if (reseedHold > 0) --reseedHold;

            // read-out settings (per-sample smoothing happens in render)
            ringRel = 1.0f - std::exp (-1.0f / (0.001f * map::ringMs (cur (pRing)) * sr));
            const float tiltK = (cur (pTilt) - 0.5f) * 2.4f;               // -1.2 .. +1.2
            float wsum = 0.0f, csum = 0.0f, maxA = 1.0e-9f;
            for (int i = 0; i < numPartials; ++i) maxA = std::max (maxA, mAmp[(size_t) i]);
            for (int i = 0; i < numPartials; ++i)
            {
                tiltGain[(size_t) i] = std::pow (partialRatio[(size_t) i], tiltK * 0.5f);
                // active flag for the voices: partials below -60 dB of the loudest one are skipped
                partialAmp[(size_t) i] = mAmp[(size_t) i] > 1.0e-3f * maxA ? 1.0f : 0.0f;
                wsum += mAmp[(size_t) i]; csum += mAmp[(size_t) i] * partialRatio[(size_t) i];
                const float pn = std::clamp (1.27f * cur (pWidth) * std::sin (1.9f * (float) (i + 1)), -0.95f, 0.95f);
                panL[(size_t) i] = std::sqrt (0.5f * (1.0f - pn));
                panR[(size_t) i] = std::sqrt (0.5f * (1.0f + pn));
            }
            for (int i = numPartials; i < kMaxPartials; ++i) partialAmp[(size_t) i] = 0.0f;
            centroid = wsum > 1.0e-6f ? std::clamp (csum / wsum, 1.0f, 32.0f) : 2.0f;
            normGain = 0.85f;
        }
        else
        {
            // ================= HARMONIC ENGINE (v0.1) =================
            const float F = map::feed (cur (pMorph));
            field.setFeedKill (F, map::kill (cur (pGrowth), F));
            field.setDiffusion (map::diffusion (cur (pDiffusion)));
            field.setDrift (cur (pDrift));
            field.setGravity (map::gravity (cur (pGravity)));

            // WRITE: input spectrum on the harmonic axis inscribes field + memory
            if (pendingAnalysis)
            {
                pendingAnalysis = false;
                if (writeAmt > 0.001f && analyser.sampleHarmonics (baseHz, partialRatio.data(), numPartials, sr, inHarm))
                {
                    const int cellsPer = kN / numPartials;
                    for (int i = 0; i < kN; ++i) cellIn[(size_t) i] = inHarm[(size_t) std::min (i / cellsPer, numPartials - 1)];
                    field.inject (cellIn, 0.035f * writeAmt);
                    for (int i = 0; i < kN; ++i)
                        memory[(size_t) i] = std::min (1.0f, memory[(size_t) i] + 0.02f * writeAmt * cellIn[(size_t) i]);
                }
            }

            // MEMORY: chemistry writes itself into the slow layer, which bends local growth
            const auto& V = field.getV();
            float memMean = 0.0f;
            for (int i = 0; i < kN; ++i)
            {
                float& m = memory[(size_t) i];
                m += memRate * (std::min (1.0f, V[(size_t) i] * 2.5f) - m);
                m *= 0.99998f;
                memMean += m;
            }
            memMean /= (float) kN;
            for (int i = 0; i < kN; ++i) memBias[(size_t) i] = memory[(size_t) i] - memMean;
            field.setBias (memBias, 0.25f + 0.9f * std::max (memAmt, writeAmt));

            if (writeAmt > 0.001f && inEnvFast > 0.02f && inEnvFast > inEnvSlow * 1.8f && onsetHold <= 0)
            {
                field.seed (0.03f + 0.45f * hashRand (++seedCounter * 2246822519u), 2.5f, 0.7f * writeAmt);
                onsetHold = (int) (0.08f * sr / (float) kBlock);
            }
            if (onsetHold > 0) --onsetHold;

            if (! frozen)
            {
                stepAccum += (double) map::speedStepsPerSec (cur (pSpeed)) * (double) kBlock / (double) sr;
                const int steps = (int) stepAccum;
                stepAccum -= steps;
                if (steps > 0) field.step (std::min (steps, 64));
                if (anyVoiceActive()) field.autoReseed();
            }

            const float tiltE = map::tiltExponent (cur (pTilt));
            const int P = numPartials;
            const int cellsPer = kN / P;
            float power = 0.0f, wsum = 0.0f, csum = 0.0f;
            for (int i = 0; i < P; ++i)
            {
                float a = 0.0f;
                for (int c = 0; c < cellsPer; ++c) a += V[(size_t) (i * cellsPer + c)];
                a /= (float) cellsPer;
                a = std::max (0.0f, a - 0.02f);
                a = a * a * (3.0f - 2.0f * std::min (1.0f, a * 2.0f));
                a *= std::pow ((float) (i + 1), -tiltE);
                partialAmp[(size_t) i] = a;
                power += a * a;
                wsum += a; csum += a * (float) (i + 1);
            }
            for (int i = P; i < kMaxPartials; ++i) partialAmp[(size_t) i] = 0.0f;
            partialAmp[0] += 0.06f;
            power += 0.0036f;
            centroid = wsum > 1.0e-6f ? std::clamp (csum / wsum, 1.0f, 40.0f) : 2.0f;
            const float targetNorm = 0.30f / std::sqrt (power + 0.004f);
            normGain += 0.05f * (targetNorm - normGain);
        }

        // ---- voices / unison / mix
        buzzBeta = map::buzz (cur (pBuzz));
        unisonCount = map::unison (cur (pUnison));
        const float det = map::detuneCents (cur (pDetune));
        if (unisonCount == 1) { unisonDetune = { 1.0f, 1.0f, 1.0f }; unisonPan = { 0.0f, 0.0f, 0.0f }; }
        else if (unisonCount == 2) { unisonDetune = { centsToRatio (-det * 0.5f), centsToRatio (det * 0.5f), 1.0f }; unisonPan = { -0.6f, 0.6f, 0.0f }; }
        else { unisonDetune = { 1.0f, centsToRatio (-det), centsToRatio (det) }; unisonPan = { 0.0f, -0.8f, 0.8f }; }
        detuneRatio = centsToRatio (det) - 1.0f;
        unisonGain = 1.0f / std::sqrt ((float) unisonCount);
        width = cur (pWidth);
        noiseAmt = cur (pNoise);
        voiceGain = normGain / (1.0f + 0.35f * buzzBeta);

        for (auto& v : voices)
        {
            v.env.set (map::attack (cur (pAttack)), map::decay (cur (pDecay)), cur (pSustain), map::release (cur (pRelease)));
            if (v.env.active()) v.beginBlock (*this);
        }

        driveGain = map::driveGain (cur (pDrive));
        driveMakeup = 1.0f / std::tanh (driveGain) * (0.65f + 0.35f / std::sqrt (driveGain));
        reverbMix = cur (pReverb);
        if (reverbMix > 0.0005f) reverbTail = (int) (sr * 10.0f);
        plate.setSize (cur (pSize));
        masterGain = map::masterGain (cur (pMaster));

        // ---- UI snapshots
        if (morphMode)
        {
            const auto& MV = mfield.getV();
            const int n = MorphogenField::kActive;
            snapshotCount.store (n, std::memory_order_relaxed);
            for (int i = 0; i < kN; ++i)
            {
                fieldSnapshot[(size_t) i].store (i < n ? MV[(size_t) (i + 1)] : 0.0f, std::memory_order_relaxed);
                memorySnapshot[(size_t) i].store (i < n ? memory[(size_t) (i + 1)] : 0.0f, std::memory_order_relaxed);
            }
        }
        else
        {
            const auto& V = field.getV();
            snapshotCount.store (kN, std::memory_order_relaxed);
            for (int i = 0; i < kN; ++i)
            {
                fieldSnapshot[(size_t) i].store (V[(size_t) i], std::memory_order_relaxed);
                memorySnapshot[(size_t) i].store (memory[(size_t) i], std::memory_order_relaxed);
            }
        }
    }

    bool anyVoiceActive() const { for (auto& v : voices) if (v.env.active()) return true; return false; }

    static float noteToHz (int note) { return 440.0f * std::pow (2.0f, ((float) note - 69.0f) / 12.0f); }
    static float centsToRatio (float c) { return std::pow (2.0f, c / 1200.0f); }
    static float softClip (float x)
    {
        const float a = std::abs (x);
        if (a < 0.9f) return x;
        const float y = 0.9f + 0.1f * std::tanh ((a - 0.9f) * 10.0f);
        return x < 0 ? -y : y;
    }
    static float dcBlock (float x, float& xm1, float& ym1)
    {
        const float y = x - xm1 + 0.9995f * ym1;
        xm1 = x; ym1 = y;
        return y;
    }
    static float hashRand (uint32_t x)
    {
        x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16;
        return (float) (x >> 8) * (1.0f / 16777216.0f);
    }
    static std::array<float, kMaxPartials> makeBellJitter()
    {
        std::array<float, kMaxPartials> j {};
        for (int i = 0; i < kMaxPartials; ++i) j[(size_t) i] = 2.0f * hashRand ((uint32_t) i * 2654435761u + 17u) - 1.0f;
        return j;
    }

    // state
    float sr = 48000.0f;
    GrayScottField field;
    MorphogenField mfield;
    bool morphMode = true, frozenNow = false;
    std::array<float, MorphogenField::kNH> mAmp {}, mCoef {}, mBias {};
    std::array<float, kMaxPartials> tiltGain {}, panL {}, panR {};
    float ringRel = 0.001f, driftPhase = 0.0f;
    int reseedHold = 0;
    double freePpq = 0.0;
    long long lastPulse = 0;
    bool pulseArmed = false;
    InputAnalyser analyser;
    Plate plate;
    std::array<Voice, kVoices> voices;
    std::array<Lfo, 2> lfos;
    std::array<float, 2> lfoVal { 0.0f, 0.0f };
    std::array<float, NumParams> baseNow {}, value01 {};
    bool initialised = false;

    std::array<float, kN> memory {}, memBias {}, cellIn {};
    std::array<float, InputAnalyser::kCells> inHarm {};
    bool pendingAnalysis = false;
    const std::array<float, kMaxPartials> bellJitter = makeBellJitter();

    std::array<float, kMaxPartials> partialAmp {}, partialRatio {};
    int numPartials = 48, octave = 0, unisonCount = 1;
    float centroid = 2.0f, normGain = 1.0f, voiceGain = 1.0f, buzzBeta = 0.0f;
    std::array<float, 3> unisonDetune { 1, 1, 1 }, unisonPan { 0, 0, 0 };
    float detuneRatio = 0.0f, unisonGain = 1.0f, width = 0.5f, noiseAmt = 0.0f;
    float driveGain = 1.0f, driveMakeup = 1.0f, reverbMix = 0.0f, masterGain = 1.0f;
    int reverbTail = 0;
    float bendSemis = 0.0f, lastNoteHz = 65.4f;
    float dcxL = 0, dcyL = 0, dcxR = 0, dcyR = 0;

    double stepAccum = 0.0;
    int blockPos = kBlock;
    uint32_t seedCounter = 1;
    float inEnvFast = 0.0f, inEnvSlow = 0.0f;
    int onsetHold = 0, audioGateHold = 0;

    double hostBpm = 120.0, hostPpq = 0.0;
    bool hostPlaying = false;
};

} // namespace bloom
