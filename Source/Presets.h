#pragma once
// FractalBloom – factory presets. Values are normalised (0..1), unspecified
// parameters fall back to their defaults. Discrete params: index / (count - 1).

#include <vector>

namespace bloom
{

struct PresetValue { const char* id; float value; };
struct PresetMod { int lfo; const char* id; float depth; };

struct Preset
{
    const char* name;
    const char* category;
    std::vector<PresetValue> values;
    std::vector<PresetMod> mods;
};

namespace pv
{
    // helpers for readable discrete values
    inline float idx (int i, int count) { return (float) i / (float) (count - 1); }
    inline float partials (int n) { return idx (n / 8 - 1, 16); }     // 8..128
    inline float octave (int o) { return idx (o + 2, 5); }            // -2..+2
    inline float unison (int u) { return idx (u - 1, 3); }            // 1..3
    inline float root (int midi) { return idx (midi - 24, 49); }      // C1..C5
    inline float shape (int s) { return idx (s, 5); }                 // Sine, Tri, Saw, Square, S&H
    inline float sync (int division) { return idx (division, 16); }   // see map::syncName
}

inline const std::vector<Preset>& factoryPresets()
{
    using namespace pv;
    static const std::vector<Preset> presets =
    {
        { "Init", "Init", {}, {} },

        { "First Bloom", "Pad",
          {  { "master", 0.76f },{ "morph", 0.40f }, { "growth", 0.45f }, { "attack", 0.45f }, { "release", 0.62f },
            { "unison", unison (2) }, { "detune", 0.30f }, { "width", 0.70f }, { "reverb", 0.35f } },
          { { 0, "morph", 0.15f } } },

        { "Coral Choir", "Pad",
          {  { "master", 0.72f },{ "morph", 0.70f }, { "growth", 0.60f }, { "bond", 0.85f }, { "buzz", 0.15f },
            { "unison", unison (3) }, { "detune", 0.35f }, { "attack", 0.55f }, { "release", 0.66f },
            { "reverb", 0.45f }, { "size", 0.75f }, { "noise", 0.15f }, { "lfo2rate", 0.20f }, { "lfo2shape", shape (1) } },
          { { 1, "tilt", 0.20f } } },

        { "Nebula Drift", "Pad",
          {  { "master", 0.70f },{ "drift", 1.0f }, { "speed", 0.30f }, { "morph", 0.30f }, { "growth", 0.60f }, { "tilt", 0.30f },
            { "noise", 0.30f }, { "attack", 0.70f }, { "release", 0.85f }, { "reverb", 0.60f }, { "size", 0.90f },
            { "unison", unison (3) }, { "detune", 0.50f }, { "width", 0.85f } },
          { { 0, "drift", -0.30f } } },

        { "Gravity Well", "Drone",
          {  { "master", 0.72f },{ "gravity", 0.80f }, { "drift", 0.70f }, { "morph", 0.35f }, { "growth", 0.55f }, { "speed", 0.50f },
            { "attack", 0.60f }, { "release", 0.80f }, { "octave", octave (-1) }, { "reverb", 0.40f }, { "memory", 0.60f } },
          { { 0, "gravity", -0.25f } } },

        { "Memory Garden", "Texture",
          {  { "master", 0.72f },{ "memory", 0.90f }, { "write", 0.60f }, { "drift", 0.50f }, { "morph", 0.45f }, { "growth", 0.35f },
            { "speed", 0.55f }, { "reverb", 0.50f }, { "size", 0.80f }, { "attack", 0.50f }, { "release", 0.70f },
            { "unison", unison (2) } },
          {} },

        { "Labyrinth", "Texture",
          {  { "master", 0.76f },{ "morph", 0.95f }, { "growth", 0.80f }, { "speed", 0.35f }, { "diffusion", 0.70f }, { "tilt", 0.45f },
            { "attack", 0.40f }, { "release", 0.60f }, { "reverb", 0.40f }, { "width", 0.90f }, { "lfo2rate", 0.15f } },
          { { 1, "morph", -0.20f } } },

        { "Glass Spores", "Pluck",
          {  { "master", 0.88f },{ "morph", 0.55f }, { "growth", 0.15f }, { "speed", 0.70f }, { "bond", 0.25f }, { "seed", 0.90f },
            { "attack", 0.0f }, { "decay", 0.35f }, { "sustain", 0.0f }, { "release", 0.40f }, { "tilt", 0.55f },
            { "reverb", 0.30f } },
          {} },

        { "Iron Bells", "Pluck",
          {  { "master", 0.95f },{ "bond", 0.0f }, { "buzz", 0.25f }, { "morph", 0.60f }, { "growth", 0.30f }, { "attack", 0.0f },
            { "decay", 0.50f }, { "sustain", 0.10f }, { "release", 0.55f }, { "reverb", 0.35f }, { "tilt", 0.50f } },
          {} },

        { "Reed Organism", "Lead",
          {  { "master", 0.88f },{ "buzz", 0.45f }, { "bond", 1.0f }, { "morph", 0.50f }, { "growth", 0.50f }, { "tilt", 0.35f },
            { "attack", 0.15f }, { "sustain", 0.85f }, { "release", 0.35f }, { "unison", unison (2) }, { "detune", 0.15f },
            { "lfo1rate", 0.45f } },
          { { 0, "buzz", 0.20f } } },

        { "Hitech Zap", "Lead",
          {  { "master", 0.84f },{ "morph", 0.20f }, { "growth", 0.20f }, { "speed", 0.85f }, { "buzz", 0.55f }, { "drive", 0.45f },
            { "attack", 0.05f }, { "decay", 0.30f }, { "sustain", 0.60f }, { "release", 0.20f }, { "reverb", 0.10f },
            { "tilt", 0.60f }, { "lfo1sync", 1.0f }, { "lfo1rate", sync (13) }, { "lfo1shape", shape (4) } },
          { { 0, "morph", 0.30f } } },

        { "Psy Squelch", "Lead",
          {  { "master", 0.86f },{ "morph", 0.15f }, { "growth", 0.10f }, { "speed", 0.95f }, { "buzz", 0.35f }, { "tilt", 0.65f },
            { "drive", 0.30f }, { "attack", 0.02f }, { "decay", 0.25f }, { "sustain", 0.40f }, { "release", 0.15f },
            { "reverb", 0.05f }, { "lfo1sync", 1.0f }, { "lfo1rate", sync (13) }, { "lfo1shape", shape (3) } },
          { { 0, "tilt", -0.30f } } },

        { "Deep Pulse", "Bass",
          {  { "master", 0.88f },{ "octave", octave (-1) }, { "partials", partials (24) }, { "tilt", 0.20f }, { "morph", 0.10f },
            { "growth", 0.30f }, { "speed", 0.60f }, { "attack", 0.05f }, { "decay", 0.45f }, { "sustain", 0.70f },
            { "release", 0.20f }, { "drive", 0.35f }, { "reverb", 0.0f }, { "width", 0.20f },
            { "lfo1sync", 1.0f }, { "lfo1rate", sync (10) }, { "lfo1shape", shape (2) } },
          { { 0, "growth", 0.25f } } },

        { "Audio Bloom", "Audio In",
          {  { "master", 0.90f },{ "mode", 1.0f }, { "write", 0.85f }, { "memory", 0.50f }, { "root", root (36) }, { "morph", 0.45f },
            { "growth", 0.30f }, { "speed", 0.60f }, { "attack", 0.10f }, { "release", 0.70f }, { "reverb", 0.35f } },
          {} },

        { "Drum Ghosts", "Audio In",
          {  { "master", 1.00f },{ "mode", 1.0f }, { "write", 1.0f }, { "memory", 0.75f }, { "root", root (41) }, { "morph", 0.25f },
            { "growth", 0.20f }, { "speed", 0.80f }, { "bond", 0.30f }, { "attack", 0.02f }, { "release", 0.80f },
            { "reverb", 0.45f }, { "size", 0.80f } },
          {} },
    };
    return presets;
}

} // namespace bloom
