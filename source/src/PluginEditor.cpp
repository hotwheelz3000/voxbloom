// BeatBloom - editor implementation
#include "PluginEditor.h"

using namespace vbui;

// ============================================================ FaderColumn
FaderColumn::FaderColumn (juce::AudioProcessorValueTreeState& s, const juce::String& paramId, const juce::String& title,
                          juce::Colour accent, const juce::String& tip, bool bipolar,
                          const juce::String& modeParamId, const juce::String& modeTip)
    : name (title), colour (accent)
{
    slider.setSliderStyle (juce::Slider::LinearVertical);
    slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    slider.setColour (juce::Slider::textBoxBackgroundColourId, accent.withAlpha (0.14f));
    slider.setColour (juce::Slider::textBoxTextColourId, Pal::text);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 66, 22);
    slider.getProperties().set ("accent", (juce::int64) accent.getARGB());
    slider.getProperties().set ("bipolar", bipolar);
    slider.setTooltip (tip + "\n\nDouble-click to reset. Cmd/Ctrl-drag for fine control.");
    slider.setVelocityBasedMode (false);
    addAndMakeVisible (slider);
    sAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (s, paramId, slider);
    if (auto* prm = s.getParameter (paramId))
        slider.setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));

    if (modeParamId.isNotEmpty())
    {
        hasMode = true;
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (s.getParameter (modeParamId)))
            mode.addItemList (choice->choices, 1);
        mode.getProperties().set ("accent", (juce::int64) accent.getARGB());
        mode.setTooltip (modeTip);
        addAndMakeVisible (mode);
        cAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (s, modeParamId, mode);
    }
}

void FaderColumn::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (24); // name
    auto modeRow = r.removeFromTop (30);
    if (hasMode) mode.setBounds (modeRow.withSizeKeepingCentre (juce::jmin (getWidth() - 4, 92), 24));
    slider.setBounds (r.reduced (0, 4));
}

void FaderColumn::paint (juce::Graphics& g)
{
    g.setColour (Pal::text);
    g.setFont (font (13.5f));
    g.drawText (name.toUpperCase(), getLocalBounds().removeFromTop (22), juce::Justification::centred);
}

// ============================================================ Meter
void Meter::paint (juce::Graphics& g)
{
    using namespace juce;
    auto r = getLocalBounds().toFloat();
    auto label = r.removeFromBottom (18.0f);
    r.removeFromTop (8.0f);
    r = r.withSizeKeepingCentre (10.0f, r.getHeight());
    g.setColour (Pal::track);
    g.fillRoundedRectangle (r, 4.0f);

    float frac;
    if (isGR) frac = jlimit (0.0f, 1.0f, -value / 18.0f);           // 0..-18 dB, grows downward
    else      frac = jlimit (0.0f, 1.0f, (value + 60.0f) / 66.0f);  // -60..+6 dBFS

    if (frac > 0.002f)
    {
        Rectangle<float> f = isGR ? r.withHeight (r.getHeight() * frac)
                                  : r.withTrimmedTop (r.getHeight() * (1.0f - frac));
        if (isGR)
            g.setGradientFill (ColourGradient (colour.brighter (0.4f), 0, r.getY(), colour.darker (0.2f), 0, r.getBottom(), false));
        else
        {
            ColourGradient cg (Colour (0xffff4d6d), 0, r.getY(), Colour (0xff3dffb0), 0, r.getBottom(), false);
            cg.addColour (0.18, Colour (0xffffd23d));
            g.setGradientFill (cg);
        }
        g.fillRoundedRectangle (f, 4.0f);
    }
    g.setColour (Pal::dimText);
    g.setFont (font (10.0f));
    g.drawText (text, label, Justification::centred);
}

