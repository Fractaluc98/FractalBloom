#pragma once
// FractalBloom – parameter table shared by the JUCE layer and the DSP engine.
// All engine-side values are normalised 0..1; mapping to real units lives here.

#include <cmath>
#include <algorithm>

namespace bloom
{

enum ParamId
{
    // field
    pMorph, pGrowth, pSpeed, pDiffusion, pDrift, pGravity, pSeed, pFreeze,
    // memory layer
    pWrite, pMemory,
    // voice / spectrum
    pTilt, pPartials, pBond, pBuzz, pOctave,
    pAttack, pDecay, pSustain, pRelease,
    pUnison, pDetune, pWidth, pNoise,
    // output
    pDrive, pReverb, pSize, pMode, pRoot, pMaster,
    // modulation
    pLfo1Rate, pLfo1Shape, pLfo1Sync,
    pLfo2Rate, pLfo2Shape, pLfo2Sync,
    // v0.2
    pEngine, pFade, pRing, pSpread, pOnset, pPulse,
    pLife, pBright, pSpace, pChaos,
    NumParams
};

enum class Kind { Continuous, Bool, Int, Choice };

struct ParamInfo
{
    const char* id;
    const char* name;
    Kind kind;
    float def01;          // default, normalised
    int steps;            // for Int / Choice / Bool: number of values
    bool modulatable;
};

inline const ParamInfo& paramInfo (int p)
{
    static const ParamInfo table[NumParams] =
    {
        { "morph",     "Morph",     Kind::Continuous, 0.40f, 0, true  },
        { "growth",    "Growth",    Kind::Continuous, 0.45f, 0, true  },
        { "speed",     "Speed",     Kind::Continuous, 0.45f, 0, true  },
        { "diffusion", "Diffusion", Kind::Continuous, 0.40f, 0, true  },
        { "drift",     "Drift",     Kind::Continuous, 0.35f, 0, true  },
        { "gravity",   "Gravity",   Kind::Continuous, 0.15f, 0, true  },
        { "seed",      "Seed",      Kind::Continuous, 0.60f, 0, true  },
        { "freeze",    "Freeze",    Kind::Bool,       0.0f,  2, false },
        { "write",     "Write",     Kind::Continuous, 0.50f, 0, true  },
        { "memory",    "Memory",    Kind::Continuous, 0.30f, 0, true  },
        { "tilt",      "Tilt",      Kind::Continuous, 0.40f, 0, true  },
        { "partials",  "Partials",  Kind::Int,        5.0f / 15.0f, 16, false }, // 8..128 in steps of 8 (default 48)
        { "bond",      "Bond",      Kind::Continuous, 0.85f, 0, true  },
        { "buzz",      "Buzz",      Kind::Continuous, 0.0f,  0, true  },
        { "octave",    "Octave",    Kind::Int,        0.50f, 5, false },
        { "attack",    "Attack",    Kind::Continuous, 0.20f, 0, true  },
        { "decay",     "Decay",     Kind::Continuous, 0.55f, 0, true  },
        { "sustain",   "Sustain",   Kind::Continuous, 0.80f, 0, true  },
        { "release",   "Release",   Kind::Continuous, 0.50f, 0, true  },
        { "unison",    "Unison",    Kind::Int,        0.0f,  3, false },
        { "detune",    "Detune",    Kind::Continuous, 0.25f, 0, true  },
        { "width",     "Width",     Kind::Continuous, 0.55f, 0, true  },
        { "noise",     "Noise",     Kind::Continuous, 0.08f, 0, true  },
        { "drive",     "Drive",     Kind::Continuous, 0.10f, 0, true  },
        { "reverb",    "Reverb",    Kind::Continuous, 0.25f, 0, true  },
        { "size",      "Size",      Kind::Continuous, 0.60f, 0, true  },
        { "mode",      "Mode",      Kind::Choice,     0.0f,  2, false },  // MIDI / Audio
        { "root",      "Root",      Kind::Int,        12.0f / 48.0f, 49, false }, // C1..C5, default C2
        { "master",    "Main",      Kind::Continuous, 0.72f, 0, false },
        { "lfo1rate",  "LFO 1 Rate",  Kind::Continuous, 0.35f, 0, true  },
        { "lfo1shape", "LFO 1 Shape", Kind::Choice,     0.0f,  5, false },
        { "lfo1sync",  "LFO 1 Sync",  Kind::Bool,       0.0f,  2, false },
        { "lfo2rate",  "LFO 2 Rate",  Kind::Continuous, 0.25f, 0, true  },
        { "lfo2shape", "LFO 2 Shape", Kind::Choice,     0.0f,  5, false },
        { "lfo2sync",  "LFO 2 Sync",  Kind::Bool,       0.0f,  2, false },
        { "engine",    "Engine",    Kind::Choice,     0.0f,  2, false },  // Morphogen / Harmonic
        { "fade",      "Fade",      Kind::Continuous, 0.50f, 0, true  },  // Morphogen DECAY
        { "ring",      "Ring",      Kind::Continuous, 0.50f, 0, true  },
        { "spread",    "Spread",    Kind::Continuous, 0.35f, 0, true  },
        { "onset",     "Onset",     Kind::Continuous, 0.20f, 0, true  },  // Morphogen ATTACK
        { "pulse",     "Pulse",     Kind::Choice,     0.0f,  7, false },
        { "life",      "Life",      Kind::Continuous, 0.50f, 0, true  },
        { "bright",    "Bright",    Kind::Continuous, 0.50f, 0, true  },
        { "space",     "Space",     Kind::Continuous, 0.50f, 0, true  },
        { "chaos",     "Chaos",     Kind::Continuous, 0.50f, 0, true  },
    };
    return table[std::clamp (p, 0, NumParams - 1)];
}

// ---------- value mappings (normalised -> real units) ----------
namespace map
{
    inline float lin (float x, float a, float b) { return a + (b - a) * x; }
    inline float expo (float x, float a, float b) { return a * std::pow (b / a, x); }

