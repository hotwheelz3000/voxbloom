// ChopBloom - slicing, analysis and playback engine (no GUI code)
#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <memory>
#include <vector>

namespace cb
{
constexpr int maxLoops = 4, maxSteps = 32, maxSlices = 64, maxVoices = 32, firstNote = 36;
constexpr double kPi = 3.14159265358979323846;

enum SliceMode { transient = 0, rms, grid, count };

struct Loop
{
    std::shared_ptr<const juce::AudioBuffer<float>> original; // as loaded, always 2 channels
    std::shared_ptr<const juce::AudioBuffer<float>> audio;    // what plays: original stretched and/or shifted
    double sourceRate = 44100.0;
    juce::String name, path;
    std::vector<int> slices; // start samples in the original, ascending, first is 0
    double bpm = 120.0;
    int beats = 8;
    bool bpmFromName = false;
    int key = -1;          // detected: 0 = C .. 11 = B, -1 = no clear key (drums)
    bool minor = false;
    int keyOverride = -1;  // -1 = use the detected key, 0..11 major, 12..23 minor
    int userShift = 0;     // semitones the user added
    float keyShift = 0;    // semitones Key Match added
    bool stretch = true;   // follow the DAW tempo
    bool edited = false;   // markers moved by hand: slicing changes leave them alone
    double renderedRatio = 1.0; // what `audio` holds: length ratio and shift
    float renderedShift = 0;
    bool clamped = false;  // the tempo change was more than 2x, so it was limited
    std::vector<int> leads;    // per slice: samples of quiet before its hit (original coords)
    std::vector<float> punch;  // per slice: low-end hit strength, used by the Guide

    int length() const { return original ? original->getNumSamples() : 0; }
    int playLength() const { return audio ? audio->getNumSamples() : 0; }
    int numSlices() const { return (int) slices.size(); }
    int sliceStart (int i) const { return slices[(size_t) juce::jlimit (0, numSlices() - 1, i)]; }
    int sliceEnd (int i) const { return i + 1 < numSlices() ? slices[(size_t) (i + 1)] : length(); }
    int toPlay (int originalPos) const
    {
        return length() > 0 ? (int) ((juce::int64) originalPos * playLength() / length()) : 0;
    }
    int effectiveKey() const { return keyOverride >= 0 ? keyOverride % 12 : key; }
    bool effectiveMinor() const { return keyOverride >= 0 ? keyOverride >= 12 : minor; }
    float totalShift() const { return keyShift + (float) userShift; }
};

struct LoopSet
{
    std::array<std::shared_ptr<const Loop>, maxLoops> loops;
    int totalSlices() const;
    bool isEmpty() const;
    // global slice number (MIDI key order) -> loop and slice
    bool locate (int global, int& loop, int& slice) const;
    int globalIndex (int loop, int slice) const;
};

struct Step
{
    int loop = 0, slice = 0;
    bool on = true, locked = false, reverse = false;
    int ratchet = 1; // 1..4 hits in the step
    int pitch = 0;   // semitones, -12..12
    float fade = 0;  // fade out, 0..1 of the voice length
    float fadeIn = 0; // fade in, 0..1 of the voice length
    int bus = 0;     // 0 dry, 1 Crush, 2 Space
};

struct Pattern
{
    std::array<Step, maxSteps> steps;
    juce::uint32 seed = 1;
};

struct Params
{
    int length = 16;
    float swing = 0, chance = 1, nudge = 0, randPitch = 0, volumeDb = 0;
    float gate = 1;  // 1 = slices play until the next hit, lower = shorter
    float tight = 0; // trims the quiet lead-in before each slice's hit
    float crushBits = 0.5f, crushRate = 0.3f, crushTone = 0.7f, crushLevelDb = 0;
    int delayDiv = 2;
    float feedback = 0.35f, verb = 0.5f, spaceLevelDb = 0;
    float bpm = 120;
    bool play = false;
};

struct TimeInfo { bool playing = false; double ppq = 0, bpm = 120; };

// ------------------------------------------------------------------ analysis
namespace analysis
{
    std::vector<int> slice (const juce::AudioBuffer<float>&, double sr, int mode, float sensitivity,
                            int count, int gridDiv, int beats);
    void guessTempo (Loop&);      // sets bpm/beats from the length (and the name, if it has one)
    void detectKey (Loop&);       // sets key/minor, or key = -1
    // target: -1 = the first loop that has a key, 0..11 major, 12..23 minor
    void matchKeys (LoopSet&, bool enabled, int target = -1);
    void measureSlices (Loop&); // fills leads and punch
    int snapToZero (const juce::AudioBuffer<float>&, int pos, int radius);
    juce::String keyName (int key, bool minor);
}

// ------------------------------------------------------------------ playback
class Engine
{
public:
    void prepare (double sampleRate, int blockSize);
    void reset();
    void setLoops (std::shared_ptr<const LoopSet> set);
    void setPattern (const Pattern& p) { pattern = p; }
    void setParams (const Params& p) { prm = p; }

    void process (juce::AudioBuffer<float>& out, const juce::MidiBuffer& midi, const TimeInfo& time);
    void audition (int loop, int slice);

    // read by the UI
    int currentStep = -1;
    int lastLoop = -1;
    float lastPos = -1; // 0..1 of the last loop that sounded
    int lastNote = -1;  // last MIDI note played, for the keyboard view

    double sampleRate() const { return sr; }

private:
    struct Voice
    {
        bool active = false, reverse = false, seq = false;
        const juce::AudioBuffer<float>* audio = nullptr;
        int loop = 0, start = 0, end = 0, note = -1, bus = 0;
        double pos = 0, rate = 1;
        float gain = 1;
        int length = 0, played = 0, fadeIn = 32, fadeOut = 64, release = -1, releaseLen = 128;
    };

    void startVoice (int loop, int slice, int offset, double semis, bool reverse, int bus, float gain,
                     int lengthLimit, float fade, bool seq, int note, float fadeIn = 0);
    void chokeSequencer (int offset);
    void runSequencer (int numSamples, const TimeInfo& t);
    void renderVoices (int from, int to);
    void renderBuses (int numSamples);
    float trigPpq (juce::int64 k, int hit, int hits, juce::Random& rng, float nudgeDraw) const;

    double sr = 44100.0;
    int maxBlock = 512;
    std::shared_ptr<const LoopSet> loops, previous;
    Pattern pattern;
    Params prm;
    std::array<Voice, maxVoices> voices;
    juce::AudioBuffer<float> dry, crush, space;
    struct Pending { int offset; juce::int64 k; int hit; };
    std::vector<Pending> pending;
    double internalPpq = 0;
    bool wasPlaying = false;
    int auditionLoop = -1, auditionSlice = -1;

    // Crush bus
    float holdL = 0, holdR = 0, lpL = 0, lpR = 0;
    int holdCount = 0;
    // Space bus
    juce::AudioBuffer<float> delayLine;
    int delayWrite = 0;
    juce::Reverb reverb;
    juce::SmoothedValue<float> volume, crushGain, spaceGain;
};

juce::uint32 hash (juce::uint32 seed, juce::int64 k);
} // namespace cb
