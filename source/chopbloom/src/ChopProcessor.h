// ChopBloom - audio processor
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <atomic>
#include "Engine.h"
#include "Presets.h"

namespace CbID
{
    static constexpr const char* sliceMode = "sliceMode";
    static constexpr const char* sens      = "sens";
    static constexpr const char* count     = "count";
    static constexpr const char* grid      = "grid";
    static constexpr const char* keyMatch  = "keyMatch";
    static constexpr const char* length    = "length";
    static constexpr const char* swing     = "swing";
    static constexpr const char* chance    = "chance";
    static constexpr const char* nudge     = "nudge";
    static constexpr const char* randPitch = "randPitch";
    static constexpr const char* tighten   = "tighten";   // shown as "Tight": trims the quiet before each hit
    static constexpr const char* gate      = "gate";
    static constexpr const char* pitch     = "pitch";
    static constexpr const char* guide     = "guide";
    static constexpr const char* keyTarget = "keyTarget";
    static constexpr const char* crushBits = "crushBits";
    static constexpr const char* crushRate = "crushRate";
    static constexpr const char* crushTone = "crushTone";
    static constexpr const char* crushLevel= "crushLevel";
    static constexpr const char* delayDiv  = "delayDiv";
    static constexpr const char* feedback  = "feedback";
    static constexpr const char* verb      = "verb";
    static constexpr const char* spaceLevel= "spaceLevel";
    static constexpr const char* volume    = "volume";
    static constexpr const char* bpm       = "bpm";
    static constexpr const char* play      = "play";
}

class ChopBloomProcessor : public juce::AudioProcessor,
                           private juce::AudioProcessorValueTreeState::Listener,
                           private juce::AsyncUpdater,
                           private juce::Timer
{
public:
    ChopBloomProcessor();
    ~ChopBloomProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "ChopBloom"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override { return cb::numFactoryPresets(); }
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---------------- loops (message thread)
    std::shared_ptr<const cb::LoopSet> getLoops() const { return std::atomic_load (&loopSet); }
    juce::String loadFile (int slot, const juce::File&); // empty on success, otherwise the problem
    void clearSlot (int slot);
    juce::StringArray reslice();            // returns the names of hand-edited loops it left alone
    void resliceLoop (int slot);            // back to automatic markers for one loop
    void setMarkers (int slot, std::vector<int> starts);
    void setStretch (int slot, bool on);
    void setKeyOverride (int slot, int key); // -1 auto, 0..11 major, 12..23 minor
    void setUserShift (int slot, int semitones);
    void setLoopBpm (int slot, double bpm);
    double targetBpm() const;
    bool waitForRenders (int timeoutMs);     // message thread: finish pending stretches now
    bool rendersPending() const;
    juce::String sliceNotice;                // set when a slicing change skipped edited loops
    std::atomic<int> sliceNoticeVersion { 0 };
    void splitSlice (int slot, int slice);
    void audition (int loop, int slice);
    juce::AudioFormatManager formats;

    // ---------------- pattern (message thread)
    cb::Pattern getPattern() const;
    void setPattern (const cb::Pattern&);
    void setStep (int index, const cb::Step&);
    enum RandomWhat { rndAll = 0, rndRhythm, rndSlices, rndSamples, rndPitch, rndRatchets };
    enum ClearWhat { clrPitch = 0, clrRatchets, clrFades, clrBuses, clrReverse, clrAllOn };
    void shuffle() { randomize (rndAll); }
    void randomize (int what);
    void clearPart (int what);
    void applyRhythm (int index);           // pattern library entry, keeps slice choices
    int currentRhythm = -1;
    void inOrder();
    void setAllLocks (bool locked);
    void clearAll();                        // removes every loop and resets the sequence
    bool undo();
    bool redo();
    bool canUndo() const { return ! undoStack.empty(); }
    bool canRedo() const { return ! redoStack.empty(); }
    juce::String songKey() const;           // e.g. "D min", after Key Match and Pitch
    float globalShift() const;
    std::atomic<int> patternVersion { 0 };

    // ---------------- presets
    void applyFactoryPreset (int index);
    static juce::File getUserPresetFolder();
    juce::Array<juce::File> getUserPresets() const;
    bool saveUserPreset (const juce::String& name);
    bool loadUserPreset (const juce::File&);
    juce::String currentPresetName { "Init" };
    juce::File saveShareFile (const juce::String& name, juce::String& problem);
    bool loadShareFile (const juce::File&);
    static juce::File getShareFolder();
    void applyPatternLayout (const cb::FactoryPreset&);

    // ---------------- export
    juce::File renderToFile (int bars, juce::String& problem);
    static juce::File getRenderFolder();
    int dragBars = 2;

    // ---------------- UI feedback
    std::atomic<int> uiStep { -1 }, uiLoop { -1 }, uiNote { -1 };
    std::atomic<float> uiPos { -1.0f };
    std::atomic<double> hostBpm { 0.0 };
    int editorWidth = 1180, editorHeight = 720;
    int selectedSlot = 0;

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    void parameterChanged (const juce::String&, float) override;
    void handleAsyncUpdate() override;
    void publish (std::shared_ptr<cb::LoopSet> set);
    void sliceLoop (cb::Loop&) const;
    std::shared_ptr<cb::Loop> makeLoop (juce::AudioBuffer<float> audio, double rate, const juce::String& name) const;
    void changeLoop (int slot, const std::function<void (cb::Loop&)>& change);
    void timerCallback() override;
    void requestRenders();
    void collectRenders();

    struct RenderJob
    {
        int slot = 0;
        std::shared_ptr<const juce::AudioBuffer<float>> original;
        double rate = 44100, ratio = 1;
        float shift = 0;
        std::shared_ptr<const juce::AudioBuffer<float>> result;
    };
    class RenderThread : public juce::Thread
    {
    public:
        RenderThread() : juce::Thread ("ChopBloom stretch") {}
        void run() override;
        void add (RenderJob);
        std::vector<RenderJob> takeResults();
        bool busy() const;
    private:
        mutable std::mutex lock;
        std::vector<RenderJob> queue, done;
        std::atomic<bool> working { false };
        juce::WaitableEvent wake;
    };
    RenderThread renderer;
    std::array<std::pair<double, float>, cb::maxLoops> requested {};
    std::array<const void*, cb::maxLoops> requestedFor {};
    double lastTarget = 0, pendingTarget = 0;
    int stableTicks = 0;
    void clampPattern (cb::Pattern&, const cb::LoopSet&) const;
    void setPatternInternal (const cb::Pattern&, bool recordUndo);
    void randomizeInto (cb::Pattern&, juce::Random&, int what) const;
    std::vector<cb::Pattern> undoStack, redoStack;
    juce::uint32 lastUndoPush = 0;
    float lastPitch = 0;
    cb::Params currentParams() const;
    juce::ValueTree captureState (bool includeLoops);
    void restoreState (const juce::ValueTree&, bool includeLoops);

    std::shared_ptr<const cb::LoopSet> loopSet;
    std::vector<std::shared_ptr<const cb::LoopSet>> graveyard;
    cb::Pattern pattern;
    juce::SpinLock patternLock;
    int audioPatternVersion = -1;
    cb::Engine engine;
    juce::AbstractFifo auditionFifo { 32 };
    std::array<std::pair<int, int>, 32> auditionQueue {};
    std::atomic<int> ignoreSliceChanges { 0 };
    std::atomic<bool> keyChanged { false }, sliceChanged { false };
    int currentProgram = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChopBloomProcessor)
};