    inline int index (float x01, int steps)
    {
        return std::clamp ((int) std::lround (x01 * (float) (steps - 1)), 0, steps - 1);
    }

    // MORPH walks the feed rate through the lively part of the Gray-Scott map.
    inline float feed (float morph) { return lin (morph, 0.016f, 0.052f); }

    // extinction edge k(F), measured for this 1D field (Du=.2, Dv=.1)
    inline float killEdge (float F)
    {
        static const float Fs[] = { 0.015f, 0.020f, 0.025f, 0.030f, 0.035f, 0.040f, 0.045f, 0.050f, 0.055f, 0.060f };
        static const float Ks[] = { 0.0495f,0.0535f,0.0575f,0.0590f,0.0605f,0.0630f,0.0655f,0.0670f,0.0660f,0.0645f };
        const int n = (int) (sizeof (Fs) / sizeof (Fs[0]));
        if (F <= Fs[0]) return Ks[0];
        for (int i = 1; i < n; ++i)
            if (F <= Fs[i])
            {
                const float t = (F - Fs[i - 1]) / (Fs[i] - Fs[i - 1]);
                return Ks[i - 1] + t * (Ks[i] - Ks[i - 1]);
            }
        return Ks[n - 1];
    }

    // GROWTH: 0 = fragile, sparse spots right at the edge .. 1 = dense, saturated field
    inline float kill (float growth, float F) { const float e = killEdge (F); return lin (growth, e - 0.0012f, e - 0.013f); }

    inline const char* morphRegion (float morph)
    {
        static const char* n[] = { "Waves", "Spots", "Coral", "Amorphous", "Frozen", "Life" };
        return n[std::clamp ((int) std::lround (morph * 5.0f), 0, 5)];
    }

    // ---- v0.2
    inline bool morphogenEngine (float x) { return index (x, 2) == 0; }
    inline float ringMs (float x) { return 8.0f + 1492.0f * x; }
    inline float spreadAlpha (float x) { return 0.2f + 1.6f * x; }
    inline const char* pulseName (int i)
    {
        static const char* n[] = { "Off", "1/16", "1/8", "1/4", "1/2", "1 Bar", "2 Bars" };
        return n[std::clamp (i, 0, 6)];
    }
    inline double pulseBeats (int i)
    {
        static const double b[] = { 0.0, 0.25, 0.5, 1.0, 2.0, 4.0, 8.0 };
        return b[std::clamp (i, 0, 6)];
    }

