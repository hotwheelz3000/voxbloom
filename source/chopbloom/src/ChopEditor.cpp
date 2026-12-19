// ChopBloom - editor implementation
#include "ChopEditor.h"
#include "DemoLoops.h"

using namespace vbui;

namespace cbui
{
juce::Colour loopColour (int loop)
{
    static const juce::Colour c[] = { Pal::tone, Pal::dynamics, Pal::space, Pal::width };
    return c[juce::jlimit (0, 3, loop)];
}

juce::Colour busColour (int bus)
{
    return bus == 1 ? Pal::tone : bus == 2 ? Pal::space : Pal::dimText;
}

static void glowRect (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, float radius, float strength = 1.0f)
{
    for (int i = 3; i >= 1; --i)
    {
        g.setColour (c.withAlpha (0.07f * strength * (4 - i)));
        g.drawRoundedRectangle (r.expanded ((float) i * 1.6f), radius + i * 1.6f, 2.0f);
    }
    g.setColour (c.withAlpha (0.9f * strength));
    g.drawRoundedRectangle (r, radius, 1.4f);
}

static void drawPanel (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title, juce::Colour accent)
{
    g.setColour (Pal::panel);
    g.fillRoundedRectangle (r, 12.0f);
    g.setColour (juce::Colour (0x1fffffff));
    g.drawRoundedRectangle (r, 12.0f, 1.0f);
    if (title.isNotEmpty())
    {
        g.setColour (accent);
        g.setFont (font (12.5f));
        g.drawText (title, r.reduced (14, 8).removeFromTop (16), juce::Justification::topLeft);
    }
}

static void styleButton (juce::TextButton& b, juce::Colour accent, bool toggle = false)
{
    b.getProperties().set ("accent", (juce::int64) accent.getARGB());
    b.setClickingTogglesState (toggle);
}

static juce::String noteName (int note)
{
    return juce::MidiMessage::getMidiNoteName (note, true, true, 3);
}

// ================================================================== look and feel
LookAndFeel::LookAndFeel()
{
    setColour (juce::Slider::trackColourId, Pal::dynamics);
    setColour (juce::Slider::backgroundColourId, Pal::track);
    setColour (juce::Slider::thumbColourId, juce::Colours::white);
}

void LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider& s)
{
    using namespace juce;
    const auto accent = accentOf (s, Pal::dynamics);
    const float size = (float) jmin (w, h) - 8.0f;
    const auto c = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).getCentre();
    const float r = size * 0.5f;
    const float angle = start + pos * (end - start);

    Path track;
    track.addCentredArc (c.x, c.y, r, r, 0, start, end, true);
    g.setColour (Pal::track);
    g.strokePath (track, PathStrokeType (5.0f, PathStrokeType::curved, PathStrokeType::rounded));

    Path value;
    value.addCentredArc (c.x, c.y, r, r, 0, start, angle, true);
    for (int i = 3; i >= 1; --i)
    {
        g.setColour (accent.withAlpha (0.08f * (4 - i)));
        g.strokePath (value, PathStrokeType (5.0f + i * 3.0f, PathStrokeType::curved, PathStrokeType::rounded));
    }
    g.setGradientFill (ColourGradient (accent.brighter (0.5f), c.x, c.y - r, accent.darker (0.2f), c.x, c.y + r, false));
    g.strokePath (value, PathStrokeType (5.0f, PathStrokeType::curved, PathStrokeType::rounded));

    const float inner = r - 8.0f;
    g.setGradientFill (ColourGradient (Colour (0xff2a1f55), c.x, c.y - inner, Colour (0xff120b2b), c.x, c.y + inner, false));
    g.fillEllipse (c.x - inner, c.y - inner, inner * 2, inner * 2);
    g.setColour (s.isMouseOverOrDragging() ? accent : Colour (0x33ffffff));
    g.drawEllipse (c.x - inner, c.y - inner, inner * 2, inner * 2, 1.0f);
    const Point<float> tip (c.x + (inner - 4) * std::sin (angle), c.y - (inner - 4) * std::cos (angle));
    g.setColour (Colours::white);
    g.drawLine ({ c.getPointOnCircumference (inner * 0.25f, angle), tip }, 2.2f);
}

// ================================================================== knob
Knob::Knob (juce::AudioProcessorValueTreeState& s, const char* id, const juce::String& t, juce::Colour accent, const juce::String& tip)
    : title (t)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 18);
    slider.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    slider.getProperties().set ("accent", (juce::int64) accent.getARGB());
    slider.setTooltip (tip + "\n\nDouble-click to reset.");
    addAndMakeVisible (slider);
    att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (s, id, slider);
    if (auto* p = s.getParameter (id)) slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
}

void Knob::resized() { slider.setBounds (getLocalBounds().withTrimmedTop (16)); }

void Knob::paint (juce::Graphics& g)
{
    g.setColour (Pal::text);
    g.setFont (font (11.5f));
    g.drawText (title.toUpperCase(), getLocalBounds().removeFromTop (16), juce::Justification::centred);
}

// ================================================================== waveform
std::shared_ptr<const cb::Loop> WaveView::current() const
{
    auto set = proc.getLoops();
    return set->loops[(size_t) juce::jlimit (0, cb::maxLoops - 1, proc.selectedSlot)];
}

float WaveView::xOf (int sample, int length) const
{
    return 10.0f + (getWidth() - 20.0f) * (float) sample / (float) juce::jmax (1, length);
}

int WaveView::sampleAt (float x, int length) const
{
    return juce::jlimit (0, length - 1, (int) ((x - 10.0f) / (getWidth() - 20.0f) * length));
}

int WaveView::markerNear (float x) const
{
    auto l = current();
    if (! l) return -1;
    const auto& m = dragIndex >= 0 ? dragMarkers : l->slices;
    for (int i = 1; i < (int) m.size(); ++i)
        if (std::abs (xOf (m[(size_t) i], l->length()) - x) < 6.0f) return i;
    return -1;
}

