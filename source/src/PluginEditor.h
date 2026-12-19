// BeatBloom - editor
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "LookAndFeel.h"

// One vertical fader + name + optional mode selector
class FaderColumn : public juce::Component
{
public:
    FaderColumn (juce::AudioProcessorValueTreeState& s, const juce::String& paramId, const juce::String& title,
                 juce::Colour accent, const juce::String& tip, bool bipolar,
                 const juce::String& modeParamId = {}, const juce::String& modeTip = {});
    void resized() override;
    void paint (juce::Graphics&) override;

    juce::Slider slider;
    juce::ComboBox mode;

private:
    juce::String name;
    juce::Colour colour;
    bool hasMode = false;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> cAtt;
};

// Vertical level / gain-reduction meter
class Meter : public juce::Component, public juce::SettableTooltipClient
{
public:
    Meter (juce::String label, juce::Colour c, bool reduction) : text (std::move (label)), colour (c), isGR (reduction), value (reduction ? 0.0f : -100.0f) {}
    void setValue (float v) { if (std::abs (v - value) > 0.05f) { value = v; repaint(); } }
    void paint (juce::Graphics&) override;
private:
    juce::String text; juce::Colour colour; bool isGR; float value;
};

class EditorContent : public juce::Component
{
public:
    explicit EditorContent (BeatBloomProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refreshPresetBox();
    void updateMeters();

private:
    struct Group { juce::String title; juce::Colour colour; float units; juce::Rectangle<int> bounds; };
    void savePresetDialog();
    void onPresetChosen();
    void stepPreset (int delta);

    BeatBloomProcessor& proc;
    juce::OwnedArray<FaderColumn> faders;
    juce::Array<Group> groups;
    Meter inMeter { "IN", vbui::Pal::output, false }, outMeter { "OUT", vbui::Pal::output, false };
    Meter grMeter { "GR", vbui::Pal::dynamics, true }, clMeter { "CLIP", vbui::Pal::output, true };
    juce::TextButton clipBtn { "CLIP" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> clipAtt;
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" }, saveBtn { "Save" }, aBtn { "A" }, bBtn { "B" }, copyBtn { "A>B" };
    juce::Array<juce::File> userPresetFiles;
    juce::String shownPresetName;
};

class BeatBloomEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit BeatBloomEditor (BeatBloomProcessor&);
    ~BeatBloomEditor() override;
    void paint (juce::Graphics&) override {}
    void resized() override;

    static constexpr int baseW = 1000, baseH = 600;

private:
    void timerCallback() override;
    BeatBloomProcessor& proc;
    vbui::LookAndFeel lnf;
    EditorContent content;
    juce::TooltipWindow tooltips { this, 500 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BeatBloomEditor)
};
