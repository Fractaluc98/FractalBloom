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

        { "First Bloom", "Harmonic",
          { { "engine", 1.0f },  { "master", 0.76f },{ "morph", 0.40f }, { "growth", 0.45f }, { "attack", 0.45f }, { "release", 0.62f },
            { "unison", unison (2) }, { "detune", 0.30f }, { "width", 0.70f }, { "reverb", 0.35f } },
          { { 0, "morph", 0.15f } } },

        { "Coral Choir", "Harmonic",
          { { "engine", 1.0f },  { "master", 0.72f },{ "morph", 0.70f }, { "growth", 0.60f }, { "bond", 0.85f }, { "buzz", 0.15f },
            { "unison", unison (3) }, { "detune", 0.35f }, { "attack", 0.55f }, { "release", 0.66f },
            { "reverb", 0.45f }, { "size", 0.75f }, { "noise", 0.15f }, { "lfo2rate", 0.20f }, { "lfo2shape", shape (1) } },
          { { 1, "tilt", 0.20f } } },

        { "Nebula Drift", "Harmonic",
          { { "engine", 1.0f },  { "master", 0.64f },{ "drift", 1.0f }, { "speed", 0.30f }, { "morph", 0.30f }, { "growth", 0.60f }, { "tilt", 0.30f },
            { "noise", 0.30f }, { "attack", 0.70f }, { "release", 0.85f }, { "reverb", 0.60f }, { "size", 0.90f },
            { "unison", unison (3) }, { "detune", 0.50f }, { "width", 0.85f } },
          { { 0, "drift", -0.30f } } },

        { "Gravity Well", "Harmonic",
          { { "engine", 1.0f },  { "master", 0.72f },{ "gravity", 0.80f }, { "drift", 0.70f }, { "morph", 0.35f }, { "growth", 0.55f }, { "speed", 0.50f },
            { "attack", 0.60f }, { "release", 0.80f }, { "octave", octave (-1) }, { "reverb", 0.40f }, { "memory", 0.60f } },
          { { 0, "gravity", -0.25f } } },

        { "Memory Garden", "Harmonic",
          { { "engine", 1.0f },  { "master", 0.72f },{ "memory", 0.90f }, { "write", 0.60f }, { "drift", 0.50f }, { "morph", 0.45f }, { "growth", 0.35f },
            { "speed", 0.55f }, { "reverb", 0.50f }, { "size", 0.80f }, { "attack", 0.50f }, { "release", 0.70f },
            { "unison", unison (2) } },
          {} },

        { "Labyrinth", "Harmonic",
          { { "engine", 1.0f },  { "master", 0.76f },{ "morph", 0.95f }, { "growth", 0.80f }, { "speed", 0.35f }, { "diffusion", 0.70f }, { "tilt", 0.45f },
            { "attack", 0.40f }, { "release", 0.60f }, { "reverb", 0.40f }, { "width", 0.90f }, { "lfo2rate", 0.15f } },
          { { 1, "morph", -0.20f } } },

        { "Glass Spores", "Harmonic",
          { { "engine", 1.0f },  { "master", 0.88f },{ "morph", 0.55f }, { "growth", 0.15f }, { "speed", 0.70f }, { "bond", 0.25f }, { "seed", 0.90f },
            { "attack", 0.0f }, { "decay", 0.35f }, { "sustain", 0.0f }, { "release", 0.40f }, { "tilt", 0.55f },
            { "reverb", 0.30f } },
          {} },

        { "Iron Bells", "Harmonic",
          { { "engine", 1.0f },  { "master", 0.95f },{ "bond", 0.0f }, { "buzz", 0.25f }, { "morph", 0.60f }, { "growth", 0.30f }, { "attack", 0.0f },
            { "decay", 0.50f }, { "sustain", 0.10f }, { "release", 0.55f }, { "reverb", 0.35f }, { "tilt", 0.50f } },
          {} },

        { "Reed Organism", "Harmonic",
          { { "engine", 1.0f },  { "master", 0.88f },{ "buzz", 0.45f }, { "bond", 1.0f }, { "morph", 0.50f }, { "growth", 0.50f }, { "tilt", 0.35f },
            { "attack", 0.15f }, { "sustain", 0.85f }, { "release", 0.35f }, { "unison", unison (2) }, { "detune", 0.15f },
            { "lfo1rate", 0.45f } },
          { { 0, "buzz", 0.20f } } },

        { "Hitech Zap", "Harmonic",
          { { "engine", 1.0f },  { "master", 0.84f },{ "morph", 0.20f }, { "growth", 0.20f }, { "speed", 0.85f }, { "buzz", 0.55f }, { "drive", 0.45f },
            { "attack", 0.05f }, { "decay", 0.30f }, { "sustain", 0.60f }, { "release", 0.20f }, { "reverb", 0.10f },
            { "tilt", 0.60f }, { "lfo1sync", 1.0f }, { "lfo1rate", sync (13) }, { "lfo1shape", shape (4) } },
          { { 0, "morph", 0.30f } } },

        { "Psy Squelch", "Harmonic",
          { { "engine", 1.0f },  { "master", 0.86f },{ "morph", 0.15f }, { "growth", 0.10f }, { "speed", 0.95f }, { "buzz", 0.35f }, { "tilt", 0.65f },
            { "drive", 0.30f }, { "attack", 0.02f }, { "decay", 0.25f }, { "sustain", 0.40f }, { "release", 0.15f },
            { "reverb", 0.05f }, { "lfo1sync", 1.0f }, { "lfo1rate", sync (13) }, { "lfo1shape", shape (3) } },
          { { 0, "tilt", -0.30f } } },

        { "Deep Pulse", "Harmonic",
          { { "engine", 1.0f },  { "master", 0.88f },{ "octave", octave (-1) }, { "partials", partials (24) }, { "tilt", 0.20f }, { "morph", 0.10f },
            { "growth", 0.30f }, { "speed", 0.60f }, { "attack", 0.05f }, { "decay", 0.45f }, { "sustain", 0.70f },
            { "release", 0.20f }, { "drive", 0.35f }, { "reverb", 0.0f }, { "width", 0.20f },
            { "lfo1sync", 1.0f }, { "lfo1rate", sync (10) }, { "lfo1shape", shape (2) } },
          { { 0, "growth", 0.25f } } },

        { "Audio Bloom", "Harmonic",
          { { "engine", 1.0f },  { "master", 0.90f },{ "mode", 1.0f }, { "write", 0.85f }, { "memory", 0.50f }, { "root", root (36) }, { "morph", 0.45f },
            { "growth", 0.30f }, { "speed", 0.60f }, { "attack", 0.10f }, { "release", 0.70f }, { "reverb", 0.35f } },
          {} },

        { "Drum Ghosts", "Harmonic",
          { { "engine", 1.0f },  { "master", 1.00f },{ "mode", 1.0f }, { "write", 1.0f }, { "memory", 0.75f }, { "root", root (41) }, { "morph", 0.25f },
            { "growth", 0.20f }, { "speed", 0.80f }, { "bond", 0.30f }, { "attack", 0.02f }, { "release", 0.80f },
            { "reverb", 0.45f }, { "size", 0.80f } },
          {} },
        // ---- v0.2 Morphogen presets (generated)
        { "Bloom Waves", "Pad",
          { { "morph", 0.0f }, { "growth", 0.5f }, { "fade", 0.5f }, { "speed", 0.45f }, { "ring", 0.6f }, { "spread", 0.35f }, { "attack", 0.45f }, { "release", 0.62f }, { "unison", 0.5f }, { "detune", 0.3f }, { "width", 0.75f }, { "reverb", 0.38f }, { "size", 0.7f }, { "master", 0.7f } },
          { { 0, "morph", 0.08f } } },
        { "Spotted Dawn", "Pad",
          { { "morph", 0.2f }, { "growth", 0.6f }, { "fade", 0.45f }, { "ring", 0.7f }, { "spread", 0.3f }, { "attack", 0.5f }, { "release", 0.65f }, { "unison", 1.0f }, { "detune", 0.3f }, { "reverb", 0.42f }, { "tilt", 0.45f }, { "master", 0.68f } },
          { { 0, "spread", 0.12f } } },
        { "Coral Halo", "Pad",
          { { "morph", 0.4f }, { "growth", 0.55f }, { "fade", 0.5f }, { "ring", 0.75f }, { "spread", 0.4f }, { "attack", 0.55f }, { "release", 0.7f }, { "unison", 0.5f }, { "detune", 0.35f }, { "width", 0.85f }, { "reverb", 0.5f }, { "size", 0.8f }, { "master", 0.66f } },
          { { 1, "tilt", 0.15f } } },
        { "Living Glass", "Pad",
          { { "morph", 1.0f }, { "growth", 0.5f }, { "speed", 0.55f }, { "ring", 0.55f }, { "spread", 0.2f }, { "tilt", 0.6f }, { "attack", 0.4f }, { "release", 0.6f }, { "unison", 0.5f }, { "detune", 0.2f }, { "reverb", 0.45f }, { "master", 0.66f } },
          {  } },
        { "Amorphous Sky", "Pad",
          { { "morph", 0.6f }, { "growth", 0.6f }, { "fade", 0.4f }, { "drift", 0.6f }, { "ring", 0.8f }, { "spread", 0.45f }, { "attack", 0.6f }, { "release", 0.75f }, { "unison", 1.0f }, { "detune", 0.45f }, { "width", 0.9f }, { "reverb", 0.55f }, { "size", 0.85f }, { "noise", 0.12f }, { "master", 0.62f } },
          { { 0, "morph", -0.1f } } },
        { "Frozen Choir", "Pad",
          { { "morph", 0.8f }, { "growth", 0.55f }, { "ring", 0.85f }, { "spread", 0.5f }, { "buzz", 0.15f }, { "attack", 0.5f }, { "release", 0.7f }, { "unison", 1.0f }, { "detune", 0.25f }, { "reverb", 0.5f }, { "tilt", 0.35f }, { "master", 0.69f } },
          { { 1, "buzz", 0.12f } } },
        { "Warm Membrane", "Pad",
          { { "morph", 0.1f }, { "growth", 0.65f }, { "ring", 0.7f }, { "spread", 0.6f }, { "tilt", 0.3f }, { "attack", 0.5f }, { "release", 0.6f }, { "unison", 0.5f }, { "detune", 0.2f }, { "reverb", 0.3f }, { "octave", 0.25f }, { "master", 0.74f } },
          {  } },
        { "Breathing Field", "Pad",
          { { "morph", 0.3f }, { "growth", 0.5f }, { "speed", 0.35f }, { "drift", 0.5f }, { "ring", 0.65f }, { "spread", 0.35f }, { "attack", 0.55f }, { "release", 0.7f }, { "noise", 0.2f }, { "reverb", 0.45f }, { "lfo1rate", 0.18f }, { "master", 0.65f } },
          { { 0, "growth", 0.18f } } },
        { "Slow Tides", "Pad",
          { { "morph", 0.0f }, { "growth", 0.45f }, { "speed", 0.2f }, { "gravity", 0.3f }, { "ring", 0.9f }, { "spread", 0.3f }, { "attack", 0.7f }, { "release", 0.8f }, { "reverb", 0.55f }, { "size", 0.9f }, { "unison", 0.5f }, { "detune", 0.3f }, { "master", 0.55f } },
          { { 0, "gravity", 0.2f } } },
        { "Silver Lining", "Pad",
          { { "morph", 0.5f }, { "growth", 0.55f }, { "spread", 0.15f }, { "tilt", 0.65f }, { "ring", 0.6f }, { "attack", 0.45f }, { "release", 0.6f }, { "unison", 1.0f }, { "detune", 0.3f }, { "width", 0.9f }, { "reverb", 0.45f }, { "master", 0.65f } },
          { { 1, "spread", 0.1f } } },
        { "Night Bloom", "Pad",
          { { "morph", 0.9f }, { "growth", 0.6f }, { "fade", 0.55f }, { "spread", 0.55f }, { "tilt", 0.3f }, { "ring", 0.8f }, { "attack", 0.6f }, { "release", 0.8f }, { "reverb", 0.6f }, { "size", 0.9f }, { "noise", 0.1f }, { "master", 0.58f } },
          {  } },
        { "Petal Drift", "Pad",
          { { "morph", 0.25f }, { "growth", 0.5f }, { "drift", 0.8f }, { "ring", 0.7f }, { "spread", 0.35f }, { "attack", 0.5f }, { "release", 0.7f }, { "unison", 0.5f }, { "detune", 0.4f }, { "reverb", 0.4f }, { "lfo2rate", 0.12f }, { "master", 0.71f } },
          { { 1, "drift", -0.25f } } },
        { "Deep Morphogen", "Drone",
          { { "morph", 0.0f }, { "growth", 0.55f }, { "octave", 0.25f }, { "spread", 0.5f }, { "tilt", 0.3f }, { "ring", 0.9f }, { "attack", 0.7f }, { "release", 0.85f }, { "reverb", 0.45f }, { "gravity", 0.2f }, { "master", 0.72f } },
          {  } },
        { "Gravity Sink", "Drone",
          { { "morph", 0.4f }, { "growth", 0.6f }, { "gravity", 0.8f }, { "drift", 0.5f }, { "ring", 0.85f }, { "attack", 0.7f }, { "release", 0.85f }, { "octave", 0.25f }, { "reverb", 0.4f }, { "memory", 0.6f }, { "master", 0.69f } },
          { { 0, "gravity", -0.3f } } },
        { "Undergrowth", "Drone",
          { { "morph", 0.6f }, { "growth", 0.7f }, { "fade", 0.4f }, { "speed", 0.3f }, { "spread", 0.6f }, { "tilt", 0.25f }, { "ring", 0.9f }, { "attack", 0.8f }, { "release", 0.9f }, { "octave", 0.0f }, { "reverb", 0.35f }, { "noise", 0.15f }, { "master", 0.76f } },
          {  } },
        { "Monolith", "Drone",
          { { "morph", 0.8f }, { "growth", 0.55f }, { "speed", 0.25f }, { "spread", 0.45f }, { "ring", 1.0f }, { "attack", 0.75f }, { "release", 0.9f }, { "octave", 0.25f }, { "reverb", 0.5f }, { "size", 0.9f }, { "unison", 1.0f }, { "detune", 0.15f }, { "master", 0.6f } },
          {  } },
        { "Cave Mycel", "Drone",
          { { "morph", 1.0f }, { "growth", 0.6f }, { "memory", 0.85f }, { "drift", 0.4f }, { "ring", 0.85f }, { "spread", 0.55f }, { "tilt", 0.3f }, { "attack", 0.7f }, { "release", 0.85f }, { "octave", 0.25f }, { "reverb", 0.5f }, { "master", 0.68f } },
          { { 0, "drift", 0.2f } } },
        { "Dark Matter Hum", "Drone",
          { { "morph", 0.15f }, { "growth", 0.6f }, { "spread", 0.7f }, { "tilt", 0.2f }, { "buzz", 0.2f }, { "ring", 0.95f }, { "attack", 0.8f }, { "release", 0.9f }, { "octave", 0.0f }, { "drive", 0.2f }, { "reverb", 0.35f }, { "master", 0.72f } },
          {  } },
        { "Ritual Smoke", "Drone",
          { { "morph", 0.45f }, { "growth", 0.55f }, { "drift", 0.7f }, { "speed", 0.3f }, { "ring", 0.9f }, { "spread", 0.4f }, { "noise", 0.3f }, { "attack", 0.8f }, { "release", 0.9f }, { "reverb", 0.6f }, { "size", 0.95f }, { "master", 0.58f } },
          { { 0, "morph", 0.12f } } },
        { "Endless Spiral", "Drone",
          { { "morph", 0.7f }, { "growth", 0.5f }, { "drift", 0.9f }, { "gravity", 0.4f }, { "ring", 0.85f }, { "spread", 0.35f }, { "attack", 0.7f }, { "release", 0.85f }, { "reverb", 0.5f }, { "lfo1rate", 0.1f }, { "master", 0.64f } },
          { { 0, "spread", 0.2f } } },
        { "Spore Rain", "Texture",
          { { "morph", 0.2f }, { "growth", 0.3f }, { "speed", 0.75f }, { "ring", 0.35f }, { "spread", 0.25f }, { "tilt", 0.6f }, { "attack", 0.3f }, { "release", 0.6f }, { "reverb", 0.5f }, { "width", 0.9f }, { "master", 0.68f } },
          {  } },
        { "Cell Division", "Texture",
          { { "morph", 0.35f }, { "growth", 0.4f }, { "speed", 0.85f }, { "diffusion", 0.3f }, { "ring", 0.3f }, { "spread", 0.3f }, { "attack", 0.3f }, { "release", 0.5f }, { "reverb", 0.4f }, { "master", 0.73f } },
          { { 0, "diffusion", 0.15f } } },
        { "Neural Weather", "Texture",
          { { "morph", 1.0f }, { "growth", 0.45f }, { "speed", 0.65f }, { "drift", 0.7f }, { "ring", 0.45f }, { "spread", 0.35f }, { "noise", 0.2f }, { "attack", 0.4f }, { "release", 0.6f }, { "reverb", 0.45f }, { "lfo1shape", 1.0f }, { "lfo1rate", 0.4f }, { "master", 0.65f } },
          { { 0, "morph", 0.12f } } },
        { "Crystal Lattice", "Texture",
          { { "morph", 0.8f }, { "growth", 0.4f }, { "speed", 0.6f }, { "spread", 0.1f }, { "tilt", 0.7f }, { "ring", 0.4f }, { "attack", 0.35f }, { "release", 0.6f }, { "reverb", 0.5f }, { "width", 0.95f }, { "master", 0.6f } },
          {  } },
        { "Microbe Choir", "Texture",
          { { "morph", 0.55f }, { "growth", 0.5f }, { "speed", 0.8f }, { "ring", 0.25f }, { "buzz", 0.25f }, { "spread", 0.35f }, { "attack", 0.4f }, { "release", 0.5f }, { "unison", 0.5f }, { "detune", 0.3f }, { "reverb", 0.35f }, { "master", 0.72f } },
          { { 1, "buzz", 0.15f } } },
        { "Reaction Front", "Texture",
          { { "morph", 0.15f }, { "growth", 0.55f }, { "speed", 0.9f }, { "gravity", 0.6f }, { "ring", 0.4f }, { "spread", 0.4f }, { "attack", 0.3f }, { "release", 0.55f }, { "reverb", 0.4f }, { "master", 0.72f } },
          { { 0, "gravity", 0.3f } } },
        { "Turing Garden", "Texture",
          { { "morph", 0.45f }, { "growth", 0.5f }, { "diffusion", 0.65f }, { "memory", 0.8f }, { "write", 0.6f }, { "ring", 0.5f }, { "spread", 0.35f }, { "attack", 0.45f }, { "release", 0.65f }, { "reverb", 0.5f }, { "size", 0.85f }, { "master", 0.6f } },
          {  } },
        { "Chemical Rain", "Texture",
          { { "morph", 0.8f }, { "growth", 0.35f }, { "speed", 0.7f }, { "ring", 0.3f }, { "spread", 0.2f }, { "tilt", 0.65f }, { "noise", 0.25f }, { "attack", 0.2f }, { "release", 0.55f }, { "reverb", 0.55f }, { "master", 0.62f } },
          { { 0, "growth", 0.2f } } },
        { "Glitch Moss", "Texture",
          { { "morph", 0.95f }, { "growth", 0.3f }, { "speed", 0.95f }, { "ring", 0.15f }, { "spread", 0.3f }, { "buzz", 0.3f }, { "attack", 0.2f }, { "release", 0.4f }, { "reverb", 0.3f }, { "lfo1sync", 1.0f }, { "lfo1rate", 0.8667f }, { "lfo1shape", 1.0f }, { "master", 0.78f } },
          { { 0, "tilt", 0.25f } } },
        { "Fluid Memory", "Texture",
          { { "morph", 0.3f }, { "growth", 0.55f }, { "memory", 1.0f }, { "drift", 0.6f }, { "ring", 0.6f }, { "spread", 0.4f }, { "attack", 0.5f }, { "release", 0.7f }, { "reverb", 0.45f }, { "master", 0.73f } },
          {  } },
        { "Glass Spore", "Pluck",
          { { "morph", 0.2f }, { "growth", 0.35f }, { "speed", 0.75f }, { "ring", 0.35f }, { "spread", 0.15f }, { "tilt", 0.6f }, { "seed", 0.9f }, { "onset", 0.0f }, { "attack", 0.0f }, { "decay", 0.35f }, { "sustain", 0.0f }, { "release", 0.4f }, { "reverb", 0.3f }, { "master", 0.9f } },
          {  } },
        { "Morph Bell", "Pluck",
          { { "morph", 0.4f }, { "growth", 0.45f }, { "spread", 0.05f }, { "tilt", 0.55f }, { "ring", 0.5f }, { "attack", 0.0f }, { "decay", 0.5f }, { "sustain", 0.1f }, { "release", 0.55f }, { "reverb", 0.35f }, { "seed", 0.85f }, { "master", 0.86f } },
          {  } },
        { "Kalimba Cell", "Pluck",
          { { "morph", 0.0f }, { "growth", 0.4f }, { "speed", 0.7f }, { "spread", 0.25f }, { "ring", 0.3f }, { "attack", 0.0f }, { "decay", 0.3f }, { "sustain", 0.0f }, { "release", 0.3f }, { "reverb", 0.25f }, { "onset", 0.0f }, { "master", 0.96f } },
          {  } },
        { "Ice Drops", "Pluck",
          { { "morph", 0.8f }, { "growth", 0.35f }, { "spread", 0.1f }, { "tilt", 0.7f }, { "ring", 0.35f }, { "attack", 0.0f }, { "decay", 0.25f }, { "sustain", 0.0f }, { "release", 0.35f }, { "reverb", 0.45f }, { "width", 0.9f }, { "master", 0.91f } },
          {  } },
        { "Mallet Organism", "Pluck",
          { { "morph", 0.5f }, { "growth", 0.45f }, { "spread", 0.35f }, { "buzz", 0.2f }, { "ring", 0.4f }, { "attack", 0.0f }, { "decay", 0.4f }, { "sustain", 0.15f }, { "release", 0.4f }, { "reverb", 0.3f }, { "master", 0.96f } },
          {  } },
        { "Temple Gong", "Pluck",
          { { "morph", 0.6f }, { "growth", 0.5f }, { "spread", 0.05f }, { "tilt", 0.4f }, { "ring", 0.9f }, { "attack", 0.0f }, { "decay", 0.7f }, { "sustain", 0.2f }, { "release", 0.8f }, { "reverb", 0.5f }, { "octave", 0.25f }, { "master", 0.72f } },
          {  } },
        { "Seed Pop", "Pluck",
          { { "morph", 1.0f }, { "growth", 0.3f }, { "speed", 0.85f }, { "spread", 0.3f }, { "ring", 0.2f }, { "attack", 0.0f }, { "decay", 0.2f }, { "sustain", 0.0f }, { "release", 0.2f }, { "reverb", 0.2f }, { "seed", 1.0f }, { "onset", 0.0f }, { "master", 0.95f } },
          {  } },
        { "Reed Morphogen", "Lead",
          { { "morph", 0.35f }, { "growth", 0.55f }, { "spread", 0.3f }, { "buzz", 0.45f }, { "ring", 0.35f }, { "attack", 0.12f }, { "sustain", 0.85f }, { "release", 0.35f }, { "unison", 0.5f }, { "detune", 0.15f }, { "reverb", 0.2f }, { "lfo1rate", 0.45f }, { "master", 0.87f } },
          { { 0, "buzz", 0.15f } } },
        { "Organic Saw", "Lead",
          { { "morph", 0.2f }, { "growth", 0.65f }, { "spread", 0.15f }, { "tilt", 0.75f }, { "buzz", 0.35f }, { "ring", 0.3f }, { "attack", 0.05f }, { "sustain", 0.8f }, { "release", 0.25f }, { "unison", 1.0f }, { "detune", 0.3f }, { "drive", 0.25f }, { "reverb", 0.15f }, { "master", 0.78f } },
          {  } },
        { "Hitech Bloom", "Lead",
          { { "morph", 0.15f }, { "growth", 0.4f }, { "speed", 0.9f }, { "spread", 0.2f }, { "tilt", 0.7f }, { "buzz", 0.5f }, { "ring", 0.15f }, { "attack", 0.03f }, { "decay", 0.3f }, { "sustain", 0.6f }, { "release", 0.15f }, { "drive", 0.4f }, { "reverb", 0.08f }, { "lfo1sync", 1.0f }, { "lfo1rate", 0.8667f }, { "lfo1shape", 1.0f }, { "master", 0.82f } },
          { { 0, "morph", 0.25f } } },
        { "Psy Morph Squelch", "Lead",
          { { "morph", 0.1f }, { "growth", 0.35f }, { "speed", 0.95f }, { "spread", 0.25f }, { "tilt", 0.6f }, { "buzz", 0.35f }, { "ring", 0.1f }, { "attack", 0.02f }, { "decay", 0.25f }, { "sustain", 0.45f }, { "release", 0.12f }, { "drive", 0.3f }, { "reverb", 0.05f }, { "lfo1sync", 1.0f }, { "lfo1rate", 0.8667f }, { "lfo1shape", 0.75f }, { "master", 0.86f } },
          { { 0, "tilt", -0.3f } } },
        { "Whistling Cell", "Lead",
          { { "morph", 0.8f }, { "growth", 0.45f }, { "spread", 0.05f }, { "tilt", 0.5f }, { "ring", 0.3f }, { "attack", 0.15f }, { "sustain", 0.8f }, { "release", 0.3f }, { "reverb", 0.3f }, { "lfo1rate", 0.5f }, { "master", 0.8f } },
          { { 0, "spread", 0.08f } } },
        { "Morph Sub", "Bass",
          { { "morph", 0.0f }, { "growth", 0.5f }, { "octave", 0.25f }, { "spread", 0.6f }, { "tilt", 0.2f }, { "ring", 0.2f }, { "attack", 0.02f }, { "decay", 0.45f }, { "sustain", 0.7f }, { "release", 0.15f }, { "reverb", 0.0f }, { "width", 0.15f }, { "master", 0.94f } },
          {  } },
        { "Rubber Cell Bass", "Bass",
          { { "morph", 0.2f }, { "growth", 0.45f }, { "octave", 0.25f }, { "spread", 0.45f }, { "tilt", 0.4f }, { "buzz", 0.3f }, { "ring", 0.15f }, { "attack", 0.02f }, { "decay", 0.35f }, { "sustain", 0.5f }, { "release", 0.12f }, { "drive", 0.35f }, { "reverb", 0.0f }, { "width", 0.2f }, { "lfo1sync", 1.0f }, { "lfo1rate", 0.6667f }, { "lfo1shape", 0.5f }, { "master", 0.93f } },
          { { 0, "growth", 0.2f } } },
        { "Growling Colony", "Bass",
          { { "morph", 0.35f }, { "growth", 0.6f }, { "octave", 0.25f }, { "spread", 0.35f }, { "buzz", 0.45f }, { "ring", 0.2f }, { "attack", 0.02f }, { "decay", 0.4f }, { "sustain", 0.65f }, { "release", 0.15f }, { "drive", 0.45f }, { "reverb", 0.0f }, { "width", 0.25f }, { "master", 0.85f } },
          { { 0, "buzz", 0.15f } } },
        { "Deep Root", "Bass",
          { { "morph", 0.6f }, { "growth", 0.55f }, { "octave", 0.0f }, { "spread", 0.7f }, { "tilt", 0.25f }, { "ring", 0.3f }, { "attack", 0.03f }, { "decay", 0.5f }, { "sustain", 0.75f }, { "release", 0.2f }, { "drive", 0.2f }, { "reverb", 0.0f }, { "width", 0.1f }, { "master", 0.99f } },
          {  } },
        { "Groove Bloom", "Pulse",
          { { "morph", 0.2f }, { "growth", 0.4f }, { "pulse", 0.5f }, { "seed", 0.7f }, { "ring", 0.35f }, { "spread", 0.3f }, { "attack", 0.3f }, { "release", 0.6f }, { "reverb", 0.35f }, { "master", 0.74f } },
          {  } },
        { "Sixteenth Spores", "Pulse",
          { { "morph", 0.15f }, { "growth", 0.3f }, { "pulse", 0.1667f }, { "seed", 0.55f }, { "speed", 0.8f }, { "ring", 0.2f }, { "spread", 0.25f }, { "tilt", 0.6f }, { "attack", 0.2f }, { "release", 0.5f }, { "reverb", 0.3f }, { "master", 0.7f } },
          {  } },
        { "Eighth Garden", "Pulse",
          { { "morph", 0.4f }, { "growth", 0.45f }, { "pulse", 0.3333f }, { "seed", 0.65f }, { "ring", 0.35f }, { "spread", 0.35f }, { "attack", 0.3f }, { "release", 0.6f }, { "reverb", 0.4f }, { "width", 0.85f }, { "master", 0.71f } },
          {  } },
        { "Bar Blossom", "Pulse",
          { { "morph", 0.6f }, { "growth", 0.55f }, { "pulse", 0.8333f }, { "seed", 0.9f }, { "ring", 0.7f }, { "spread", 0.4f }, { "attack", 0.5f }, { "release", 0.7f }, { "reverb", 0.5f }, { "size", 0.8f }, { "master", 0.7f } },
          {  } },
        { "Offbeat Organism", "Pulse",
          { { "morph", 1.0f }, { "growth", 0.4f }, { "pulse", 0.3333f }, { "seed", 0.6f }, { "speed", 0.75f }, { "buzz", 0.2f }, { "ring", 0.25f }, { "spread", 0.3f }, { "attack", 0.25f }, { "release", 0.5f }, { "reverb", 0.3f }, { "lfo1sync", 1.0f }, { "lfo1rate", 0.6667f }, { "lfo1shape", 0.25f }, { "master", 0.77f } },
          { { 0, "tilt", 0.2f } } },
        { "Morphogen FX", "Audio In",
          { { "mode", 1.0f }, { "write", 0.6f }, { "memory", 0.4f }, { "morph", 0.0f }, { "growth", 0.5f }, { "root", 0.4375f }, { "ring", 0.5f }, { "spread", 0.35f }, { "attack", 0.1f }, { "release", 0.7f }, { "reverb", 0.3f }, { "master", 0.82f } },
          {  } },
        { "Kick Bloom", "Audio In",
          { { "mode", 1.0f }, { "write", 0.85f }, { "memory", 0.5f }, { "morph", 0.2f }, { "growth", 0.45f }, { "root", 0.25f }, { "onset", 0.1f }, { "ring", 0.4f }, { "spread", 0.45f }, { "attack", 0.05f }, { "release", 0.7f }, { "reverb", 0.35f }, { "master", 0.85f } },
          {  } },
        { "Vocal Afterlife", "Audio In",
          { { "mode", 1.0f }, { "write", 0.75f }, { "memory", 0.7f }, { "morph", 0.4f }, { "growth", 0.55f }, { "root", 0.5f }, { "onset", 0.3f }, { "ring", 0.8f }, { "spread", 0.3f }, { "attack", 0.2f }, { "release", 0.85f }, { "reverb", 0.5f }, { "size", 0.85f }, { "master", 0.77f } },
          {  } },
        { "Loop Memory", "Audio In",
          { { "mode", 1.0f }, { "write", 1.0f }, { "memory", 0.9f }, { "morph", 1.0f }, { "growth", 0.5f }, { "root", 0.3542f }, { "ring", 0.6f }, { "spread", 0.4f }, { "attack", 0.1f }, { "release", 0.8f }, { "reverb", 0.4f }, { "master", 0.79f } },
          {  } },
    };
    return presets;
}

} // namespace bloom