void WaveView::paint (juce::Graphics& g)
{
    using namespace juce;
    auto r = getLocalBounds().toFloat();
    g.setColour (Colour (0xff0c0720));
    g.fillRoundedRectangle (r, 12.0f);
    auto l = current();
    const auto colour = loopColour (proc.selectedSlot);
    if (! l || l->length() == 0)
    {
        g.setColour (Colour (0x22ffffff));
        g.drawRoundedRectangle (r.reduced (1), 12.0f, 1.0f);
        g.setColour (Pal::dimText);
        g.setFont (font (16.0f, false));
        g.drawText ("Drop a WAV, AIFF, FLAC or MP3 here, or use the menu on the loop tab for a built-in loop",
                    getLocalBounds(), Justification::centred);
        return;
    }
    const auto& markers = dragIndex >= 0 ? dragMarkers : l->slices;
    const int len = l->length();
    const float mid = r.getCentreY() + 8.0f, amp = r.getHeight() * 0.38f;

    // slice regions
    for (int i = 0; i < (int) markers.size(); ++i)
    {
        const float x0 = xOf (markers[(size_t) i], len);
        const float x1 = xOf (i + 1 < (int) markers.size() ? markers[(size_t) (i + 1)] : len, len);
        g.setColour (colour.withAlpha (i % 2 ? 0.05f : 0.11f));
        g.fillRect (x0, r.getY() + 22.0f, x1 - x0, r.getHeight() - 30.0f);
        if (i == highlightSlice)
        {
            g.setColour (Colours::white.withAlpha (0.08f));
            g.fillRect (x0, r.getY() + 22.0f, x1 - x0, r.getHeight() - 30.0f);
            glowRect (g, { x0 + 1, r.getY() + 23.0f, x1 - x0 - 2, r.getHeight() - 32.0f }, Colours::white, 4.0f, 0.6f);
        }
        if (x1 - x0 > 14.0f)
        {
            g.setColour (Pal::dimText);
            g.setFont (font (10.5f));
            g.drawText (String (i + 1), Rectangle<float> (x0 + 3, r.getY() + 5.0f, x1 - x0 - 4, 14.0f), Justification::centredLeft);
        }
    }

    // waveform (min/max per pixel column, cached)
    const int w = getWidth() - 20;
    if (peaksFor != l->original.get() || peaksWidth != w)
    {
        peaks.assign ((size_t) w * 2, 0.0f);
        const auto& a = *l->original;
        for (int px = 0; px < w; ++px)
        {
            const int s0 = (int) ((juce::int64) len * px / w), s1 = juce::jmax (s0 + 1, (int) ((juce::int64) len * (px + 1) / w));
            float lo = 0, hi = 0;
            for (int s = s0; s < s1; s += juce::jmax (1, (s1 - s0) / 64))
            {
                const float v = 0.5f * (a.getSample (0, s) + a.getSample (1, s));
                lo = juce::jmin (lo, v); hi = juce::jmax (hi, v);
            }
            peaks[(size_t) px * 2] = lo; peaks[(size_t) px * 2 + 1] = hi;
        }
        peaksFor = l->original.get();
        peaksWidth = w;
    }
    Path wave;
    for (int px = 0; px < w; ++px) wave.addRectangle (10.0f + px, mid - peaks[(size_t) px * 2 + 1] * amp, 1.0f,
                                                      juce::jmax (1.0f, (peaks[(size_t) px * 2 + 1] - peaks[(size_t) px * 2]) * amp));
    g.setColour (colour.withAlpha (0.25f));
    g.strokePath (wave, PathStrokeType (3.0f));
    g.setGradientFill (ColourGradient (colour.brighter (0.6f), 0, mid - amp, colour.darker (0.1f), 0, mid + amp, false));
    g.fillPath (wave);

    // markers
    for (int i = 1; i < (int) markers.size(); ++i)
    {
        const float x = xOf (markers[(size_t) i], len);
        const bool hot = i == hoverMarker || i == dragIndex;
        g.setColour (hot ? Colours::white : colour.withAlpha (0.75f));
        g.fillRect (x - 0.5f, r.getY() + 20.0f, hot ? 2.0f : 1.0f, r.getHeight() - 26.0f);
        Path handle;
        handle.addTriangle (x - 5, r.getY() + 20.0f, x + 5, r.getY() + 20.0f, x, r.getY() + 27.0f);
        g.fillPath (handle);
    }

    // playhead
    if (proc.uiLoop.load() == proc.selectedSlot)
    {
        const float pos = proc.uiPos.load();
        if (pos >= 0 && pos <= 1)
        {
            const float x = 10.0f + (getWidth() - 20.0f) * pos;
            g.setColour (Colours::white.withAlpha (0.15f));
            g.fillRect (x - 4, r.getY() + 20.0f, 8.0f, r.getHeight() - 26.0f);
            g.setColour (Colours::white);
            g.fillRect (x - 0.75f, r.getY() + 20.0f, 1.5f, r.getHeight() - 26.0f);
        }
    }
    glowRect (g, r.reduced (1.5f), colour, 12.0f, 0.55f);
}