// ============================================================ EditorContent
EditorContent::EditorContent (BeatBloomProcessor& p) : proc (p)
{
    auto& s = proc.apvts;
    using namespace ParamID;

    groups.add ({ "TONE",   Pal::tone,     2.0f, {} });
    groups.add ({ "PUNCH",  Pal::dynamics, 2.75f, {} });
    groups.add ({ "COLOR",  Pal::width,    1.1f, {} });
    groups.add ({ "SPACE",  Pal::space,    2.0f, {} });
    groups.add ({ "OUTPUT", Pal::output,   3.4f, {} });

    auto add = [&] (const char* id, const char* title, juce::Colour c, const char* tip, bool bip, const char* modeId = "", const char* modeTip = "")
    { addAndMakeVisible (faders.add (new FaderColumn (s, id, title, c, tip, bip, modeId, modeTip))); };

    add (low, "Low", Pal::tone,
         "Low-end shelf for kick and 808 weight. Push up for boom, pull down to clean up a muddy loop.",
         true, lowMode, "Shelf corner: 50 Hz (sub), 80 Hz (kick body), 120 Hz (low punch / bass thump).");
    add (high, "High", Pal::tone,
         "High-end shelf. Push up for crisp snares and hats, pull down for a darker, dustier beat.",
         true, highMode, "Shelf corner: Snap 4k (snare crack), Air 8k (hat sparkle), Sheen 12k (top sheen).");
    add (compress, "Compress", Pal::dynamics,
         "One-knob bus compressor. Higher = lower threshold, higher ratio and auto make-up, so the beat hits harder and sits together.",
         false, compMode, "Glue (smooth bus glue, ignores the sub), Smash (fast and heavy), Pump (slow release that breathes with the kick).");
    add (transient, "Transient", Pal::dynamics,
         "Transient shaper. Up = more attack and knock on every hit. Down = less sustain for a tighter, drier beat.", true);
    add (saturate, "Saturate", Pal::width,
         "Adds harmonics and loudness so drums cut through on small speakers.",
         false, satMode, "Tape (warm, rounded), Tube (rich, asymmetric), Crunch (gritty, aggressive).");
    add (width, "Width", Pal::space,
         "Stereo width. 100% is unchanged, 0% is mono, above 100% widens the top while keeping the low end mono.", true);
    add (room, "Room", Pal::space,
         "Drum room send. High-passed at 300 Hz so the kick and 808 stay dry and tight.",
         false, roomType, "Room (short, natural), Plate (bright, smooth), Hall (big and long).");
    add (input, "Input", Pal::output,
         "Input gain. Drive more level into the chain for more compression and saturation.", true);
    add (mix, "Mix", Pal::output,
         "Blend between the untouched beat (0%) and the full BeatBloom chain (100%). Lower it for parallel smash.", false);
    add (output, "Output", Pal::output, "Final output level. Use it to level-match when comparing with bypass.", true);

    inMeter.setTooltip ("Input level after the Input fader (dBFS).");
    outMeter.setTooltip ("Output level (dBFS). Keep peaks out of the red.");
    grMeter.setTooltip ("Compressor gain reduction (0 to -18 dB).");
    clMeter.setTooltip ("How hard the soft clipper is working (0 to -18 dB). Only active when CLIP is on.");
    for (auto* m : { &inMeter, &outMeter, &grMeter, &clMeter }) addAndMakeVisible (m);

    clipBtn.setClickingTogglesState (true);
    clipBtn.getProperties().set ("accent", (juce::int64) Pal::output.getARGB());
    clipBtn.setTooltip ("Soft clipper on the output. Rounds off peaks just below 0 dBFS for extra loudness without harsh overs.");
    addAndMakeVisible (clipBtn);
    clipAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, clip, clipBtn);

    // preset bar
    presetBox.setTooltip ("Factory and user presets. Your saved presets appear under USER.");
    presetBox.getProperties().set ("accent", (juce::int64) Pal::dynamics.getARGB());
    presetBox.onChange = [this] { onPresetChosen(); };
    addAndMakeVisible (presetBox);

    prevBtn.setTooltip ("Previous preset");
    nextBtn.setTooltip ("Next preset");
    saveBtn.setTooltip ("Save the current settings as a user preset.");
    aBtn.setTooltip ("Compare slot A. Switching remembers each slot's settings.");
    bBtn.setTooltip ("Compare slot B. Switching remembers each slot's settings.");
    copyBtn.setTooltip ("Copy the current slot's settings into the other slot.");
    prevBtn.onClick = [this] { stepPreset (-1); };
    nextBtn.onClick = [this] { stepPreset (1); };
    saveBtn.onClick = [this] { savePresetDialog(); };
    for (auto* b : { &aBtn, &bBtn }) { b->setClickingTogglesState (false); b->getProperties().set ("accent", (juce::int64) Pal::space.getARGB()); }
    aBtn.onClick = [this] { proc.switchAB (0); aBtn.setToggleState (true, juce::dontSendNotification); bBtn.setToggleState (false, juce::dontSendNotification); refreshPresetBox(); };
    bBtn.onClick = [this] { proc.switchAB (1); bBtn.setToggleState (true, juce::dontSendNotification); aBtn.setToggleState (false, juce::dontSendNotification); refreshPresetBox(); };
    copyBtn.onClick = [this] { proc.copyCurrentToOtherSlot(); };
    aBtn.setToggleState (proc.getABSlot() == 0, juce::dontSendNotification);
    bBtn.setToggleState (proc.getABSlot() == 1, juce::dontSendNotification);
    for (auto* b : { &prevBtn, &nextBtn, &saveBtn, &aBtn, &bBtn, &copyBtn }) addAndMakeVisible (b);

    refreshPresetBox();
    setSize (BeatBloomEditor::baseW, BeatBloomEditor::baseH);
}

