// BeatBloom - factory presets
#pragma once

namespace vb
{
struct FactoryPreset
{
    const char* name;
    const char* category;
    float low; int lowMode;        // dB, 0 = 50 Hz / 1 = 80 Hz / 2 = 120 Hz
    float high; int highMode;      // dB, 0 = Snap 4k / 1 = Air 8k / 2 = Sheen 12k
    float compress; int compMode;  // 0-10, 0 Glue / 1 Smash / 2 Pump
    float transient;               // -10 (tight) .. +10 (punch)
    float saturate; int satMode;   // 0-10, 0 Tape / 1 Tube / 2 Crunch
    float width;                   // 0-200 %
    float room; int roomType;      // 0-10, 0 Room / 1 Plate / 2 Hall
    float input;                   // dB
    float mix;                     // %
    float output;                  // dB
    int clip;                      // 0 off / 1 on
};

// clang-format off
static const FactoryPreset factoryPresets[] =
{
//    name                    category     low  lM  high hM  comp cM  trans  sat sM  width  room rT  in    mix    out   clip
    { "Clean Slate",          "Init",      0.0f, 1, 0.0f, 1, 0.0f, 0,  0.0f, 0.0f, 0, 100.0f, 0.0f, 0, 0.0f, 100.0f,  0.0f, 0 },
    { "Trap Knock",           "Hip-Hop",   3.0f, 1, 2.5f, 0, 6.0f, 1,  4.0f, 3.0f, 1, 110.0f, 1.0f, 0, 0.0f, 100.0f, -1.0f, 1 },
    { "Boom Bap Dust",        "Hip-Hop",   2.0f, 1,-3.0f, 1, 5.5f, 0,  3.0f, 5.0f, 0,  90.0f, 2.5f, 0, 0.0f, 100.0f, -1.0f, 1 },
    { "Drill Slide",          "Hip-Hop",   3.5f, 0, 2.0f, 1, 5.0f, 0,  2.0f, 2.5f, 1, 115.0f, 1.0f, 1, 0.0f, 100.0f, -1.0f, 1 },
    { "Lo-Fi Tape",           "Lo-Fi",     1.5f, 1,-6.0f, 0, 6.0f, 2, -2.0f, 7.0f, 0,  85.0f, 3.0f, 0, 0.0f, 100.0f, -2.0f, 1 },
    { "House Pump",           "Dance",     1.0f, 1, 2.0f, 1, 7.0f, 2,  1.0f, 2.0f, 1, 120.0f, 2.0f, 1, 0.0f, 100.0f, -1.0f, 1 },
    { "R&B Smooth",           "R&B",       1.5f, 2, 1.5f, 2, 4.5f, 0, -1.0f, 2.5f, 0, 115.0f, 2.5f, 1, 0.0f, 100.0f,  0.0f, 0 },
    { "Parallel Smash",       "Bus",       0.0f, 1, 2.0f, 0, 9.0f, 1,  3.0f, 3.0f, 2, 100.0f, 0.0f, 0, 0.0f,  45.0f,  0.0f, 1 },
    { "808 Weight",           "Hip-Hop",   5.0f, 0, 0.0f, 1, 4.0f, 0,  0.0f, 4.0f, 1, 100.0f, 0.0f, 0, 0.0f, 100.0f, -2.0f, 1 },
    { "Loop Glue",            "Bus",       0.0f, 1, 1.0f, 1, 4.0f, 0,  0.0f, 1.5f, 0, 105.0f, 0.0f, 0, 0.0f, 100.0f,  0.0f, 0 },
    { "Snare Crack",          "Drums",    -1.0f, 2, 4.0f, 0, 6.0f, 1,  6.0f, 2.0f, 1, 105.0f, 2.0f, 1, 0.0f, 100.0f, -1.0f, 1 },
    { "Hi-Hat Air",           "Drums",    -2.0f, 2, 4.0f, 2, 3.0f, 0,  2.0f, 0.0f, 0, 135.0f, 1.5f, 1, 0.0f, 100.0f,  0.0f, 0 },
    { "Dusty Sample Chop",    "Lo-Fi",     1.0f, 1,-4.0f, 1, 5.0f, 0,  1.0f, 6.0f, 0,  90.0f, 2.0f, 0, 0.0f, 100.0f, -1.5f, 1 },
    { "Jersey Club Bounce",   "Dance",     2.0f, 1, 3.0f, 0, 6.5f, 2,  4.0f, 3.0f, 1, 120.0f, 1.0f, 0, 0.0f, 100.0f, -1.0f, 1 },
    { "Afrobeats Bright",     "World",     1.5f, 1, 3.0f, 1, 5.0f, 0,  2.0f, 2.0f, 1, 125.0f, 2.0f, 1, 0.0f, 100.0f, -0.5f, 1 },
    { "Phonk Crunch",         "Hip-Hop",   4.0f, 0, 1.0f, 0, 7.0f, 1,  3.0f, 8.0f, 2, 100.0f, 1.5f, 0, 0.0f, 100.0f, -3.0f, 1 },
    { "Big Room Hall",        "Dance",     1.0f, 1, 2.0f, 1, 5.0f, 0,  1.0f, 2.0f, 0, 120.0f, 6.0f, 2, 0.0f, 100.0f, -1.0f, 1 },
    { "Master Bus Polish",    "Bus",       0.5f, 0, 1.5f, 2, 3.0f, 0,  0.0f, 1.0f, 0, 110.0f, 0.0f, 0, 0.0f, 100.0f,  0.0f, 1 },
    { "Tight & Dry",          "Drums",    -1.0f, 2, 1.0f, 0, 5.0f, 1, -5.0f, 1.0f, 1,  95.0f, 0.0f, 0, 0.0f, 100.0f,  0.0f, 0 },
    { "Wide Wash",            "Ambient",   0.0f, 1, 2.5f, 2, 4.0f, 2, -2.0f, 3.0f, 0, 160.0f, 7.0f, 2, 0.0f,  85.0f, -1.5f, 0 },
};
// clang-format on

constexpr int numFactoryPresets = (int) (sizeof (factoryPresets) / sizeof (factoryPresets[0]));
static_assert (numFactoryPresets == 20, "BeatBloom ships exactly 20 factory presets");
} // namespace vb