void WaveView::mouseMove (const juce::MouseEvent& e)
{
    const int m = markerNear (e.position.x);
    if (m != hoverMarker) { hoverMarker = m; repaint(); }
    setMouseCursor (m >= 0 ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
    setTooltip ("Click a slice to hear it (and put it on the selected step with Shift). Drag a marker to move it. "
                "Double-click to add a marker. Right-click a marker to remove it.");
}

void WaveView::mouseDown (const juce::MouseEvent& e)
{
    auto l = current();
    if (! l) return;
    dragged = false;
    const int m = markerNear (e.position.x);
    if (e.mods.isPopupMenu())
    {
        if (m > 0)
        {
            auto starts = l->slices;
            starts.erase (starts.begin() + m);
            proc.setMarkers (proc.selectedSlot, starts);
        }
        return;
    }
    if (m > 0) { dragIndex = m; dragMarkers = l->slices; return; }
    const int s = sampleAt (e.position.x, l->length());
    int slice = 0;
    for (int i = 0; i < l->numSlices(); ++i) if (l->slices[(size_t) i] <= s) slice = i;
    proc.audition (proc.selectedSlot, slice);
    if (e.mods.isShiftDown() && onSliceClicked) onSliceClicked (slice);
}

void WaveView::mouseDrag (const juce::MouseEvent& e)
{
    auto l = current();
    if (! l || dragIndex < 1 || dragIndex >= (int) dragMarkers.size()) return;
    const int lo = dragMarkers[(size_t) (dragIndex - 1)] + 64;
    const int hi = (dragIndex + 1 < (int) dragMarkers.size() ? dragMarkers[(size_t) (dragIndex + 1)] : l->length()) - 64;
    if (hi <= lo) return;
    dragMarkers[(size_t) dragIndex] = juce::jlimit (lo, hi, sampleAt (e.position.x, l->length()));
    dragged = true;
    repaint();
}

void WaveView::mouseUp (const juce::MouseEvent&)
{
    if (dragIndex > 0 && dragged)
    {
        auto l = current();
        if (l) dragMarkers[(size_t) dragIndex] = cb::analysis::snapToZero (*l->original, dragMarkers[(size_t) dragIndex], 150);
        proc.setMarkers (proc.selectedSlot, dragMarkers);
    }
    dragIndex = -1;
    repaint();
}

void WaveView::mouseDoubleClick (const juce::MouseEvent& e)
{
    auto l = current();
    if (! l || markerNear (e.position.x) >= 0) return;
    auto starts = l->slices;
    starts.push_back (cb::analysis::snapToZero (*l->original, sampleAt (e.position.x, l->length()), 150));
    proc.setMarkers (proc.selectedSlot, starts);
}

// ================================================================== step grid
juce::Rectangle<float> StepGrid::cellBounds (int i, int length) const
{
    const int cols = juce::jmin (16, length), rows = length > 16 ? 2 : 1;
    const float gap = 6.0f;
    const float cw = (getWidth() - gap * (cols - 1)) / cols;
    const float ch = (getHeight() - gap * (rows - 1)) / rows;
    return { (i % cols) * (cw + gap), (float) (i / cols) * (ch + gap), cw, ch };
}

int StepGrid::cellAt (juce::Point<float> p, int length) const
{
    for (int i = 0; i < length; ++i) if (cellBounds (i, length).contains (p)) return i;
    return -1;
}

void StepGrid::paint (juce::Graphics& g)
{
    using namespace juce;
    const auto p = proc.getPattern();
    static const int lens[] = { 8, 16, 32 };
    const int length = lens[jlimit (0, 2, (int) proc.apvts.getRawParameterValue (CbID::length)->load())];
    const auto loops = proc.getLoops();
    for (int i = 0; i < length; ++i)
    {
        const auto& s = p.steps[(size_t) i];
        auto r = cellBounds (i, length);
        const auto c = loopColour (s.loop);
        const bool hasLoop = loops->loops[(size_t) jlimit (0, 3, s.loop)] != nullptr;
        g.setColour (s.on && hasLoop ? c.withAlpha (0.22f) : Colour (0xff120b29));
        g.fillRoundedRectangle (r, 8.0f);
        if (i % 4 == 0)
        {
            g.setColour (Colour (0x14ffffff));
            g.fillRoundedRectangle (r.withHeight (3.0f).translated (0, -1), 1.5f);
        }
        if (s.on && hasLoop)
        {
            g.setColour (Colours::white);
            g.setFont (font (r.getHeight() > 70 ? 22.0f : 17.0f));
            g.drawText (String (s.slice + 1), r.withTrimmedBottom (r.getHeight() * 0.25f), Justification::centred);
            g.setFont (font (9.5f));
            g.setColour (c);
            g.drawText ("L" + String (s.loop + 1), r.reduced (5, 3), Justification::topLeft);
            String extras;
            if (s.pitch != 0) extras << (s.pitch > 0 ? "+" : "") << s.pitch << " ";
            if (s.reverse) extras << "REV";
            g.setColour (Pal::dimText);
            g.drawText (extras, r.reduced (5, 3).withTrimmedBottom (8), Justification::bottomLeft);
            for (int d = 0; d < s.ratchet && s.ratchet > 1; ++d)
            {
                g.setColour (Colours::white.withAlpha (0.85f));
                g.fillEllipse (r.getRight() - 9.0f - d * 7.0f, r.getBottom() - 15.0f, 4.0f, 4.0f);
            }
        }
        // bus stripe
        g.setColour (busColour (s.bus).withAlpha (s.bus ? 0.95f : 0.25f));
        g.fillRoundedRectangle (r.removeFromBottom (5.0f).reduced (6, 1), 2.0f);
        r = cellBounds (i, length);
        // lock
        auto lockArea = Rectangle<float> (r.getRight() - 16.0f, r.getY() + 4.0f, 12.0f, 12.0f);
        g.setColour (s.locked ? Pal::width : Colour (0x33ffffff));
        g.drawRoundedRectangle (lockArea.withTrimmedTop (5.0f), 1.5f, 1.2f);
        Path shackle;
        shackle.addCentredArc (lockArea.getCentreX(), lockArea.getY() + 5.0f, 3.0f, 3.5f, 0, -1.57f, 1.57f, true);
        g.strokePath (shackle, PathStrokeType (1.2f));
        if (s.locked) g.fillRoundedRectangle (lockArea.withTrimmedTop (5.0f), 1.5f);

        if (i == playing) glowRect (g, r, Colours::white, 8.0f, 1.0f);
        else if (i == selected) glowRect (g, r, c.brighter (0.4f), 8.0f, 0.9f);
        else { g.setColour (Colour (0x22ffffff)); g.drawRoundedRectangle (r, 8.0f, 1.0f); }
    }
}

void StepGrid::mouseDown (const juce::MouseEvent& e)
{
    static const int lens[] = { 8, 16, 32 };
    const int length = lens[juce::jlimit (0, 2, (int) proc.apvts.getRawParameterValue (CbID::length)->load())];
    const int i = cellAt (e.position, length);
    if (i < 0) return;
    const auto r = cellBounds (i, length);
    if (juce::Rectangle<float> (r.getRight() - 20.0f, r.getY(), 20.0f, 20.0f).contains (e.position))
    {
        auto s = proc.getPattern().steps[(size_t) i];
        s.locked = ! s.locked;
        proc.setStep (i, s);
    }
    if (onSelect) onSelect (i);
}

void StepGrid::mouseDoubleClick (const juce::MouseEvent& e)
{
    static const int lens[] = { 8, 16, 32 };
    const int length = lens[juce::jlimit (0, 2, (int) proc.apvts.getRawParameterValue (CbID::length)->load())];
    const int i = cellAt (e.position, length);
    if (i < 0) return;
    auto s = proc.getPattern().steps[(size_t) i];
    s.on = ! s.on;
    proc.setStep (i, s);
}

// ================================================================== step panel
StepPanel::StepPanel (ChopBloomProcessor& p) : proc (p)
{
    for (auto* b : { &prevSlice, &nextSlice, &hear, &splitBtn }) { styleButton (*b, Pal::space); addAndMakeVisible (*b); }
    for (auto* b : { &onBtn, &lockBtn, &revBtn }) { styleButton (*b, Pal::width); addAndMakeVisible (*b); }
    loopBox.getProperties().set ("accent", (juce::int64) Pal::space.getARGB());
    addAndMakeVisible (loopBox);
    sliceLabel.setFont (font (14.0f));
    sliceLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (sliceLabel);
    for (int i = 0; i < 4; ++i)
    {
        ratchet[i].setButtonText (juce::String (i + 1) + "x");
        styleButton (ratchet[i], Pal::dynamics);
        ratchet[i].setTooltip ("Ratchet: play this slice " + juce::String (i + 1) + (i ? " times" : " time") + " inside the step.");
        ratchet[i].onClick = [this, i] { commit ([i] (cb::Step& s) { s.ratchet = i + 1; }); };
        addAndMakeVisible (ratchet[i]);
    }
    const char* busNames[] = { "Dry", "Crush", "Space" };
    for (int i = 0; i < 3; ++i)
    {
        bus[i].setButtonText (busNames[i]);
        styleButton (bus[i], busColour (i == 0 ? 2 : i));
        bus[i].onClick = [this, i] { commit ([i] (cb::Step& s) { s.bus = i; }); };
        addAndMakeVisible (bus[i]);
    }
    bus[0].setTooltip ("Send this step straight to the output.");
    bus[1].setTooltip ("Send this step through the Crush bus.");
    bus[2].setTooltip ("Send this step through the Space bus (delay and reverb).");
    for (auto* s : { &pitch, &fade })
    {
        s->setSliderStyle (juce::Slider::LinearBar);
        s->setColour (juce::Slider::trackColourId, Pal::dynamics.withAlpha (0.6f));
        s->setColour (juce::Slider::backgroundColourId, Pal::track);
        s->setColour (juce::Slider::textBoxTextColourId, Pal::text);
        addAndMakeVisible (*s);
    }
    pitch.setRange (-12, 12, 1);
    pitch.setTextValueSuffix (" st");
    pitch.setDoubleClickReturnValue (true, 0);
    pitch.setTooltip ("Repitch this step in semitones.");
    pitch.onDragEnd = [this] { commit ([this] (cb::Step& s) { s.pitch = (int) pitch.getValue(); }); };
    pitch.onValueChange = [this] { if (! pitch.isMouseButtonDown()) commit ([this] (cb::Step& s) { s.pitch = (int) pitch.getValue(); }); };
    fade.setRange (0, 100, 1);
    fade.setTextValueSuffix ("% fade");
    fade.setDoubleClickReturnValue (true, 0);
    fade.setTooltip ("Fade this step out over part of its length.");
    fade.onValueChange = [this] { commit ([this] (cb::Step& s) { s.fade = (float) fade.getValue() / 100.0f; }); };

    prevSlice.onClick = [this] { commit ([this] (cb::Step& s) {
        auto l = proc.getLoops()->loops[(size_t) s.loop]; if (l) s.slice = (s.slice - 1 + l->numSlices()) % l->numSlices(); });
        proc.audition (step.loop, step.slice); };
    nextSlice.onClick = [this] { commit ([this] (cb::Step& s) {
        auto l = proc.getLoops()->loops[(size_t) s.loop]; if (l) s.slice = (s.slice + 1) % l->numSlices(); });
        proc.audition (step.loop, step.slice); };
    hear.onClick = [this] { proc.audition (step.loop, step.slice); };
    hear.setTooltip ("Hear this step's slice.");
    onBtn.onClick = [this] { commit ([] (cb::Step& s) { s.on = ! s.on; }); };
    onBtn.setTooltip ("Turn this step on or off (or double-click the step).");
    lockBtn.onClick = [this] { commit ([] (cb::Step& s) { s.locked = ! s.locked; }); };
    lockBtn.setTooltip ("Locked steps stay put when you press Shuffle.");
    revBtn.onClick = [this] { commit ([] (cb::Step& s) { s.reverse = ! s.reverse; }); };
    splitBtn.onClick = [this] { proc.splitSlice (step.loop, step.slice); refresh(); };
    splitBtn.setTooltip ("Cut this slice into two at its middle.");
    loopBox.onChange = [this] {
        const int l = loopBox.getSelectedId() - 1;
        if (l >= 0 && l != step.loop) commit ([l] (cb::Step& s) { s.loop = l; s.slice = 0; });
    };
}

void StepPanel::commit (const std::function<void (cb::Step&)>& change)
{
    step = proc.getPattern().steps[(size_t) index];
    change (step);
    proc.setStep (index, step);
    refresh();
}

void StepPanel::refresh()
{
    step = proc.getPattern().steps[(size_t) index];
    const auto loops = proc.getLoops();
    loopBox.clear (juce::dontSendNotification);
    for (int i = 0; i < cb::maxLoops; ++i)
        if (const auto& l = loops->loops[(size_t) i]) loopBox.addItem ("Loop " + juce::String (i + 1) + ": " + l->name, i + 1);
    loopBox.setSelectedId (step.loop + 1, juce::dontSendNotification);
    const auto& l = loops->loops[(size_t) juce::jlimit (0, 3, step.loop)];
    const int n = l ? l->numSlices() : 0;
    sliceLabel.setText (n ? "Slice " + juce::String (step.slice + 1) + " / " + juce::String (n) : "No loop", juce::dontSendNotification);
    sliceLabel.setTooltip (n ? "MIDI key " + noteName (cb::firstNote + loops->globalIndex (step.loop, step.slice)) : juce::String());
    onBtn.setToggleState (step.on, juce::dontSendNotification);
    lockBtn.setToggleState (step.locked, juce::dontSendNotification);
    revBtn.setToggleState (step.reverse, juce::dontSendNotification);
    for (int i = 0; i < 4; ++i) ratchet[i].setToggleState (step.ratchet == i + 1, juce::dontSendNotification);
    for (int i = 0; i < 3; ++i) bus[i].setToggleState (step.bus == i, juce::dontSendNotification);
    if (! pitch.isMouseButtonDown()) pitch.setValue (step.pitch, juce::dontSendNotification);
    if (! fade.isMouseButtonDown()) fade.setValue (juce::roundToInt (step.fade * 100), juce::dontSendNotification);
    repaint();
}

void StepPanel::paint (juce::Graphics& g)
{
    drawPanel (g, getLocalBounds().toFloat(), "STEP " + juce::String (index + 1), loopColour (step.loop));
    g.setColour (Pal::dimText);
    g.setFont (font (10.5f));
    g.drawText ("RATCHET", 14, 112, 80, 14, juce::Justification::left);
    g.drawText ("BUS", 210, 112, 60, 14, juce::Justification::left);
}

void StepPanel::resized()
{
    loopBox.setBounds (90, 8, getWidth() - 104, 24);
    prevSlice.setBounds (14, 40, 30, 26);
    sliceLabel.setBounds (46, 40, 110, 26);
    nextSlice.setBounds (158, 40, 30, 26);
    hear.setBounds (196, 40, 60, 26);
    splitBtn.setBounds (264, 40, getWidth() - 278, 26);
    onBtn.setBounds (14, 76, 70, 26);
    lockBtn.setBounds (90, 76, 70, 26);
    revBtn.setBounds (166, 76, 90, 26);
    for (int i = 0; i < 4; ++i) ratchet[i].setBounds (14 + i * 46, 128, 42, 26);
    for (int i = 0; i < 3; ++i) bus[i].setBounds (210 + i * ((getWidth() - 224) / 3), 128, (getWidth() - 224) / 3 - 4, 26);
    pitch.setBounds (14, 166, (getWidth() - 36) / 2, 28);
    fade.setBounds (22 + (getWidth() - 36) / 2, 166, (getWidth() - 36) / 2, 28);
}

// ================================================================== drag handle
void DragHandle::paint (juce::Graphics& g)
{
    using namespace juce;
    auto r = getLocalBounds().toFloat().reduced (2);
    const bool hot = isMouseOver() || dragging;
    g.setGradientFill (ColourGradient (Pal::dynamics.withAlpha (hot ? 0.55f : 0.35f), r.getX(), r.getY(),
                                       Pal::output.withAlpha (hot ? 0.55f : 0.35f), r.getRight(), r.getBottom(), false));
    g.fillRoundedRectangle (r, 12.0f);
    glowRect (g, r, Pal::dynamics, 12.0f, hot ? 1.0f : 0.6f);
    // wave glyph
    Path p;
    const float cy = r.getY() + r.getHeight() * 0.38f;
    for (int i = 0; i <= 40; ++i)
    {
        const float x = r.getX() + 18 + (r.getWidth() - 36) * i / 40.0f;
        const float y = cy + std::sin (i * 0.9f) * 12.0f * std::exp (-std::abs (i - 20) / 14.0f);
        if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
    }
    g.setColour (Colours::white);
    g.strokePath (p, PathStrokeType (2.0f));
    g.setFont (font (14.0f));
    g.drawText (dragging ? "DROP IT" : "DRAG TO DAW", r.withTrimmedTop (r.getHeight() * 0.58f).withTrimmedBottom (10), Justification::centredTop);
}

void DragHandle::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 6) return;
    dragging = true;
    repaint();
    juce::String problem;
    const auto file = proc.renderToFile (proc.dragBars, problem);
    if (! file.existsAsFile())
    {
        if (onProblem) onProblem (problem);
        dragging = false;
        return;
    }
    juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this,
                                                                [this] { dragging = false; repaint(); });
}

