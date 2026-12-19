// BeatBloom - audio processor
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include "DSP.h"
#include "Presets.h"

namespace ParamID
{
    static constexpr const char* low       = "low";
    static constexpr const char* lowMode   = "lowMode";
    static constexpr const char* high      = "high";
    static constexpr const char* highMode  = "highMode";
    static constexpr const char* compress  = "compress";
    static constexpr const char* compMode  = "compMode";
    static constexpr const char* transient = "transient";
    static constexpr const char* saturate  = "saturate";
    static constexpr const char* satMode   = "satMode";
    static constexpr const char* width     = "width";
    static constexpr const char* room      = "room";
    static constexpr const char* roomType  = "roomType";
    static constexpr const char* input     = "input";
    static constexpr const char* mix       = "mix";
    static constexpr const char* output    = "output";
    static constexpr const char* clip      = "clip";
}

class BeatBloomProcessor : public juce::AudioProcessor
{
public:
    static constexpr int numParams = 16;

    BeatBloomProcessor();
    ~BeatBloomProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "BeatBloom"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 3.0; }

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
    std::atomic<float> inLevel { 0.0f }, outLevel { 0.0f }, compGrDb { 0.0f }, clipGrDb { 0.0f };

    // editor size persistence
    int editorWidth = 1000, editorHeight = 600;

private:
    void updateCoefficients (bool force);

    int currentProgram = 0;
    int abSlot = 0;
    juce::ValueTree abStore[2];

    double fs = 44100.0;
    std::atomic<float>* p[numParams] {};

    // DSP state
    vb::Biquad lowF[2], highF[2], scHP, sideHP1, sideHP2, roomHP[2], dcBlock[2];
    vb::Compressor comp;
    vb::TransientShaper trans;
    juce::Reverb reverbUnit;
    juce::AudioBuffer<float> work, revBuf, dryBuf;
    juce::SmoothedValue<float> inG, outG, mixS, roomLvl, widthS, transS, satS;
    juce::SmoothedValue<float> lowDb, highDb;
    float lastLowDb = 1000, lastHighDb = 1000, lastComp = -1;
    int lastLowMode = -1, lastHighMode = -1, lastCompMode = -1, lastRoomType = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BeatBloomProcessor)
};
