// ChopBloom - factory presets
#pragma once

namespace cb
{
struct FactoryPreset
{
    const char* name;
    int loops[4];          // demo loop ids, -1 = empty slot
    int sliceMode, count, gridDiv, length;
    float sens, swing, chance, nudge, randPitch, tighten;
    float crushBits, crushRate, crushTone, crushLevel;
    int delayDiv;
    float feedback, verb, spaceLevel;
    unsigned seed;
    int crushEvery, spaceEvery; // every Nth step goes to that bus (0 = none)
};

inline const FactoryPreset factoryPresets[] = {
    // name                 loops               mode cnt grd len  sens  swing chance nudge rp   tight  bits rate tone  cLv  dd  fb    verb  sLv  seed  cE sE
    { "Fresh Chop",         { 0, -1, -1, -1 },  0,  16, 16, 16, 0.6f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.5f, 0.2f, 0.8f, -3, 2, 0.30f, 0.40f, -4, 1,    0, 0 },
    { "Boom Bap Flip",      { 0, 4, -1, -1 },   0,  16, 16, 16, 0.6f, 0.35f,1.0f, 0.1f, 0.0f, 0.2f, 0.4f, 0.2f, 0.6f, -2, 1, 0.30f, 0.50f, -6, 7,    5, 0 },
    { "Trap Stutter",       { 1, 6, -1, -1 },   0,  16, 16, 16, 0.7f, 0.0f, 0.95f,0.0f, 0.1f, 0.4f, 0.6f, 0.4f, 0.7f, -3, 0, 0.25f, 0.30f, -6, 12,   7, 0 },
    { "House Cut-Up",       { 2, 5, -1, -1 },   2,  16, 16, 16, 0.5f, 0.1f, 1.0f, 0.0f, 0.0f, 0.1f, 0.3f, 0.1f, 0.9f, -4, 2, 0.35f, 0.40f, -4, 3,    0, 4 },
    { "Jungle Splice",      { 3, 6, -1, -1 },   0,  16, 16, 32, 0.6f, 0.0f, 0.9f, 0.05f,0.0f, 0.3f, 0.7f, 0.5f, 0.6f, -2, 1, 0.20f, 0.30f, -8, 21,   6, 0 },
    { "Velvet Keys",        { 4, -1, -1, -1 },  3,  8,  16, 16, 0.5f, 0.2f, 1.0f, 0.0f, 0.1f, 0.0f, 0.2f, 0.1f, 0.5f, -6, 2, 0.40f, 0.70f, -2, 33,   0, 3 },
    { "Arp Shuffle",        { 5, 7, -1, -1 },   2,  16, 16, 16, 0.5f, 0.0f, 1.0f, 0.0f, 0.2f, 0.3f, 0.4f, 0.2f, 0.7f, -4, 3, 0.45f, 0.60f, -3, 40,   0, 5 },
    { "Sub Rearrange",      { 6, 1, -1, -1 },   0,  16, 16, 16, 0.6f, 0.0f, 0.9f, 0.0f, 0.0f, 0.2f, 0.5f, 0.3f, 0.4f, -3, 1, 0.20f, 0.20f, -8, 51,   0, 0 },
    { "Glass Grains",       { 7, -1, -1, -1 },  3,  32, 16, 32, 0.5f, 0.0f, 0.85f,0.2f, 0.3f, 0.5f, 0.3f, 0.1f, 0.6f, -6, 3, 0.55f, 0.80f, 0,  64,   0, 2 },
    { "Glitch Machine",     { 8, 1, -1, -1 },   0,  16, 32, 16, 0.8f, 0.0f, 0.8f, 0.0f, 0.2f, 0.6f, 0.8f, 0.7f, 0.5f, 0,  0, 0.30f, 0.30f, -6, 77,   3, 7 },
    { "Soul Sampler",       { 9, 0, -1, -1 },   0,  16, 16, 16, 0.6f, 0.3f, 1.0f, 0.1f, 0.0f, 0.1f, 0.5f, 0.3f, 0.4f, -3, 2, 0.30f, 0.50f, -5, 88,   4, 0 },
    { "Lofi Daydream",      { 10, 9, 7, -1 },   0,  16, 16, 16, 0.5f, 0.4f, 0.95f,0.15f,0.0f, 0.0f, 0.6f, 0.4f, 0.3f, -2, 2, 0.35f, 0.60f, -4, 91,   2, 6 },
    { "Garage Swing",       { 11, 5, -1, -1 },  0,  16, 16, 16, 0.6f, 0.55f,1.0f, 0.0f, 0.0f, 0.2f, 0.4f, 0.2f, 0.8f, -4, 1, 0.30f, 0.40f, -5, 102,  0, 4 },
    { "Four Loop Mashup",   { 0, 2, 4, 6 },     0,  16, 16, 16, 0.6f, 0.15f,1.0f, 0.0f, 0.0f, 0.2f, 0.5f, 0.3f, 0.6f, -4, 2, 0.30f, 0.50f, -5, 115,  6, 5 },
    { "Ratchet Rush",       { 3, 8, -1, -1 },   0,  16, 16, 16, 0.7f, 0.0f, 1.0f, 0.0f, 0.0f, 0.5f, 0.6f, 0.4f, 0.7f, -3, 0, 0.25f, 0.20f, -8, 123,  4, 0 },
    { "Reverse Dream",      { 4, 7, -1, -1 },   3,  16, 16, 16, 0.5f, 0.0f, 1.0f, 0.0f, 0.15f,0.0f, 0.3f, 0.1f, 0.5f, -6, 3, 0.50f, 0.80f, 0,  131,  0, 2 },
    { "Tight Grid",         { 2, -1, -1, -1 },  2,  16, 16, 16, 0.5f, 0.0f, 1.0f, 0.0f, 0.0f, 0.8f, 0.5f, 0.2f, 0.8f, -4, 1, 0.20f, 0.20f, -10,144,  0, 0 },
    { "Loose Hands",        { 10, 4, -1, -1 },  0,  16, 16, 16, 0.5f, 0.3f, 0.8f, 0.5f, 0.1f, 0.1f, 0.5f, 0.3f, 0.4f, -3, 2, 0.35f, 0.50f, -4, 155,  5, 7 },
    { "Crushed Breaks",     { 3, 10, -1, -1 },  0,  16, 16, 16, 0.6f, 0.1f, 1.0f, 0.0f, 0.0f, 0.2f, 0.9f, 0.6f, 0.4f, -1, 1, 0.25f, 0.30f, -6, 166,  2, 0 },
    { "Empty Slate",        { -1, -1, -1, -1 }, 0,  16, 16, 16, 0.6f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.5f, 0.2f, 0.8f, -3, 2, 0.30f, 0.40f, -4, 1,    0, 0 },
};
constexpr int numFactoryPresets = (int) (sizeof (factoryPresets) / sizeof (factoryPresets[0]));
} // namespace cb