// ================================================================== content
EditorContent::EditorContent (ChopBloomProcessor& p)
    : proc (p),
      volume (p.apvts, CbID::volume, "Volume", Pal::output, "Output level."),
      wave (p), grid (p), panel (p),
      chance (p.apvts, CbID::chance, "Chance", Pal::dynamics, "How likely each step is to play. Below 100% some hits drop out."),
      nudge (p.apvts, CbID::nudge, "Nudge", Pal::dynamics, "Pushes hits a little late at random for a looser feel."),
      randPitch (p.apvts, CbID::randPitch, "Rnd Pitch", Pal::dynamics, "How often a hit jumps up or down by an octave, fourth or fifth."),
      tighten (p.apvts, CbID::tighten, "Tighten", Pal::dynamics, "Shortens every slice so the pattern gets choppier."),
      swing (p.apvts, CbID::swing, "Swing", Pal::dynamics, "Delays every other step for a shuffle."),
      bits (p.apvts, CbID::crushBits, "Bits", Pal::tone, "Lower bit depth for grit."),
      rate (p.apvts, CbID::crushRate, "Rate", Pal::tone, "Lower sample rate for aliasing crunch."),
      tone (p.apvts, CbID::crushTone, "Tone", Pal::tone, "Low-pass filter on the Crush bus."),
      crushLevel (p.apvts, CbID::crushLevel, "Level", Pal::tone, "Crush bus volume."),
      feedback (p.apvts, CbID::feedback, "Feedback", Pal::space, "How many delay repeats."),
      verb (p.apvts, CbID::verb, "Reverb", Pal::space, "Reverb amount and size."),
      spaceLevel (p.apvts, CbID::spaceLevel, "Level", Pal::space, "Space bus volume."),
      dragHandle (p)
{
    auto& s = proc.apvts;
    presetBox.getProperties().set ("accent", (juce::int64) Pal::dynamics.getARGB());
    presetBox.setTooltip ("Factory and user presets.");
    presetBox.onChange = [this] {
        const int id = presetBox.getSelectedId();
        if (id >= 1 && id <= cb::numFactoryPresets) proc.applyFactoryPreset (id - 1);
        else if (id > 1000 && id - 1001 < userPresets.size()) proc.loadUserPreset (userPresets[id - 1001]);
        selectStep (0);
    };
    addAndMakeVisible (presetBox);
    for (auto* b : { &prevPreset, &nextPreset, &savePreset }) { styleButton (*b, Pal::dynamics); addAndMakeVisible (*b); }
    prevPreset.onClick = [this] { proc.applyFactoryPreset ((proc.getCurrentProgram() + cb::numFactoryPresets - 1) % cb::numFactoryPresets); selectStep (0); };
    nextPreset.onClick = [this] { proc.applyFactoryPreset ((proc.getCurrentProgram() + 1) % cb::numFactoryPresets); selectStep (0); };
    savePreset.onClick = [this] {
        auto* w = new juce::AlertWindow ("Save preset", "Name your preset. Loops you loaded are saved inside it.", juce::MessageBoxIconType::NoIcon);
        w->addTextEditor ("name", proc.currentPresetName);
        w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w] (int r) {
            if (r == 1 && ! proc.saveUserPreset (w->getTextEditorContents ("name"))) showMessage ("Couldn't save that preset.");
            refreshPresetBox();
        }), true);
    };
    styleButton (playBtn, Pal::width, true);
    playBtn.setTooltip ("Play the pattern without the DAW running. In a DAW, the pattern follows the DAW's transport.");
    addAndMakeVisible (playBtn);
    playAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, CbID::play, playBtn);
    tempo.setSliderStyle (juce::Slider::LinearBar);
    tempo.setColour (juce::Slider::trackColourId, Pal::width.withAlpha (0.45f));
    tempo.setColour (juce::Slider::textBoxTextColourId, Pal::text);
    tempo.setTooltip ("Tempo for the PLAY button. In a DAW, the DAW's tempo is used.");
    addAndMakeVisible (tempo);
    tempoAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (s, CbID::bpm, tempo);
    addAndMakeVisible (volume);

    for (int i = 0; i < cb::maxLoops; ++i)
    {
        styleButton (tabs[i], loopColour (i), false);
        tabs[i].onClick = [this, i] { selectSlot (i); };
        tabs[i].setTooltip ("Show this loop. Drop audio files here to load them.");
        addAndMakeVisible (tabs[i]);
        tabMenus[i].setButtonText ("...");
        styleButton (tabMenus[i], loopColour (i));
        tabMenus[i].onClick = [this, i] { openSlotMenu (i); };
        tabMenus[i].setTooltip ("Load audio, pick a built-in loop or clear this slot.");
        addAndMakeVisible (tabMenus[i]);
    }
    wave.onSliceClicked = [this] (int slice) {
        auto st = proc.getPattern().steps[(size_t) grid.selected];
        st.loop = proc.selectedSlot; st.slice = slice; st.on = true;
        proc.setStep (grid.selected, st);
    };
    addAndMakeVisible (wave);

    auto combo = [&] (juce::ComboBox& b, const char* id, std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>& a,
                      juce::Colour c, const juce::String& tip) {
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (s.getParameter (id))) b.addItemList (choice->choices, 1);
        b.getProperties().set ("accent", (juce::int64) c.getARGB());
        b.setTooltip (tip);
        addAndMakeVisible (b);
        a = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (s, id, b);
    };
    combo (modeBox, CbID::sliceMode, modeAtt, Pal::space, "Transient: cut at hits. Loudness: cut where the sound swells back up. "
           "Grid: cut on the beat grid. Equal: a fixed number of equal slices.\nChanging slicing redoes every loop's markers.");
    combo (gridBox, CbID::grid, gridAtt, Pal::space, "Grid size for Grid mode.");
    combo (lengthBox, CbID::length, lengthAtt, Pal::dynamics, "How many steps the pattern has.");
    combo (timeBox, CbID::delayDiv, timeAtt, Pal::space, "Delay time, synced to the tempo.");
    for (auto* sl : { &sens, &count })
    {
        sl->setSliderStyle (juce::Slider::LinearBar);
        sl->setColour (juce::Slider::trackColourId, Pal::space.withAlpha (0.45f));
        sl->setColour (juce::Slider::textBoxTextColourId, Pal::text);
        addAndMakeVisible (*sl);
    }
    sens.setTooltip ("Transient and Loudness modes: higher finds more slices.");
    count.setTooltip ("Equal mode: how many slices.");
    sensAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (s, CbID::sens, sens);
    countAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (s, CbID::count, count);
    styleButton (keyBtn, Pal::width, true);
    keyBtn.setTooltip ("Shifts loops 2 to 4 to the key of the first loop that has one. Drum loops are left alone.");
    addAndMakeVisible (keyBtn);
    keyAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, CbID::keyMatch, keyBtn);

    styleButton (shuffleBtn, Pal::dynamics);
    shuffleBtn.setTooltip ("Rearrange the slices into a new rhythm. Locked steps stay put.");
    shuffleBtn.onClick = [this] { proc.shuffle(); panel.refresh(); };
    orderBtn.onClick = [this] { proc.inOrder(); panel.refresh(); };
    orderBtn.setTooltip ("Put unlocked steps back in slice order.");
    lockAll.onClick = [this] { proc.setAllLocks (true); panel.refresh(); };
    unlockAll.onClick = [this] { proc.setAllLocks (false); panel.refresh(); };
    for (auto* b : { &shuffleBtn, &orderBtn, &lockAll, &unlockAll }) { if (b != &shuffleBtn) styleButton (*b, Pal::output); addAndMakeVisible (*b); }
    grid.onSelect = [this] (int i) { selectStep (i); };
    addAndMakeVisible (grid);
    addAndMakeVisible (panel);
    for (auto* k : { &chance, &nudge, &randPitch, &tighten, &swing, &bits, &rate, &tone, &crushLevel, &feedback, &verb, &spaceLevel })
        addAndMakeVisible (*k);

    dragHandle.setTooltip ("Drag the pattern straight onto a track in your DAW. Effects and tails are included. "
                           "A copy is kept in Music > ChopBloom Renders.");
    dragHandle.onProblem = [this] (const juce::String& m) { showMessage (m); };
    addAndMakeVisible (dragHandle);
    for (int b : { 1, 2, 4, 8 }) barsBox.addItem (juce::String (b) + (b == 1 ? " bar" : " bars"), b);
    barsBox.setSelectedId (proc.dragBars, juce::dontSendNotification);
    barsBox.onChange = [this] { proc.dragBars = barsBox.getSelectedId(); };
    barsBox.getProperties().set ("accent", (juce::int64) Pal::dynamics.getARGB());
    barsBox.setTooltip ("How long the dragged or saved audio is.");
    addAndMakeVisible (barsBox);
    styleButton (saveWav, Pal::dynamics);
    saveWav.setTooltip ("Save the pattern as a WAV in Music > ChopBloom Renders and show it in Finder.");
    saveWav.onClick = [this] {
        juce::String problem;
        const auto f = proc.renderToFile (proc.dragBars, problem);
        if (f.existsAsFile()) { f.revealToUser(); showMessage ("Saved " + f.getFileName()); }
        else showMessage (problem);
    };
    addAndMakeVisible (saveWav);
    message.setFont (font (13.0f, false));
    message.setColour (juce::Label::textColourId, Pal::width);
    message.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (message);

    refreshPresetBox();
    refreshTabs();
    selectStep (0);
    setSize (ChopBloomEditor::baseW, ChopBloomEditor::baseH);
}