void EditorContent::refreshPresetBox()
{
    presetBox.clear (juce::dontSendNotification);
    presetBox.getRootMenu()->addSectionHeader ("FACTORY");
    for (int i = 0; i < vb::numFactoryPresets; ++i)
        presetBox.addItem (juce::String (i + 1).paddedLeft ('0', 2) + "  " + vb::factoryPresets[i].name, i + 1);
    userPresetFiles = proc.getUserPresets();
    if (! userPresetFiles.isEmpty())
    {
        presetBox.addSeparator();
        presetBox.getRootMenu()->addSectionHeader ("USER");
        for (int i = 0; i < userPresetFiles.size(); ++i)
            presetBox.addItem (userPresetFiles[i].getFileNameWithoutExtension(), 1001 + i);
    }
    shownPresetName = proc.currentPresetName;
    presetBox.setText (shownPresetName, juce::dontSendNotification);
}

void EditorContent::onPresetChosen()
{
    const int id = presetBox.getSelectedId();
    if (id >= 1 && id <= vb::numFactoryPresets) proc.applyFactoryPreset (id - 1);
    else if (id > 1000 && id - 1001 < userPresetFiles.size()) proc.loadUserPreset (userPresetFiles[id - 1001]);
    shownPresetName = proc.currentPresetName;
    presetBox.setText (shownPresetName, juce::dontSendNotification);
}

void EditorContent::stepPreset (int delta)
{
    int idx = 0;
    for (int i = 0; i < vb::numFactoryPresets; ++i)
        if (proc.currentPresetName == vb::factoryPresets[i].name) { idx = i; break; }
    idx = (idx + delta + vb::numFactoryPresets) % vb::numFactoryPresets;
    proc.applyFactoryPreset (idx);
    shownPresetName = proc.currentPresetName;
    presetBox.setText (shownPresetName, juce::dontSendNotification);
}

void EditorContent::savePresetDialog()
{
    auto* w = new juce::AlertWindow ("Save Preset", "Name your BeatBloom preset:", juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("name", proc.currentPresetName);
    w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<EditorContent> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int result)
    {
        if (safe == nullptr || result != 1) return;
        const auto name = w->getTextEditorContents ("name");
        if (safe->proc.saveUserPreset (name)) safe->refreshPresetBox();
        else juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "BeatBloom", "Couldn't save that preset.");
    }), true);
}

void EditorContent::updateMeters()
{
    inMeter.setValue (vb::gainToDb (proc.inLevel.load()));
    outMeter.setValue (vb::gainToDb (proc.outLevel.load()));
    grMeter.setValue (proc.compGrDb.load());
    clMeter.setValue (proc.clipGrDb.load());
    if (proc.currentPresetName != shownPresetName)
    {
        shownPresetName = proc.currentPresetName;
        presetBox.setText (shownPresetName, juce::dontSendNotification);
    }
}

void EditorContent::paint (juce::Graphics& g)
{
    using namespace juce;
    const auto b = getLocalBounds().toFloat();
    g.setGradientFill (ColourGradient (Pal::bgTop, 0, 0, Pal::bgBottom, 0, b.getHeight(), false));
    g.fillAll();

    // vibrant glow blobs
    auto blob = [&] (Colour c, float x, float y, float r)
    {
        g.setGradientFill (ColourGradient (c.withAlpha (0.30f), x, y, c.withAlpha (0.0f), x + r, y, true));
        g.fillEllipse (x - r, y - r, r * 2, r * 2);
    };
    blob (Pal::dynamics, 120, 40, 360);
    blob (Pal::space, 880, 560, 420);
    blob (Pal::tone, 980, 0, 260);
    blob (Pal::width, 420, 640, 240);

    // logo: bloom mark + wordmark
    {
        const float cx = 46, cy = 40;
        for (int i = 0; i < 6; ++i)
        {
            Path petal;
            petal.addEllipse (-6.5f, -20.0f, 13.0f, 20.0f);
            petal.applyTransform (AffineTransform::rotation (i * MathConstants<float>::twoPi / 6.0f).translated (cx, cy));
            const Colour pc[] = { Pal::dynamics, Pal::tone, Pal::width, Pal::space, Pal::output, Pal::dynamics };
            g.setColour (pc[i].withAlpha (0.88f));
            g.fillPath (petal);
        }
        g.setColour (Pal::text);
        g.fillEllipse (cx - 6, cy - 6, 12, 12);

        g.setFont (font (34.0f));
        g.setColour (Pal::text);
        g.drawText ("Beat", 76, 16, 90, 46, Justification::centredLeft);
        GlyphArrangement ga;
        ga.addLineOfText (font (34.0f), "Bloom", 147.0f, 52.0f);
        Path wp; ga.createPath (wp);
        g.setGradientFill (ColourGradient (Pal::dynamics, 147, 20, Pal::space, 252, 60, false));
        g.fillPath (wp);
        g.setColour (Pal::dimText);
        g.setFont (font (11.0f, false));
        g.drawText ("BEAT CHAIN", 78, 58, 160, 14, Justification::centredLeft);
    }

    // group panels
    for (auto& grp : groups)
    {
        auto r = grp.bounds.toFloat();
        g.setColour (Pal::panel);
        g.fillRoundedRectangle (r, 16.0f);
        g.setColour (grp.colour.withAlpha (0.35f));
        g.drawRoundedRectangle (r.reduced (0.5f), 16.0f, 1.2f);
        g.setGradientFill (ColourGradient (grp.colour, r.getX(), r.getY(), grp.colour.withAlpha (0.0f), r.getRight(), r.getY(), false));
        g.fillRoundedRectangle (r.getX() + 14, r.getY() + 34, r.getWidth() - 28, 2.0f, 1.0f);
        g.setColour (grp.colour);
        g.setFont (font (15.0f));
        g.drawText (grp.title, r.toNearestInt().withHeight (34).withTrimmedLeft (16), Justification::centredLeft);
    }
}

