// VoxBloom - audio processor
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include "DSP.h"
#include "Presets.h"

namespace ParamID
{
    static constexpr const char* bass       = "bass";
    static constexpr const char* bassMode   = "bassMode";
    static constexpr const char* treble     = "treble";
    static constexpr const char* trebleMode = "trebleMode";
    static constexpr const char* compress   = "compress";
    static constexpr const char* compMode   = "compMode";
    static constexpr const char* deess      = "deess";
    static constexpr const char* doubler    = "doubler";
    static constexpr const char* dblMode    = "dblMode";
    static constexpr const char* reverb     = "reverb";
    static constexpr const char* reverbType = "reverbType";
    static constexpr const char* delay      = "delay";
    static constexpr const char* delayType  = "delayType";
    static constexpr const char* input      = "input";
    static constexpr const char* mix        = "mix";
    static constexpr const char* output     = "output";
}

class VoxBloomProcessor : public juce::AudioProcessor
{
public:
    VoxBloomProcessor();
    ~VoxBloomProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "VoxBloom"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override { return vb::numFactoryPresets; }
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // presets / A-B
    void applyFactoryPreset (int index);
    juce::ValueTree captureState();
    void restoreState (const juce::ValueTree&);
    static juce::File getUserPresetFolder();
    juce::Array<juce::File> getUserPresets() const;
    bool saveUserPreset (const juce::String& name);
    bool loadUserPreset (const juce::File& file);
    juce::String currentPresetName { "Clean Slate" };
    void switchAB (int slot); // 0 = A, 1 = B
    int getABSlot() const { return abSlot; }
    void copyCurrentToOtherSlot();

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // metering (read by UI)
    std::atomic<float> inLevel { 0.0f }, outLevel { 0.0f }, compGrDb { 0.0f }, deessGrDb { 0.0f };

    // editor size persistence
    int editorWidth = 1000, editorHeight = 600;

private:
    void updateCoefficients (bool force);

    int currentProgram = 0;
    int abSlot = 0;
    juce::ValueTree abStore[2];

    double fs = 44100.0;
    std::atomic<float>* p[16] {};

    // DSP state
    vb::Biquad bassF[2], trebF[2], deessShelf[2], deessSC, revHP[2], dlyLP[2], dlyHP[2], dblHP[2];
    vb::Compressor comp;
    float deessEnv = 0, deessAtt = 0, deessRel = 0, deessAppliedDb = 0;
    int deessCounter = 0;
    vb::DelayLine dblLine[2], dlyLine[2];
    double dblPhase[2] { 0.0, 0.37 };
    juce::Reverb reverbUnit;
    juce::AudioBuffer<float> work, revBuf, dryBuf;
    juce::SmoothedValue<float> inG, outG, mixS, revLvl, dlyLvl, dblLvl;
    juce::SmoothedValue<float> bassDb, trebDb;
    float lastBassDb = 1000, lastTrebDb = 1000;
    int lastBassMode = -1, lastTrebMode = -1, lastCompMode = -1, lastRevType = -1;
    float lastComp = -1;
    float dlySmoothSamples = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoxBloomProcessor)
};