    inline float speedStepsPerSec (float x) { return expo (x, 15.0f, 2400.0f); }
    inline float diffusion (float x) { return lin (x, 0.35f, 1.9f); }
    inline float gravity (float x) { return 0.05f * x * x; }                // cells per step, downward
    inline float memoryRate (float x) { return 0.0004f * x * x; }           // per control block
    inline float tiltExponent (float x) { return lin (x, 2.4f, 0.45f); }    // 0 dark .. 1 bright
    inline int   partials (float x) { return 8 + 8 * index (x, 16); }       // 8..128
    // BOND: 0 = stretched, bell-like inharmonic .. 1 = locked to integer harmonics
    inline float bondExponent (float x) { const float b = 1.0f - x; return 1.0f + 0.11f * std::pow (b, 1.6f); }
    inline float bondJitter (float x) { const float b = std::max (0.0f, 0.5f - x) * 2.0f; return 0.04f * b; }
    inline float buzz (float x) { return 1.1f * x; }
    inline int   octave (float x) { return index (x, 5) - 2; }              // -2..+2
    inline float attack (float x) { return expo (x, 0.001f, 12.0f); }
    inline float decay (float x) { return expo (x, 0.005f, 12.0f); }
    inline float release (float x) { return expo (x, 0.005f, 16.0f); }
    inline int   unison (float x) { return 1 + index (x, 3); }
    inline float detuneCents (float x) { return 40.0f * x * x; }
    inline float driveGain (float x) { return expo (x, 1.0f, 14.0f); }
    inline float masterDb (float x) { return lin (x, -30.0f, 6.0f); }
    inline float masterGain (float x) { return x <= 0.0f ? 0.0f : std::pow (10.0f, masterDb (x) / 20.0f); }
    inline int   rootNote (float x) { return 24 + index (x, 49); }          // MIDI note C1..C5
    inline float lfoHz (float x) { return expo (x, 0.02f, 20.0f); }

    // tempo-sync divisions: length of one LFO cycle in beats
    inline int numSyncDivs() { return 16; }
    inline const char* syncName (int i)
    {
        static const char* n[] = { "4 Bars","2 Bars","1 Bar","1/2 D","1/2","1/2 T","1/4 D","1/4","1/4 T","1/8 D","1/8","1/8 T","1/16 D","1/16","1/16 T","1/32" };
        return n[std::clamp (i, 0, 15)];
    }
    inline double syncBeats (int i)
    {
        static const double b[] = { 16.0, 8.0, 4.0, 3.0, 2.0, 4.0/3.0, 1.5, 1.0, 2.0/3.0, 0.75, 0.5, 1.0/3.0, 0.375, 0.25, 1.0/6.0, 0.125 };
        return b[std::clamp (i, 0, 15)];
    }
    inline int syncIndex (float x) { return index (x, numSyncDivs()); }
}

// Macro knobs: each one moves several parameters at once (centre = neutral).
struct MacroTarget { int macro; int param; float depth; };
inline const MacroTarget* macroTargets (int& count)
{
    static const MacroTarget t[] =
    {
        { pLife,   pSpeed,     0.35f }, { pLife,   pDrift,     0.35f }, { pLife,   pGrowth,  0.20f }, { pLife,   pSeed,   0.25f },
        { pBright, pTilt,      0.40f }, { pBright, pSpread,   -0.30f }, { pBright, pNoise,   0.12f }, { pBright, pBuzz,   0.15f },
        { pSpace,  pReverb,    0.40f }, { pSpace,  pSize,      0.35f }, { pSpace,  pWidth,   0.35f }, { pSpace,  pRing,   0.30f },
        { pSpace,  pRelease,   0.20f },
        { pChaos,  pMorph,     0.25f }, { pChaos,  pGravity,   0.30f }, { pChaos,  pDiffusion, -0.25f }, { pChaos, pDrift,  0.20f },
        { pChaos,  pFade,     -0.20f },
    };
    count = (int) (sizeof (t) / sizeof (t[0]));
    return t;
}

inline const char* lfoShapeName (int i)
{
    static const char* n[] = { "Sine", "Triangle", "Saw", "Square", "S&H" };
    return n[std::clamp (i, 0, 4)];
}

inline const char* noteName (int midi)
{
    static const char* n[] = { "C","C#","D","D#","E","F","F#","G","G#","A","A#","B" };
    return n[((midi % 12) + 12) % 12];
}

} // namespace bloom
