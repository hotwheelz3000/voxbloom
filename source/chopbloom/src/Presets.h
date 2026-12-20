// ChopBloom - factory presets, guide rhythms and the pattern library.
// Presets hold slicing, feel, effects and step layout only. They never load audio.
#pragma once
#include <vector>
#include <cmath>

namespace cb
{
inline float clamp01 (float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

struct FactoryPreset
{
    const char* name = "";
    const char* category = "";
    int sliceMode = 0, count = 16, gridDiv = 16, length = 16;
    float sens = 0.6f, swing = 0, chance = 1, nudge = 0, randPitch = 0, gate = 1, tight = 0;
    float crushBits = 0.5f, crushRate = 0.2f, crushTone = 0.8f, crushLevel = -3;
    int delayDiv = 2;
    float feedback = 0.3f, verb = 0.4f, spaceLevel = -4;
    unsigned seed = 1;
    int crushEvery = 0, spaceEvery = 0; // every Nth step goes to that bus (0 = none)
    int guide = 0;                      // guide rhythm the layout follows
    int rhythm = -1;                    // pattern library entry, -1 = seeded shuffle, -2 = in order
};

// Guide rhythms: x = always a hit (and the punchiest slices go there), o = often, . = rarely
struct Guide { const char* name; const char* steps; };
inline const Guide guides[] = {
    { "Off",             "oooooooooooooooo" },
    { "Kick",            "x...x...x...x..." },
    { "Boom Bap",        "x.....x...x....." },
    { "Half-time",       "x.........o....." },
    { "Trap",            "x......x..x....." },
    { "Breakbeat",       "x.x.......x.o..." },
};
constexpr int numGuides = (int) (sizeof (guides) / sizeof (guides[0]));

// Pattern library: . off, x hit, 2-4 ratchet, r reverse, f fade out, i fade in
struct Rhythm { const char* name; const char* steps; };
inline const Rhythm rhythms[] = {
    { "Straight 16ths",  "xxxxxxxxxxxxxxxx" },
    { "Eighths",         "x.x.x.x.x.x.x.x." },
    { "Four on the Floor","x...x...x...x..." },
    { "Boom Bap",        "x..x..x.x.x..x.." },
    { "Half-time",       "x...x.....x..x.." },
    { "Trap Rolls",      "x..x..x.x3x.x.4x" },
    { "Breakbeat",       "x.x..x.xx.x..x.x" },
    { "Dembow",          "x..x..x.x..x..x." },
    { "Garage Skip",     "x..x.x..x.xx..x." },
    { "Offbeats",        ".x.x.x.x.x.x.x.x" },
    { "Stutter",         "x2x.x2x.x2x.x4x." },
    { "Gallop",          "xx.xxx.xxx.xxx.x" },
    { "Sparse",          "x.......x...x..." },
    { "Build-up",        "x...x...x.x.2222" },
    { "Reverse Tails",   "x..r..x.x..r..xr" },
    { "Fade Swells",     "i..xi..xi..xi.fx" },
};
constexpr int numRhythms = (int) (sizeof (rhythms) / sizeof (rhythms[0]));

inline const std::vector<FactoryPreset>& factoryPresets()
{
    static const std::vector<FactoryPreset> list = [] {
        std::vector<FactoryPreset> v;
        auto add = [&] (const char* name, const char* cat, int mode, int cnt, int grd, int len, float sens, float swing,
                        float chance, float nudge, float rp, float gate, float bits, float rate, float tone, float cLv, int dd,
                        float fb, float verb, float sLv, unsigned seed, int cE, int sE, int guide, int rhythm, float tight = 0) {
            FactoryPreset p;
            p.name = name; p.category = cat; p.sliceMode = mode; p.count = cnt; p.gridDiv = grd; p.length = len;
            p.sens = sens; p.swing = swing; p.chance = chance; p.nudge = nudge; p.randPitch = rp; p.gate = gate; p.tight = tight;
            p.crushBits = bits; p.crushRate = rate; p.crushTone = tone; p.crushLevel = cLv; p.delayDiv = dd;
            p.feedback = fb; p.verb = verb; p.spaceLevel = sLv; p.seed = seed; p.crushEvery = cE; p.spaceEvery = sE;
            p.guide = guide; p.rhythm = rhythm;
            v.push_back (p);
        };
        //   name               category     mode cnt grd len sens  swing chance nudge rp   gate  bits rate tone  cLv dd fb    verb  sLv seed cE sE gd rhy
        add ("Init",            "Basics",    0, 16, 16, 16, 0.6f, 0,    1,    0,    0,   1,    0.5f,0.2f,0.8f, -3, 2, 0.30f,0.40f, -4, 1,   0, 0, 0, -2);
        add ("Fresh Chop",      "Basics",    0, 16, 16, 16, 0.6f, 0,    1,    0,    0,   1,    0.5f,0.2f,0.8f, -3, 2, 0.30f,0.40f, -4, 2,   0, 0, 0, -1);
        add ("Boom Bap Flip",   "Drums",     0, 16, 16, 16, 0.6f, 0.35f,1,    0.1f, 0,   0.83f,0.4f,0.2f,0.6f, -2, 1, 0.30f,0.50f, -6, 7,   5, 0, 2, -1, 0.3f);
        add ("Trap Stutter",    "Trap",      0, 16, 16, 16, 0.7f, 0,    0.95f,0,    0.1f,0.66f,0.6f,0.4f,0.7f, -3, 0, 0.25f,0.30f, -6, 12,  7, 0, 4, 5, 0.4f);
        add ("House Cut-Up",    "House",     2, 16, 16, 16, 0.5f, 0.1f, 1,    0,    0,   0.92f,0.3f,0.1f,0.9f, -4, 2, 0.35f,0.40f, -4, 3,   0, 4, 1, -1);
        add ("Jungle Splice",   "Drums",     0, 16, 16, 32, 0.6f, 0,    0.9f, 0.05f,0,   0.75f,0.7f,0.5f,0.6f, -2, 1, 0.20f,0.30f, -8, 21,  6, 0, 5, -1, 0.3f);
        add ("Smooth Chop",     "Melodic",   3, 8,  16, 16, 0.5f, 0.2f, 1,    0,    0.1f,1,    0.2f,0.1f,0.5f, -6, 2, 0.40f,0.70f, -2, 33,  0, 3, 0, -1);
        add ("Melody Shuffle",  "Melodic",   2, 16, 16, 16, 0.5f, 0,    1,    0,    0.2f,0.75f,0.4f,0.2f,0.7f, -4, 3, 0.45f,0.60f, -3, 40,  0, 5, 0, -1);
        add ("Bass Rearrange",  "Bass",      0, 16, 16, 16, 0.6f, 0,    0.9f, 0,    0,   0.83f,0.5f,0.3f,0.4f, -3, 1, 0.20f,0.20f, -8, 51,  0, 0, 3, -1, 0.2f);
        add ("Grain Cloud",     "Cinematic", 3, 32, 16, 32, 0.5f, 0,    0.85f,0.2f, 0.3f,0.58f,0.3f,0.1f,0.6f, -6, 3, 0.55f,0.80f, 0,  64,  0, 2, 0, -1);
        add ("Glitch Machine",  "Glitch",    0, 16, 32, 16, 0.8f, 0,    0.8f, 0,    0.2f,0.5f, 0.8f,0.7f,0.5f, 0,  0, 0.30f,0.30f, -6, 77,  3, 7, 0, 10, 0.5f);
        add ("Soul Flip",       "Melodic",   0, 16, 16, 16, 0.6f, 0.3f, 1,    0.1f, 0,   0.92f,0.5f,0.3f,0.4f, -3, 2, 0.30f,0.50f, -5, 88,  4, 0, 2, -1);
        add ("Lofi Daydream",   "Lofi",      0, 16, 16, 16, 0.5f, 0.4f, 0.95f,0.15f,0,   1,    0.6f,0.4f,0.3f, -2, 2, 0.35f,0.60f, -4, 91,  2, 6, 2, -1);
        add ("Garage Swing",    "House",     0, 16, 16, 16, 0.6f, 0.55f,1,    0,    0,   0.83f,0.4f,0.2f,0.8f, -4, 1, 0.30f,0.40f, -5, 102, 0, 4, 0, 8);
        add ("Mashup",          "Basics",    0, 16, 16, 16, 0.6f, 0.15f,1,    0,    0,   0.83f,0.5f,0.3f,0.6f, -4, 2, 0.30f,0.50f, -5, 115, 6, 5, 1, -1);
        add ("Ratchet Rush",    "Glitch",    0, 16, 16, 16, 0.7f, 0,    1,    0,    0,   0.58f,0.6f,0.4f,0.7f, -3, 0, 0.25f,0.20f, -8, 123, 4, 0, 0, 13, 0.4f);
        add ("Reverse Dream",   "Cinematic", 3, 16, 16, 16, 0.5f, 0,    1,    0,    0.15f,1,   0.3f,0.1f,0.5f, -6, 3, 0.50f,0.80f, 0,  131, 0, 2, 0, 14);
        add ("Tight Grid",      "Drums",     2, 16, 16, 16, 0.5f, 0,    1,    0,    0,   0.32f,0.5f,0.2f,0.8f, -4, 1, 0.20f,0.20f, -10,144, 0, 0, 1, 0, 0.8f);
        add ("Loose Hands",     "Lofi",      0, 16, 16, 16, 0.5f, 0.3f, 0.8f, 0.5f, 0.1f,0.92f,0.5f,0.3f,0.4f, -3, 2, 0.35f,0.50f, -4, 155, 5, 7, 0, -1);
        add ("Crushed Breaks",  "Drums",     0, 16, 16, 16, 0.6f, 0.1f, 1,    0,    0,   0.83f,0.9f,0.6f,0.4f, -1, 1, 0.25f,0.30f, -6, 166, 2, 0, 5, 6, 0.3f);

        // generated families: each name gets the family's character plus its own seed and small variations
        struct Family { const char* cat; int mode, cnt, grd; float sens, swing, chance, nudge, rp, gate, tight, bits, rate, tone; int dd; float fb, verb; int cE, sE, guide; std::vector<const char*> names; };
        const std::vector<Family> families = {
            { "Drums",     0, 16, 16, 0.6f, 0.1f, 1.0f, 0.05f, 0.0f, 0.85f, 0.3f, 0.5f, 0.3f, 0.6f, 1, 0.25f, 0.30f, 6, 0, 2,
              { "Dusty Snares", "Hat Shuffle", "Kick Juggler", "Rim Rider", "Break Remix", "Ghost Notes", "Pocket Groove", "Snare Rush", "Drum Collage", "Room Hits" } },
            { "Trap",      0, 16, 16, 0.7f, 0.0f, 0.95f, 0.0f, 0.1f, 0.7f, 0.4f, 0.6f, 0.4f, 0.7f, 0, 0.25f, 0.25f, 7, 0, 4,
              { "808 Slide", "Triplet Rain", "Hi-Hat Storm", "Drill Steps", "Night Shift", "Cold Roll", "Phonk Chop", "Stair Rolls", "Dark Bounce", "Trap Choir" } },
            { "House",     2, 16, 16, 0.5f, 0.15f, 1.0f, 0.0f, 0.0f, 0.85f, 0.2f, 0.3f, 0.1f, 0.9f, 2, 0.35f, 0.40f, 0, 4, 1,
              { "Warehouse", "Disco Cut", "Filter House", "Deep Cuts", "Piano Stabs", "Tech Shuffle", "Sunrise", "Organ Chop", "Club Edit", "Funky Snips" } },
            { "Melodic",   3, 16, 16, 0.5f, 0.1f, 1.0f, 0.0f, 0.2f, 0.95f, 0.0f, 0.3f, 0.1f, 0.6f, 3, 0.45f, 0.60f, 0, 5, 0,
              { "New Progression", "Chord Hopper", "Arp Maker", "Keys Rewrite", "Guitar Bits", "Pluck Garden", "Harp Steps", "Bell Tower", "Synth Snips", "Piano Puzzle" } },
            { "Vocal",     1, 16, 16, 0.6f, 0.05f, 0.95f, 0.05f, 0.1f, 0.9f, 0.2f, 0.4f, 0.2f, 0.6f, 2, 0.40f, 0.65f, 0, 3, 0,
              { "Vocal Chops", "Syllable Stack", "Choir Cuts", "Hook Maker", "Breath Rhythm", "Phrase Flip", "Chant Loop", "Ad-lib Spray", "Word Salad", "Gospel Cuts" } },
            { "Bass",      0, 16, 16, 0.6f, 0.0f, 0.95f, 0.0f, 0.0f, 0.75f, 0.2f, 0.6f, 0.4f, 0.4f, 1, 0.20f, 0.20f, 4, 0, 3,
              { "Growl Cuts", "Sub Steps", "Wobble Chop", "Reese Slicer", "Bass Riddle", "Low Rider", "Neuro Bits", "Riddim Steps", "Dub Pulse", "Bass Collage" } },
            { "Glitch",    2, 16, 32, 0.8f, 0.0f, 0.8f, 0.0f, 0.25f, 0.5f, 0.5f, 0.8f, 0.7f, 0.5f, 0, 0.30f, 0.30f, 3, 7, 0,
              { "Data Bend", "Buffer Error", "Pixel Rain", "Broken Tape", "Machine Talk", "Static Dance", "Circuit Bent", "Micro Edits", "Byte Crush", "Signal Loss" } },
            { "Lofi",      0, 16, 16, 0.5f, 0.4f, 0.9f, 0.2f, 0.05f, 0.95f, 0.1f, 0.65f, 0.45f, 0.3f, 2, 0.35f, 0.55f, 2, 6, 2,
              { "Rainy Window", "Tape Memories", "Late Bus", "Coffee Cuts", "Vinyl Dust", "Sleepy Keys", "Warm Static", "Old Photos", "Sunday Chop", "Bedroom Beat" } },
        };
        unsigned seed = 1000;
        for (const auto& f : families)
            for (int i = 0; i < (int) f.names.size(); ++i)
            {
                const float t = i / 9.0f;
                const int rhythm = (i % 3 == 2) ? (int) ((seed * 7u) % (unsigned) numRhythms) : -1;
                add (f.names[(size_t) i], f.cat, f.mode, i % 4 == 3 ? 8 : f.cnt, f.grd, i % 5 == 4 ? 32 : 16,
                     f.sens + 0.1f * std::sin (i * 1.3f), clamp01 (f.swing + 0.08f * (t - 0.5f)), clamp01 (f.chance - 0.05f * (i % 3)),
                     clamp01 (f.nudge + 0.05f * (i % 2)), clamp01 (f.rp + 0.05f * ((i + 1) % 3 == 0)), clamp01 (f.gate - 0.1f * (i % 4) * 0.5f),
                     f.bits, f.rate, f.tone, -3.0f, (f.dd + i) % 4, f.fb, f.verb, -4.0f, seed++, f.cE, f.sE, f.guide, rhythm, f.tight);
            }
        return v;
    }();
    return list;
}

inline int numFactoryPresets() { return (int) factoryPresets().size(); }
} // namespace cb