void EditorContent::showMessage (const juce::String& m)
{
    message.setText (m, juce::dontSendNotification);
    messageTicks = 150;
}

void EditorContent::refreshPresetBox()
{
    presetBox.clear (juce::dontSendNotification);
    presetBox.getRootMenu()->addSectionHeader ("FACTORY");
    for (int i = 0; i < cb::numFactoryPresets; ++i)
        presetBox.addItem (juce::String (i + 1).paddedLeft ('0', 2) + "  " + cb::factoryPresets[i].name, i + 1);
    userPresets = proc.getUserPresets();
    if (! userPresets.isEmpty())
    {
        presetBox.addSeparator();
        presetBox.getRootMenu()->addSectionHeader ("USER");
        for (int i = 0; i < userPresets.size(); ++i) presetBox.addItem (userPresets[i].getFileNameWithoutExtension(), 1001 + i);
    }
    shownPreset = proc.currentPresetName;
    presetBox.setText (shownPreset, juce::dontSendNotification);
}

void EditorContent::refreshTabs()
{
    const auto loops = proc.getLoops();
    for (int i = 0; i < cb::maxLoops; ++i)
    {
        const auto& l = loops->loops[(size_t) i];
        static const juce::String dot = juce::String::fromUTF8 ("  \xc2\xb7  ");
        juce::String t = juce::String (i + 1) + "  ";
        if (l)
        {
            t << l->name << dot << juce::roundToInt (l->bpm);
            const double target = proc.targetBpm();
            if (l->stretch && std::abs (l->bpm - target) > 0.5) t << juce::String::fromUTF8 ("\xe2\x86\x92") << juce::roundToInt (target);
            if (l->clamped) t << "!";
            t << dot << cb::analysis::keyName (l->effectiveKey(), l->effectiveMinor());
            const int shift = juce::roundToInt (l->totalShift());
            if (shift != 0 && l->effectiveKey() >= 0)
            {
                const int rel = ((l->effectiveKey() + shift) % 12 + 12) % 12;
                t << juce::String::fromUTF8 (" \xe2\x86\x92 ") << cb::analysis::keyName (rel, l->effectiveMinor());
            }
            if (shift != 0) t << "  " << (shift > 0 ? "+" : juce::String::fromUTF8 ("\xe2\x88\x92")) << std::abs (shift);
            if (l->edited) t << dot << "Edited";
            juce::String tip;
            tip << l->name << "\nRecorded at " << juce::String (l->bpm, 1) << " BPM"
                << (l->stretch ? ", stretched to " + juce::String (juce::roundToInt (proc.targetBpm())) + " BPM" : ", not stretched")
                << (l->clamped ? " (limited to 2x; the tempos are far apart)" : "")
                << "\nKey: " << cb::analysis::keyName (l->effectiveKey(), l->effectiveMinor()) << (l->keyOverride >= 0 ? " (set by you)" : " (detected)");
            if (shift != 0) tip << ", shifted " << (shift > 0 ? "+" : "") << shift << " semitones";
            if (l->edited) tip << "\nMarkers edited by hand: slicing changes leave them alone.";
            tip << "\n\nUse the ... menu for tempo, key, shift and re-slicing.";
            tabs[i].setTooltip (tip);
        }
        else { t << "Empty"; tabs[i].setTooltip ("Drop audio files here, or use the ... menu."); }
        tabs[i].setButtonText (t);
        tabs[i].setToggleState (i == proc.selectedSlot, juce::dontSendNotification);
    }
}

