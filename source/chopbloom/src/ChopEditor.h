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

class StepGrid : public juce::Component
{
public:
    explicit StepGrid (ChopBloomProcessor& p) : proc (p) {}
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
                     revBtn { "Reverse" }, splitBtn { "Split slice" };
    juce::TextButton ratchet[4], bus[3];
    juce::Slider pitch, fade;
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
    void tick();
    void loadInto (int slot, const juce::File&);
    void showMessage (const juce::String&);
    int slotAt (juce::Point<int>) const;

private:
    void refreshTabs();
    void refreshPresetBox();
    void openSlotMenu (int slot);
    void selectSlot (int slot);
    void selectStep (int i);

    ChopBloomProcessor& proc;
    juce::ComboBox presetBox;
    juce::TextButton prevPreset { "<" }, nextPreset { ">" }, savePreset { "Save" };
    juce::TextButton playBtn { "PLAY" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> playAtt;
    juce::Slider tempo;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> tempoAtt;
    Knob volume;

    juce::TextButton tabs[cb::maxLoops], tabMenus[cb::maxLoops];
    WaveView wave;
    juce::ComboBox modeBox, gridBox, lengthBox, timeBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modeAtt, gridAtt, lengthAtt, timeAtt;
    juce::Slider sens, count;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sensAtt, countAtt;
    juce::TextButton keyBtn { "KEY MATCH" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> keyAtt;

    juce::TextButton shuffleBtn { "SHUFFLE" }, orderBtn { "In order" }, lockAll { "Lock all" }, unlockAll { "Unlock all" };
    StepGrid grid;
    StepPanel panel;
    Knob chance, nudge, randPitch, tighten, swing;
    Knob bits, rate, tone, crushLevel, feedback, verb, spaceLevel;
    DragHandle dragHandle;
    juce::ComboBox barsBox;
    juce::TextButton saveWav { "Save WAV" };
    juce::Label message;

    int lastStep = -2, lastPatternVersion = -1, messageTicks = 0, lastNotice = 0;
    double lastTarget = 0;
    float lastPos = -2;
    const cb::LoopSet* lastLoops = nullptr;
    juce::String shownPreset;
    juce::Array<juce::File> userPresets;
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
    static constexpr int baseW = 1180, baseH = 720;
private:
    void timerCallback() override;
    ChopBloomProcessor& proc;
    cbui::LookAndFeel lnf;
    cbui::EditorContent content;
    juce::TooltipWindow tooltips { this, 600 };
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChopBloomEditor)
};
