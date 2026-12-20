// ChopBloom - editor
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include "ChopProcessor.h"
#include "../../src/LookAndFeel.h"

namespace cbui
{
juce::Colour loopColour (int loop);
juce::Colour busColour (int bus);
juce::Colour stepColour (float t); // cyan to pink across the sequence

class LookAndFeel : public vbui::LookAndFeel
{
public:
    LookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
};

class Knob : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState&, const char* id, const juce::String& title, juce::Colour, const juce::String& tip);
    void resized() override;
    void paint (juce::Graphics&) override;
    juce::Slider slider;
private:
    juce::String title;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
};

class WaveView : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit WaveView (ChopBloomProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    int highlightSlice = -1;
    std::function<void (int)> onSliceClicked;
private:
    std::shared_ptr<const cb::Loop> current() const;
    float xOf (int sample, int length) const;
    int sampleAt (float x, int length) const;
    int markerNear (float x) const;
    ChopBloomProcessor& proc;
    std::vector<float> peaks;
    const void* peaksFor = nullptr;
    int peaksWidth = 0;
    std::vector<int> dragMarkers;
    int dragIndex = -1, hoverMarker = -1;
    bool dragged = false;
};

// Loops as glowing orbs, their slices as dots, joined in the order the sequence plays them.
class Constellation : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit Constellation (ChopBloomProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hoverOrb = -1; repaint(); }
    int playing = -1, selectedStep = 0;
    std::function<void (int)> onOpen, onAdd, onMenu, onSelectSlot;
    juce::Point<float> orbCentre (int slot) const;
    float orbRadius() const { return juce::jmin (getHeight() * 0.13f, 46.0f); }
    juce::Point<float> dotPos (int slot, int slice, int count) const;
private:
    int orbAt (juce::Point<float>) const;
    std::pair<int, int> dotAt (juce::Point<float>) const;
    ChopBloomProcessor& proc;
    int hoverOrb = -1;
};

class SeqStrip : public juce::Component
{
public:
    explicit SeqStrip (ChopBloomProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    int selected = 0, playing = -1;
    std::function<void (int)> onSelect;
private:
    juce::Rectangle<float> cellBounds (int index, int length) const;
    int cellAt (juce::Point<float>, int length) const;
    ChopBloomProcessor& proc;
};

class KeyboardView : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit KeyboardView (ChopBloomProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    int litNote = -1;
private:
    int numKeys() const;
    juce::Rectangle<float> keyBounds (int i, bool& black) const;
    int keyAt (juce::Point<float>) const;
    ChopBloomProcessor& proc;
};

class StepPanel : public juce::Component
{
public:
    explicit StepPanel (ChopBloomProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void setStepIndex (int i) { index = i; refresh(); }
    void refresh();
private:
    void commit (const std::function<void (cb::Step&)>& change);
    ChopBloomProcessor& proc;
    int index = 0;
    cb::Step step;
    juce::ComboBox loopBox;
    juce::TextButton prevSlice { "<" }, nextSlice { ">" }, hear { "Play" }, onBtn { "On" }, lockBtn { "Lock" },
                     revBtn { "Reverse" }, splitBtn { "Split" };
    juce::TextButton ratchet[4], bus[3];
    juce::Slider pitch, fadeIn, fade;
    juce::Label sliceLabel;
};

class DragHandle : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit DragHandle (ChopBloomProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { dragging = false; repaint(); }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    std::function<void (const juce::String&)> onProblem;
private:
    ChopBloomProcessor& proc;
    bool dragging = false;
};

class EditorContent : public juce::Component
{
public:
    explicit EditorContent (ChopBloomProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    void tick();
    void loadInto (int slot, const juce::File&);
    void showMessage (const juce::String&);
    int slotAt (juce::Point<int>) const;
    void showTab (int tab);
    void openLoopEditor (int slot);
    void closeLoopEditor();
    bool loadShare (const juce::File&);

private:
    void refreshPresetBox();
    void refreshRhythmBox();
    void refreshEditorHeader();
    void openSlotMenu (int slot, juce::Component* target);
    void chooseFileFor (int slot);
    void selectSlot (int slot);
    void selectStep (int i);
    void stepPreset (int delta);
    void updateVisibility();
    void afterPatternChange();

    ChopBloomProcessor& proc;
    int tab = 0;
    bool loopEditor = false;

    // top bar
    DragHandle dragHandle;
    juce::TextButton dragMenu { juce::String::fromUTF8 ("\xe2\x96\xbe") };
    juce::TextButton randomBtn { "RANDOMIZE" }, rndSamples { "Samples" }, rndSlices { "Slices" };
    juce::TextButton playBtn { "PLAY" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> playAtt;
    juce::Slider tempo;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> tempoAtt;
    juce::ComboBox guideBox, keyBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> guideAtt, keyTargetAtt;
    juce::Label songKey;
    Knob pitchKnob, volume;

    // stage
    Constellation stage;
    Knob gate, nudge, chance, tight, randPitch;
    juce::TextButton backBtn { "< Back" }, loopMenuBtn { "Loop options" };
    juce::Label loopTitle;
    WaveView wave;
    juce::ComboBox modeBox, gridBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modeAtt, gridAtt;
    juce::Slider sens, count;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sensAtt, countAtt;
    juce::TextButton keyBtn { "KEY MATCH" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> keyAtt;

    // bottom tabs
    juce::TextButton tabBtns[3];
    juce::TextButton prevRhythm { "<" }, nextRhythm { ">" }, sparkle { juce::String::fromUTF8 ("\xe2\x9c\xa6") }, rndClear { "Rnd / Clear" },
                     lockAll { "Lock all" }, unlockAll { "Unlock" };
    juce::ComboBox rhythmBox, lengthBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> lengthAtt;
    SeqStrip strip;
    StepPanel panel;
    KeyboardView keys;
    Knob swing, bits, rate, tone, crushLevel, feedback, verb, spaceLevel;
    juce::ComboBox timeBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> timeAtt;

    // bottom bar
    juce::TextButton prevPreset { "<" }, nextPreset { ">" }, savePreset { "Save" }, shareBtn { "Share" },
                     undoBtn { "Undo" }, redoBtn { "Redo" }, clearAllBtn { "Clear All" };
    juce::TextButton presetBtn;
    juce::ComboBox filterBox;
    int userIndex = -1;
    void openPresetMenu();
    juce::Label message;

    int lastStep = -2, lastPatternVersion = -1, messageTicks = 0, lastNotice = 0, lastNote = -2, lastRhythm = -9;
    double lastTarget = 0;
    float lastPos = -2;
    const cb::LoopSet* lastLoops = nullptr;
    juce::String shownPreset, shownKey;
    juce::Array<juce::File> userPresets, shareFiles;
};
} // namespace cbui

class ChopBloomEditor : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit ChopBloomEditor (ChopBloomProcessor&);
    ~ChopBloomEditor() override;
    void paint (juce::Graphics&) override {}
    void resized() override;
    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int x, int y) override;
    cbui::EditorContent& getContent() { return content; }
    static constexpr int baseW = 1180, baseH = 720;
private:
    void timerCallback() override;
    ChopBloomProcessor& proc;
    cbui::LookAndFeel lnf;
    cbui::EditorContent content;
    juce::TooltipWindow tooltips { this, 600 };
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChopBloomEditor)
};