void EditorContent::selectSlot (int slot)
{
    proc.selectedSlot = slot;
    refreshTabs();
    wave.highlightSlice = -1;
    wave.repaint();
}

void EditorContent::selectStep (int i)
{
    grid.selected = i;
    panel.setStepIndex (i);
    const auto st = proc.getPattern().steps[(size_t) i];
    if (proc.getLoops()->loops[(size_t) st.loop] && st.loop != proc.selectedSlot) selectSlot (st.loop);
    wave.highlightSlice = st.loop == proc.selectedSlot ? st.slice : -1;
    grid.repaint();
    wave.repaint();
}

void EditorContent::openSlotMenu (int slot)
{
    juce::PopupMenu demos;
    for (int i = 0; i < cb::demo::count; ++i)
        demos.addItem (100 + i, juce::String (cb::demo::loops[i].name) + "  (" + juce::String ((int) cb::demo::loops[i].bpm) + " BPM)");
    const auto l = proc.getLoops()->loops[(size_t) slot];
    juce::PopupMenu m;
    m.addSectionHeader ("LOOP " + juce::String (slot + 1));
    m.addItem (1, "Load audio file...");
    m.addSubMenu ("Built-in loops", demos);
    if (l)
    {
        m.addSeparator();
        m.addItem (10, "Stretch to song tempo", true, l->stretch);
        m.addItem (11, "Set loop tempo... (now " + juce::String (l->bpm, 1) + " BPM)");
        m.addItem (12, "Double loop tempo");
        m.addItem (13, "Half loop tempo");
        juce::PopupMenu keys;
        keys.addItem (300, "Auto (detected: " + cb::analysis::keyName (l->key, l->minor) + ")", true, l->keyOverride < 0);
        keys.addSeparator();
        for (int k = 0; k < 24; ++k) keys.addItem (400 + k, cb::analysis::keyName (k % 12, k >= 12), true, l->keyOverride == k);
        m.addSubMenu ("Key: " + cb::analysis::keyName (l->effectiveKey(), l->effectiveMinor()), keys);
        m.addItem (14, "Shift up 1 semitone", l->userShift < 12);
        m.addItem (15, "Shift down 1 semitone", l->userShift > -12);
        m.addItem (16, "Reset my shift", l->userShift != 0);
        m.addItem (17, "Re-slice this loop (undo marker edits)", l->edited);
    }
    m.addSeparator();
    m.addItem (2, "Clear", l != nullptr);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (tabMenus[slot]), [this, slot, l] (int r) {
        if (r == 1)
        {
            auto chooser = std::make_shared<juce::FileChooser> ("Load a loop", juce::File(), proc.formats.getWildcardForAllFormats());
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [this, slot, chooser] (const juce::FileChooser& fc) {
                                      if (fc.getResult().existsAsFile()) loadInto (slot, fc.getResult());
                                  });
        }
        else if (r == 2) proc.clearSlot (slot);
        else if (r == 10 && l) proc.setStretch (slot, ! l->stretch);
        else if (r == 11 && l)
        {
            auto* w = new juce::AlertWindow ("Loop tempo", "The tempo this loop was recorded at. ChopBloom stretches it from this to the song tempo.",
                                             juce::MessageBoxIconType::NoIcon);
            w->addTextEditor ("bpm", juce::String (l->bpm, 1));
            w->addButton ("Set", 1, juce::KeyPress (juce::KeyPress::returnKey));
            w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
            w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w, slot] (int res) {
                const double v = w->getTextEditorContents ("bpm").getDoubleValue();
                if (res == 1 && v >= 40 && v <= 300) proc.setLoopBpm (slot, v);
                else if (res == 1) showMessage ("Enter a tempo from 40 to 300 BPM.");
            }), true);
        }
        else if (r == 12 && l) proc.setLoopBpm (slot, l->bpm * 2);
        else if (r == 13 && l) proc.setLoopBpm (slot, l->bpm / 2);
        else if (r == 14 && l) proc.setUserShift (slot, l->userShift + 1);
        else if (r == 15 && l) proc.setUserShift (slot, l->userShift - 1);
        else if (r == 16) proc.setUserShift (slot, 0);
        else if (r == 17) proc.resliceLoop (slot);
        else if (r == 300) proc.setKeyOverride (slot, -1);
        else if (r >= 400 && r < 424) proc.setKeyOverride (slot, r - 400);
        else if (r >= 100) { proc.loadDemo (slot, r - 100); selectSlot (slot); }
    });
}