void EditorContent::resized()
{
    // header
    presetBox.setBounds (330, 24, 300, 32);
    prevBtn.setBounds (290, 26, 34, 28);
    nextBtn.setBounds (636, 26, 34, 28);
    saveBtn.setBounds (680, 26, 66, 28);
    aBtn.setBounds (790, 26, 40, 28);
    bBtn.setBounds (834, 26, 40, 28);
    copyBtn.setBounds (880, 26, 62, 28);

    // groups
    const int top = 86, bottom = getHeight() - 18, left = 18, right = getWidth() - 18, gap = 14;
    float totalUnits = 0;
    for (auto& grp : groups) totalUnits += grp.units;
    const float unit = (float) (right - left - gap * (groups.size() - 1)) / totalUnits;
    float x = (float) left;
    for (auto& grp : groups)
    {
        const int w = juce::roundToInt (grp.units * unit);
        grp.bounds = { juce::roundToInt (x), top, w, bottom - top };
        x += w + gap;
    }

    auto place = [] (juce::Rectangle<int> area, std::initializer_list<juce::Component*> comps, std::initializer_list<float> weights)
    {
        float tw = 0; for (auto w : weights) tw += w;
        float xx = (float) area.getX();
        auto wi = weights.begin();
        for (auto* c : comps) { const float w = area.getWidth() * (*wi++ / tw); c->setBounds (juce::Rectangle<float> (xx, (float) area.getY(), w, (float) area.getHeight()).toNearestInt()); xx += w; }
    };

    auto inner = [&] (int gi) { return groups.getReference (gi).bounds.reduced (8, 0).withTrimmedTop (44).withTrimmedBottom (10); };
    place (inner (0), { faders[0], faders[1] }, { 1, 1 });
    place (inner (1), { faders[2], faders[3], &grMeter }, { 1, 1, 0.35f });
    place (inner (2), { faders[4] }, { 1 });
    place (inner (3), { faders[5], faders[6] }, { 1, 1 });
    place (inner (4), { faders[7], faders[8], faders[9], &clMeter, &inMeter, &outMeter }, { 1, 1, 1, 0.34f, 0.3f, 0.34f });
    { auto gb = groups.getReference (4).bounds; clipBtn.setBounds (gb.getRight() - 78, gb.getY() + 7, 64, 22); }

    // meters: align to fader track area
    for (auto* m : { &grMeter, &clMeter, &inMeter, &outMeter })
        m->setBounds (m->getBounds().withTrimmedTop (54).withTrimmedBottom (14));
}

// ============================================================ Editor
BeatBloomEditor::BeatBloomEditor (BeatBloomProcessor& p) : AudioProcessorEditor (&p), proc (p), content (p)
{
    const int initialW = juce::jlimit (700, 2000, proc.editorWidth); // read before resize callbacks overwrite it
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    setResizable (true, true);
    setResizeLimits (700, 420, 2000, 1200);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) baseW / baseH);
    setSize (initialW, juce::roundToInt (initialW * (double) baseH / baseW));
    startTimerHz (30);
}

BeatBloomEditor::~BeatBloomEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void BeatBloomEditor::resized()
{
    const float scale = (float) getWidth() / (float) baseW;
    content.setBounds (0, 0, baseW, baseH);
    content.setTransform (juce::AffineTransform::scale (scale));
    proc.editorWidth = getWidth();
    proc.editorHeight = getHeight();
}

void BeatBloomEditor::timerCallback() { content.updateMeters(); }
