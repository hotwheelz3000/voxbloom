// VoxBloom - factory presets
#pragma once

namespace vb
{
struct FactoryPreset
{
    const char* name;
    const char* category;
    float bass; int bassMode;      // dB, 0 Low / 1 Mid / 2 High
    float treble; int trebleMode;  // dB, 0 Bite / 1 Air / 2 Silk
    float compress; int compMode;  // 0-10, 0 Push / 1 Spank / 2 Roll
    float deess;                   // 0-10
    float doubler; int dblMode;    // 0-10, 0 Tight / 1 Wide
    float reverb; int reverbType;  // 0-10, 0 Room / 1 Plate / 2 Hall
    float delay; int delayType;    // 0-10, 0 Slap / 1 1/8 / 2 1/4 / 3 Dotted 1/8
    float input;                   // dB
    float mix;                     // %
    float output;                  // dB
};

// clang-format off
static const FactoryPreset factoryPresets[] =
{
//    name                    category    bass  bM  treb tM  comp cM  dess dbl dM  rev rT  dly dT  in    mix   out
    { "Clean Slate",          "Init",      0.0f, 1, 0.0f, 1, 0.0f, 1, 0.0f, 0.0f, 0, 0.0f, 1, 0.0f, 0,  0.0f, 100.0f, 0.0f },
    { "Pop Lead Shine",       "Lead",     -2.5f, 1, 4.0f, 1, 6.0f, 0, 4.0f, 1.5f, 0, 3.5f, 1, 2.5f, 1,  0.0f, 100.0f, 0.0f },
    { "Radio Ready",          "Lead",     -3.0f, 2, 3.5f, 0, 7.5f, 1, 5.0f, 0.0f, 0, 2.0f, 0, 1.5f, 0,  0.0f, 100.0f, -0.5f },
    { "R&B Silk",             "Lead",     -1.5f, 1, 3.0f, 2, 5.5f, 2, 4.5f, 2.5f, 0, 4.5f, 1, 3.5f, 3,  0.0f, 100.0f, 0.0f },
    { "Trap Vocal Punch",     "Rap",      -3.5f, 2, 4.5f, 0, 8.0f, 1, 5.5f, 0.0f, 0, 2.0f, 0, 3.0f, 1,  0.0f, 100.0f, -1.0f },
    { "Rap Up Front",         "Rap",      -2.0f, 1, 2.5f, 0, 7.0f, 0, 4.0f, 0.0f, 0, 1.0f, 0, 1.5f, 0,  0.0f, 100.0f, 0.0f },
    { "Ad-Lib Throw",         "Rap",      -4.0f, 2, 3.0f, 0, 6.5f, 1, 3.5f, 4.0f, 1, 4.0f, 1, 6.5f, 3,  0.0f, 100.0f, -1.5f },
    { "Ballad Hall",          "Lead",     -1.0f, 0, 2.5f, 2, 4.5f, 2, 3.0f, 1.0f, 0, 6.5f, 2, 2.5f, 2,  0.0f, 100.0f, 0.0f },
    { "Indie Bedroom",        "Lead",     -1.5f, 1, 1.5f, 1, 4.0f, 2, 2.5f, 2.0f, 0, 3.0f, 0, 2.0f, 0,  0.0f, 100.0f, 0.0f },
    { "Lo-Fi Slap",           "Character", 1.5f, 1, -3.0f, 0, 6.0f, 1, 1.5f, 0.0f, 0, 1.5f, 0, 5.5f, 0,  2.0f, 100.0f, -2.0f },
    { "Rock Grit",            "Lead",     -1.0f, 2, 3.5f, 0, 8.5f, 0, 3.5f, 2.0f, 1, 3.0f, 0, 3.0f, 0,  3.0f, 100.0f, -2.5f },
    { "Airy Backing Stack",   "Backing",  -4.5f, 2, 5.0f, 1, 6.5f, 2, 6.0f, 5.0f, 1, 5.5f, 1, 1.5f, 1,  0.0f, 100.0f, -1.0f },
    { "Wide Harmonies",       "Backing",  -3.5f, 1, 3.5f, 2, 5.0f, 2, 5.0f, 7.0f, 1, 5.0f, 2, 2.0f, 2,  0.0f, 100.0f, -1.0f },
    { "Hook Doubler",         "Lead",     -2.0f, 1, 3.5f, 1, 6.0f, 1, 4.5f, 6.0f, 0, 3.5f, 1, 2.0f, 1,  0.0f, 100.0f, -0.5f },
    { "Podcast Voice",        "Spoken",    1.0f, 0, 2.0f, 0, 6.5f, 2, 5.5f, 0.0f, 0, 0.0f, 0, 0.0f, 0,  0.0f, 100.0f, 0.0f },
    { "Soul Plate",           "Lead",     -1.0f, 0, 2.0f, 2, 5.0f, 1, 3.5f, 1.0f, 0, 5.5f, 1, 2.5f, 2,  0.0f, 100.0f, 0.0f },
    { "Whisper Close",        "Character", 2.0f, 0, 4.0f, 2, 7.0f, 2, 7.0f, 0.0f, 0, 2.5f, 1, 0.0f, 0,  2.0f, 100.0f, -1.0f },
    { "Gospel Choir Room",    "Backing",  -2.0f, 0, 2.5f, 1, 4.5f, 2, 4.0f, 6.5f, 1, 6.0f, 0, 1.0f, 2,  0.0f, 100.0f, -1.0f },
    { "Dream Pop Wash",       "Character",-3.0f, 1, 4.5f, 2, 5.0f, 2, 4.0f, 5.5f, 1, 8.5f, 2, 6.0f, 3,  0.0f, 90.0f,  -2.0f },
    { "Live Stage",           "Lead",     -2.5f, 2, 2.0f, 0, 6.0f, 0, 3.0f, 0.0f, 0, 4.0f, 0, 3.5f, 2,  0.0f, 100.0f, 0.0f },
};
// clang-format on

constexpr int numFactoryPresets = (int) (sizeof (factoryPresets) / sizeof (factoryPresets[0]));
static_assert (numFactoryPresets == 20, "VoxBloom ships exactly 20 factory presets");
} // namespace vb