void EditorContent::loadInto (int slot, const juce::File& f)
{
    const auto problem = proc.loadFile (slot, f);
    if (problem.isNotEmpty()) showMessage (problem);
    selectSlot (slot);
}

int EditorContent::slotAt (juce::Point<int> p) const
{
    for (int i = 0; i < cb::maxLoops; ++i)
        if (tabs[i].getBounds().getUnion (tabMenus[i].getBounds()).contains (p)) return i;
    return proc.selectedSlot;
}

void EditorContent::tick()
{
    const int step = proc.uiStep.load();
    if (step != lastStep) { lastStep = step; grid.playing = step; grid.repaint(); }
    const float pos = proc.uiPos.load();
    if (std::abs (pos - lastPos) > 0.0005f) { lastPos = pos; wave.repaint(); }
    const int v = proc.patternVersion.load();
    if (v != lastPatternVersion) { lastPatternVersion = v; grid.repaint(); panel.refresh(); }
    const auto loops = proc.getLoops();
    if (loops.get() != lastLoops)
    {
        lastLoops = loops.get();
        refreshTabs();
        panel.refresh();
        const auto st = proc.getPattern().steps[(size_t) grid.selected];
        wave.highlightSlice = st.loop == proc.selectedSlot ? st.slice : -1;
        wave.repaint();
    }
    if (proc.currentPresetName != shownPreset) refreshPresetBox();
    if (barsBox.getSelectedId() != proc.dragBars) barsBox.setSelectedId (proc.dragBars, juce::dontSendNotification);
    if (proc.sliceNoticeVersion.load() != lastNotice) { lastNotice = proc.sliceNoticeVersion.load(); showMessage (proc.sliceNotice); }
    if (std::abs (proc.targetBpm() - lastTarget) > 0.5) { lastTarget = proc.targetBpm(); refreshTabs(); }
    if (messageTicks > 0 && --messageTicks == 0) message.setText ({}, juce::dontSendNotification);
}

void EditorContent::paint (juce::Graphics& g)
{
    using namespace juce;
    g.setGradientFill (ColourGradient (Pal::bgTop, 0, 0, Pal::bgBottom, 0, (float) getHeight(), false));
    g.fillAll();
    // soft colour blooms behind the UI
    for (auto [x, y, c] : { std::tuple<float, float, Colour> { 160.0f, 200.0f, Pal::dynamics }, { 1000.0f, 120.0f, Pal::space },
                            { 620.0f, 650.0f, Pal::output } })
    {
        g.setGradientFill (ColourGradient (c.withAlpha (0.13f), x, y, c.withAlpha (0.0f), x + 380.0f, y, true));
        g.fillEllipse (x - 380.0f, y - 380.0f, 760.0f, 760.0f);
    }
    // logo
    g.setFont (font (30.0f));
    for (int i = 3; i >= 1; --i)
    {
        g.setColour (Pal::dynamics.withAlpha (0.12f * (4 - i)));
        g.drawText ("CHOPBLOOM", 20 - i, 14 - i, 300 + 2 * i, 40 + 2 * i, Justification::centredLeft);
    }
    g.setGradientFill (ColourGradient (Pal::tone, 20, 0, Pal::dynamics, 260, 0, false));
    g.drawText ("CHOPBLOOM", 20, 14, 300, 40, Justification::centredLeft);
    g.setColour (Pal::dimText);
    g.setFont (font (11.0f, false));
    g.drawText (juce::String::fromUTF8 ("SAMPLE SLICER  \xc2\xb7  HOTWHEELZ AUDIO"), 22, 48, 300, 14, Justification::centredLeft);

    g.setFont (font (11.5f));
    g.setColour (Pal::space);
    g.drawText ("SLICE", 20, 302, 50, 26, Justification::centredLeft);
    g.setColour (Pal::dimText);
    g.drawText ("SENSITIVITY", 216, 302, 90, 26, Justification::centredLeft);
    g.drawText ("SLICES", 506, 302, 60, 26, Justification::centredLeft);
    g.drawText ("GRID", 718, 302, 40, 26, Justification::centredLeft);
    g.drawText ("STEPS", 1000, 340, 50, 30, Justification::centredLeft);
    g.setFont (font (11.0f, false));
    g.drawText ("MIDI: C1 = slice 1", 1020, 302, 140, 26, Justification::centredRight);

    drawPanel (g, { 410, 498, 250, 212 }, "FEEL", Pal::dynamics);
    drawPanel (g, { 670, 498, 330, 212 }, "CRUSH BUS", Pal::tone);
    g.setColour (Pal::space);
    g.setFont (font (12.5f));
    g.drawText ("SPACE BUS", 684, 604, 120, 16, Justification::centredLeft);
    drawPanel (g, { 1010, 498, 150, 212 }, "EXPORT", Pal::dynamics);
}

void EditorContent::resized()
{
    presetBox.setBounds (455, 18, 300, 30);
    prevPreset.setBounds (418, 18, 32, 30);
    nextPreset.setBounds (760, 18, 32, 30);
    savePreset.setBounds (798, 18, 62, 30);
    playBtn.setBounds (880, 18, 76, 30);
    tempo.setBounds (962, 18, 118, 30);
    volume.setBounds (1094, 6, 72, 60);
    message.setBounds (420, 52, 660, 16);

    const int tabW = (1140 - 3 * 8) / 4;
    for (int i = 0; i < cb::maxLoops; ++i)
    {
        tabs[i].setBounds (20 + i * (tabW + 8), 74, tabW - 34, 30);
        tabMenus[i].setBounds (20 + i * (tabW + 8) + tabW - 30, 74, 30, 30);
    }
    wave.setBounds (20, 112, 1140, 182);
    modeBox.setBounds (70, 302, 136, 26);
    sens.setBounds (300, 302, 196, 26);
    count.setBounds (560, 302, 150, 26);
    gridBox.setBounds (756, 302, 90, 26);
    keyBtn.setBounds (860, 302, 116, 26);

    shuffleBtn.setBounds (20, 340, 140, 30);
    orderBtn.setBounds (168, 340, 96, 30);
    lockAll.setBounds (272, 340, 96, 30);
    unlockAll.setBounds (376, 340, 106, 30);
    lengthBox.setBounds (1060, 340, 100, 30);
    grid.setBounds (20, 378, 1140, 110);

    panel.setBounds (20, 498, 380, 212);
    const int kw = 80, kh = 90;
    chance.setBounds (418, 524, kw, kh); nudge.setBounds (495, 524, kw, kh); randPitch.setBounds (572, 524, kw, kh);
    tighten.setBounds (456, 616, kw, kh); swing.setBounds (534, 616, kw, kh);
    bits.setBounds (678, 520, kw, kh - 6); rate.setBounds (758, 520, kw, kh - 6); tone.setBounds (838, 520, kw, kh - 6);
    crushLevel.setBounds (918, 520, kw, kh - 6);
    timeBox.setBounds (684, 640, 76, 24);
    feedback.setBounds (758, 620, kw, kh - 6); verb.setBounds (838, 620, kw, kh - 6); spaceLevel.setBounds (918, 620, kw, kh - 6);
    dragHandle.setBounds (1020, 526, 130, 104);
    barsBox.setBounds (1020, 638, 130, 26);
    saveWav.setBounds (1020, 672, 130, 28);
}
} // namespace cbui

// ================================================================== editor
ChopBloomEditor::ChopBloomEditor (ChopBloomProcessor& p) : AudioProcessorEditor (&p), proc (p), content (p)
{
    const int initialW = juce::jlimit (800, 2400, proc.editorWidth);
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    setResizable (true, true);
    setResizeLimits (800, 488, 2400, 1464);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) baseW / baseH);
    setSize (initialW, juce::roundToInt (initialW * (double) baseH / baseW));
    startTimerHz (30);
}

ChopBloomEditor::~ChopBloomEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void ChopBloomEditor::resized()
{
    const float scale = (float) getWidth() / (float) baseW;
    content.setBounds (0, 0, baseW, baseH);
    content.setTransform (juce::AffineTransform::scale (scale));
    proc.editorWidth = getWidth();
    proc.editorHeight = getHeight();
}

void ChopBloomEditor::timerCallback() { content.tick(); }

bool ChopBloomEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        if (juce::File (f).hasFileExtension ("wav;aif;aiff;flac;mp3;ogg;m4a;caf")) return true;
    return false;
}

void ChopBloomEditor::filesDropped (const juce::StringArray& files, int x, int y)
{
    const float scale = (float) getWidth() / (float) baseW;
    int slot = content.slotAt ({ juce::roundToInt (x / scale), juce::roundToInt (y / scale) });
    for (auto& f : files)
    {
        if (slot >= cb::maxLoops) break;
        if (juce::File (f).existsAsFile()) content.loadInto (slot++, juce::File (f));
    }
}
