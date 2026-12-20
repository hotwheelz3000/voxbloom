// ChopBloom - editor implementation
#include "ChopEditor.h"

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

static const juce::Colour cyan { 0xff3ee6ff }, pink { 0xffff4fc4 }, stageBg { 0xff0b0a1f };

juce::Colour stepColour (float t)
{
    return cyan.interpolatedWith (pink, juce::jlimit (0.0f, 1.0f, t));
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
        g.drawText ("Drop a loop here: WAV, AIFF, FLAC or MP3. Or use the ... menu on a loop tab.",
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

static int patternLength (ChopBloomProcessor& proc)
{
    static const int lens[] = { 8, 16, 32 };
    return lens[juce::jlimit (0, 2, (int) proc.apvts.getRawParameterValue (CbID::length)->load())];
}

// peak of each of `buckets` pieces of a slice, for the little waveforms
static void slicePeaks (const cb::Loop& l, int slice, int buckets, std::vector<float>& out)
{
    out.assign ((size_t) buckets, 0.0f);
    if (! l.original || l.numSlices() == 0) return;
    const int a = l.sliceStart (slice), b = juce::jmax (a + 1, l.sliceEnd (slice));
    const auto& buf = *l.original;
    const int stride = juce::jmax (1, (b - a) / (buckets * 48));
    for (int k = 0; k < buckets; ++k)
    {
        const int s0 = a + (int) ((juce::int64) (b - a) * k / buckets), s1 = a + (int) ((juce::int64) (b - a) * (k + 1) / buckets);
        float m = 0;
        for (int ch = 0; ch < buf.getNumChannels(); ++ch)
        {
            const float* d = buf.getReadPointer (ch);
            for (int i = s0; i < s1; i += stride) m = juce::jmax (m, std::abs (d[i]));
        }
        out[(size_t) k] = juce::jmin (1.0f, m);
    }
}

// ================================================================== constellation
juce::Point<float> Constellation::orbCentre (int slot) const
{
    static const float fx[] = { 0.13f, 0.37f, 0.6f, 0.84f }, fy[] = { 0.5f, 0.36f, 0.55f, 0.34f };
    return { getWidth() * fx[slot], getHeight() * fy[slot] };
}

juce::Point<float> Constellation::dotPos (int slot, int slice, int count) const
{
    const auto c = orbCentre (slot);
    const float r = orbRadius();
    const bool twoRings = count > 20;
    const float ring = r + (twoRings && slice % 2 ? 42.0f : 26.0f);
    const float a = -juce::MathConstants<float>::halfPi + juce::MathConstants<float>::twoPi * (float) slice / (float) juce::jmax (1, count);
    return { c.x + ring * std::cos (a), c.y + ring * std::sin (a) };
}

int Constellation::orbAt (juce::Point<float> p) const
{
    for (int i = 0; i < cb::maxLoops; ++i)
        if (p.getDistanceFrom (orbCentre (i)) < orbRadius() + 4.0f) return i;
    return -1;
}

std::pair<int, int> Constellation::dotAt (juce::Point<float> p) const
{
    const auto loops = proc.getLoops();
    for (int l = 0; l < cb::maxLoops; ++l)
        if (const auto& loop = loops->loops[(size_t) l])
            for (int i = 0; i < loop->numSlices(); ++i)
                if (p.getDistanceFrom (dotPos (l, i, loop->numSlices())) < 7.0f) return { l, i };
    return { -1, -1 };
}

void Constellation::paint (juce::Graphics& g)
{
    using namespace juce;
    const auto loops = proc.getLoops();
    const auto pat = proc.getPattern();
    const int len = patternLength (proc);
    const float r = orbRadius();

    // faint stars
    Random rng (7);
    for (int i = 0; i < 90; ++i)
    {
        g.setColour (Colours::white.withAlpha (0.05f + rng.nextFloat() * 0.12f));
        const float s = 1.0f + rng.nextFloat() * 1.4f;
        g.fillEllipse (rng.nextFloat() * getWidth(), rng.nextFloat() * getHeight(), s, s);
    }

    // sequence path: each step's slice joined to the next one
    Point<float> prev;
    bool havePrev = false;
    for (int i = 0; i < len; ++i)
    {
        const auto& s = pat.steps[(size_t) i];
        const auto& l = loops->loops[(size_t) jlimit (0, 3, s.loop)];
        if (! s.on || ! l || l->numSlices() == 0) continue;
        const auto p = dotPos (s.loop, jlimit (0, l->numSlices() - 1, s.slice), l->numSlices());
        if (havePrev)
        {
            const bool hot = i == playing;
            g.setColour (stepColour ((float) i / (float) len).withAlpha (hot ? 0.95f : 0.32f));
            g.drawLine ({ prev, p }, hot ? 2.4f : 1.2f);
        }
        prev = p;
        havePrev = true;
    }

    for (int slot = 0; slot < cb::maxLoops; ++slot)
    {
        const auto c = orbCentre (slot);
        const auto& l = loops->loops[(size_t) slot];
        const auto col = loopColour (slot);
        if (! l)
        {
            const bool hot = hoverOrb == slot;
            Path circle;
            circle.addEllipse (c.x - r, c.y - r, r * 2, r * 2);
            Path dashed;
            const float dashes[] = { 5.0f, 5.0f };
            PathStrokeType (1.4f).createDashedStroke (dashed, circle, dashes, 2);
            g.setColour (Colours::white.withAlpha (hot ? 0.6f : 0.28f));
            g.fillPath (dashed);
            g.setFont (font (26.0f, false));
            g.drawText ("+", Rectangle<float> (c.x - r, c.y - r, r * 2, r * 2).translated (0, -6), Justification::centred);
            g.setFont (font (11.0f));
            g.drawText ("Add a sample", Rectangle<float> (c.x - 60, c.y + r + 8, 120, 16), Justification::centred);
            continue;
        }
        // glow
        g.setGradientFill (ColourGradient (col.withAlpha (0.35f), c.x, c.y, col.withAlpha (0.0f), c.x + r * 2.4f, c.y, true));
        g.fillEllipse (c.x - r * 2.4f, c.y - r * 2.4f, r * 4.8f, r * 4.8f);
        g.setGradientFill (ColourGradient (col.brighter (0.5f), c.x - r * 0.3f, c.y - r * 0.4f, col.darker (0.8f), c.x + r, c.y + r, true));
        g.fillEllipse (c.x - r, c.y - r, r * 2, r * 2);
        if (slot == proc.selectedSlot || hoverOrb == slot)
        {
            g.setColour (Colours::white.withAlpha (slot == proc.selectedSlot ? 0.9f : 0.5f));
            g.drawEllipse (c.x - r - 3, c.y - r - 3, r * 2 + 6, r * 2 + 6, 1.5f);
        }
        g.setColour (Colours::white);
        g.setFont (font (20.0f));
        g.drawText (String (slot + 1), Rectangle<float> (c.x - r, c.y - r, r * 2, r * 2), Justification::centred);
        // label
        g.setFont (font (11.5f));
        const float below = r + (l->numSlices() > 20 ? 50.0f : 34.0f);
        g.drawFittedText (l->name, Rectangle<float> (c.x - 90, c.y + below, 180, 15).toNearestInt(), Justification::centred, 1);
        g.setColour (Pal::dimText);
        g.setFont (font (10.5f, false));
        String info;
        info << roundToInt (l->bpm) << " BPM  " << cb::analysis::keyName (l->effectiveKey(), l->effectiveMinor())
             << "  " << l->numSlices() << " slices";
        g.drawText (info, Rectangle<float> (c.x - 90, c.y + below + 14, 180, 14), Justification::centred);

        // slice dots
        for (int i = 0; i < l->numSlices(); ++i)
        {
            const auto p = dotPos (slot, i, l->numSlices());
            bool used = false, now = false;
            for (int k = 0; k < len; ++k)
            {
                const auto& s = pat.steps[(size_t) k];
                if (s.on && s.loop == slot && s.slice == i) { used = true; if (k == playing) now = true; }
            }
            if (now)
            {
                g.setColour (Colours::white.withAlpha (0.25f));
                g.fillEllipse (p.x - 9, p.y - 9, 18, 18);
            }
            g.setColour (now ? Colours::white : used ? col.brighter (0.3f) : col.withAlpha (0.35f));
            const float d = now ? 9.0f : used ? 7.0f : 5.0f;
            g.fillEllipse (p.x - d / 2, p.y - d / 2, d, d);
        }
    }
}

void Constellation::mouseMove (const juce::MouseEvent& e)
{
    const int o = orbAt (e.position);
    if (o != hoverOrb) { hoverOrb = o; repaint(); }
    const auto [l, s] = dotAt (e.position);
    if (l >= 0) setTooltip ("Loop " + juce::String (l + 1) + ", slice " + juce::String (s + 1) + ". Click to hear it.");
    else if (o >= 0 && proc.getLoops()->loops[(size_t) o]) setTooltip ("Double-click to edit this loop's slices. Right-click for tempo, key and more.");
    else if (o >= 0) setTooltip ("Click to load a sample, or drop audio files here.");
    else setTooltip ({});
}

void Constellation::mouseDown (const juce::MouseEvent& e)
{
    const int o = orbAt (e.position);
    if (e.mods.isPopupMenu()) { if (o >= 0 && onMenu) onMenu (o); return; }
    const auto [l, s] = dotAt (e.position);
    if (l >= 0) { proc.audition (l, s); return; }
    if (o < 0) return;
    if (! proc.getLoops()->loops[(size_t) o]) { if (onAdd) onAdd (o); return; }
    if (onSelectSlot) onSelectSlot (o);
}

void Constellation::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int o = orbAt (e.position);
    if (o >= 0 && proc.getLoops()->loops[(size_t) o] && onOpen) onOpen (o);
}

// ================================================================== sequence strip
juce::Rectangle<float> SeqStrip::cellBounds (int i, int length) const
{
    const float gap = length > 16 ? 3.0f : 5.0f;
    const float cw = (getWidth() - gap * (length - 1)) / length;
    return { i * (cw + gap), 0.0f, cw, (float) getHeight() };
}

int SeqStrip::cellAt (juce::Point<float> p, int length) const
{
    for (int i = 0; i < length; ++i) if (cellBounds (i, length).contains (p)) return i;
    return -1;
}

void SeqStrip::paint (juce::Graphics& g)
{
    using namespace juce;
    const auto pat = proc.getPattern();
    const int len = patternLength (proc);
    const auto loops = proc.getLoops();
    std::vector<float> pk;
    for (int i = 0; i < len; ++i)
    {
        const auto& s = pat.steps[(size_t) i];
        const auto r = cellBounds (i, len);
        const auto c = stepColour ((float) i / (float) jmax (1, len - 1));
        const auto& l = loops->loops[(size_t) jlimit (0, 3, s.loop)];
        const bool live = s.on && l && l->numSlices() > 0;
        g.setColour (live ? c.withAlpha (0.16f) : Colour (0xff100c26));
        g.fillRoundedRectangle (r, 5.0f);
        if (i % 4 == 0) { g.setColour (Colour (0x22ffffff)); g.fillRect (r.withHeight (2.0f)); }
        auto body = r.reduced (3.0f, 16.0f);
        if (live)
        {
            const int buckets = jmax (4, (int) body.getWidth() / 3);
            slicePeaks (*l, s.slice, buckets, pk);
            if (s.reverse) std::reverse (pk.begin(), pk.end());
            // fades shape the drawing too
            for (int k = 0; k < buckets; ++k)
            {
                const float t = (float) k / (float) buckets;
                float gain = 1.0f;
                if (s.fadeIn > 0) gain *= jmin (1.0f, t / s.fadeIn);
                if (s.fade > 0) gain *= jmin (1.0f, (1.0f - t) / s.fade);
                pk[(size_t) k] *= gain;
            }
            const float bw = body.getWidth() / buckets;
            g.setColour (c);
            for (int k = 0; k < buckets; ++k)
            {
                const float h = jmax (1.0f, pk[(size_t) k] * body.getHeight());
                g.fillRect (body.getX() + k * bw, body.getCentreY() - h / 2, jmax (1.0f, bw - 1.0f), h);
            }
            // ratchet lines
            g.setColour (Colours::white.withAlpha (0.8f));
            for (int d = 1; d < s.ratchet; ++d)
            {
                const float x = body.getX() + body.getWidth() * d / s.ratchet;
                g.drawLine (x, body.getY(), x, body.getBottom(), 1.2f);
            }
            // fade shapes
            g.setColour (Colours::white.withAlpha (0.55f));
            if (s.fadeIn > 0) g.drawLine (body.getX(), body.getBottom(), body.getX() + body.getWidth() * s.fadeIn, body.getY(), 1.2f);
            if (s.fade > 0) g.drawLine (body.getRight() - body.getWidth() * s.fade, body.getY(), body.getRight(), body.getBottom(), 1.2f);
            // labels
            g.setFont (font (len > 16 ? 9.0f : 10.5f));
            g.setColour (Colours::white);
            g.drawText (String (s.loop + 1) + "." + String (s.slice + 1), r.reduced (4, 2).withHeight (13), Justification::topLeft);
            String extras;
            if (s.reverse) extras << "R ";
            if (s.pitch != 0) extras << (s.pitch > 0 ? "+" : "") << s.pitch;
            g.setColour (Pal::dimText);
            g.drawText (extras, r.reduced (4, 2).removeFromBottom (13), Justification::bottomLeft);
        }
        else
        {
            g.setColour (Colour (0x33ffffff));
            g.drawLine (body.getX() + 4, body.getCentreY(), body.getRight() - 4, body.getCentreY(), 1.0f);
        }
        // bus dot
        if (s.bus > 0)
        {
            g.setColour (busColour (s.bus));
            g.fillEllipse (r.getRight() - 10, r.getBottom() - 10, 6, 6);
        }
        // lock
        const auto lockArea = Rectangle<float> (r.getRight() - 14.0f, r.getY() + 3.0f, 10.0f, 10.0f);
        g.setColour (s.locked ? Pal::width : Colour (0x30ffffff));
        g.drawRoundedRectangle (lockArea.withTrimmedTop (4.0f), 1.5f, 1.1f);
        Path shackle;
        shackle.addCentredArc (lockArea.getCentreX(), lockArea.getY() + 4.0f, 2.5f, 3.0f, 0, -1.57f, 1.57f, true);
        g.strokePath (shackle, PathStrokeType (1.1f));
        if (s.locked) g.fillRoundedRectangle (lockArea.withTrimmedTop (4.0f), 1.5f);

        if (i == playing) { g.setColour (Colours::white); g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 2.0f); }
        else if (i == selected) { g.setColour (c.brighter (0.4f)); g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.6f); }
        else { g.setColour (Colour (0x1cffffff)); g.drawRoundedRectangle (r, 5.0f, 1.0f); }
    }
}

void SeqStrip::mouseDown (const juce::MouseEvent& e)
{
    const int len = patternLength (proc);
    const int i = cellAt (e.position, len);
    if (i < 0) return;
    const auto r = cellBounds (i, len);
    if (juce::Rectangle<float> (r.getRight() - 18.0f, r.getY(), 18.0f, 18.0f).contains (e.position))
    {
        auto s = proc.getPattern().steps[(size_t) i];
        s.locked = ! s.locked;
        proc.setStep (i, s);
    }
    if (onSelect) onSelect (i);
}

void SeqStrip::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int i = cellAt (e.position, patternLength (proc));
    if (i < 0) return;
    auto s = proc.getPattern().steps[(size_t) i];
    s.on = ! s.on;
    proc.setStep (i, s);
}

// ================================================================== keyboard
int KeyboardView::numKeys() const
{
    return juce::jlimit (24, 60, ((proc.getLoops()->totalSlices() + 11) / 12) * 12);
}

static bool isBlack (int note) { const int n = note % 12; return n == 1 || n == 3 || n == 6 || n == 8 || n == 10; }

juce::Rectangle<float> KeyboardView::keyBounds (int i, bool& black) const
{
    int whites = 0;
    for (int k = 0; k < numKeys(); ++k) if (! isBlack (cb::firstNote + k)) ++whites;
    const float ww = getWidth() / (float) whites;
    int whiteIndex = 0;
    for (int k = 0; k < i; ++k) if (! isBlack (cb::firstNote + k)) ++whiteIndex;
    black = isBlack (cb::firstNote + i);
    if (black) return { whiteIndex * ww - ww * 0.32f, 0.0f, ww * 0.64f, getHeight() * 0.6f };
    return { whiteIndex * ww, 0.0f, ww, (float) getHeight() };
}

int KeyboardView::keyAt (juce::Point<float> p) const
{
    bool black = false;
    for (int pass = 0; pass < 2; ++pass)
        for (int i = 0; i < numKeys(); ++i)
            if (keyBounds (i, black).contains (p) && black == (pass == 0)) return i;
    return -1;
}

void KeyboardView::paint (juce::Graphics& g)
{
    using namespace juce;
    const auto loops = proc.getLoops();
    const int total = loops->totalSlices();
    for (int pass = 0; pass < 2; ++pass)
        for (int i = 0; i < numKeys(); ++i)
        {
            bool black = false;
            const auto r = keyBounds (i, black);
            if (black != (pass == 1)) continue;
            int l = -1, s = -1;
            const bool mapped = i < total && loops->locate (i, l, s);
            const bool lit = cb::firstNote + i == litNote;
            Colour base = black ? Colour (0xff15112c) : Colour (0xffd9d4ea);
            if (mapped) base = black ? loopColour (l).darker (0.9f) : loopColour (l).withSaturation (0.35f).brighter (0.6f);
            if (lit) base = Colours::white;
            g.setColour (base);
            g.fillRoundedRectangle (r.reduced (1.0f, 0.0f), 3.0f);
            g.setColour (Colour (0xff0b0a1f));
            g.drawRoundedRectangle (r.reduced (1.0f, 0.0f), 3.0f, 1.0f);
            if (mapped)
            {
                g.setColour (black ? Colours::white : Colour (0xff15112c));
                g.setFont (font (r.getWidth() > 18 ? 10.5f : 8.5f));
                g.drawText (String (s + 1), r.withTrimmedTop (r.getHeight() - 22), Justification::centred);
                g.setColour (loopColour (l));
                g.fillRect (r.reduced (3.0f, 0.0f).withHeight (4.0f));
            }
            if (! black && (cb::firstNote + i) % 12 == 0)
            {
                g.setColour (Colour (0xff5a5378));
                g.setFont (font (9.0f, false));
                g.drawText (MidiMessage::getMidiNoteName (cb::firstNote + i, true, true, 3), r.withTrimmedTop (r.getHeight() - 40).withHeight (14),
                            Justification::centred);
            }
        }
}

void KeyboardView::mouseDown (const juce::MouseEvent& e)
{
    const int i = keyAt (e.position);
    int l = -1, s = -1;
    if (i >= 0 && proc.getLoops()->locate (i, l, s)) { proc.audition (l, s); litNote = cb::firstNote + i; repaint(); }
}

// ================================================================== step panel
StepPanel::StepPanel (ChopBloomProcessor& p) : proc (p)
{
    for (auto* b : { &prevSlice, &nextSlice, &hear, &splitBtn }) { styleButton (*b, Pal::space); addAndMakeVisible (*b); }
    for (auto* b : { &onBtn, &lockBtn, &revBtn }) { styleButton (*b, Pal::width); addAndMakeVisible (*b); }
    loopBox.getProperties().set ("accent", (juce::int64) Pal::space.getARGB());
    addAndMakeVisible (loopBox);
    sliceLabel.setFont (font (13.0f));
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
    bus[1].setTooltip ("Send this step through the Crush effect.");
    bus[2].setTooltip ("Send this step through the Space effect (delay and reverb).");
    for (auto* s : { &pitch, &fadeIn, &fade })
    {
        s->setSliderStyle (juce::Slider::LinearBar);
        s->setColour (juce::Slider::trackColourId, Pal::dynamics.withAlpha (0.6f));
        s->setColour (juce::Slider::backgroundColourId, Pal::track);
        s->setColour (juce::Slider::textBoxTextColourId, Pal::text);
        s->setDoubleClickReturnValue (true, 0);
        addAndMakeVisible (*s);
    }
    pitch.setRange (-12, 12, 1);
    pitch.setTextValueSuffix (" st");
    pitch.setTooltip ("Repitch this step in semitones.");
    pitch.onValueChange = [this] { commit ([this] (cb::Step& s) { s.pitch = (int) pitch.getValue(); }); };
    fadeIn.setRange (0, 100, 1);
    fadeIn.setTextValueSuffix ("% fade in");
    fadeIn.setTooltip ("Fade this step in over part of its length.");
    fadeIn.onValueChange = [this] { commit ([this] (cb::Step& s) { s.fadeIn = (float) fadeIn.getValue() / 100.0f; }); };
    fade.setRange (0, 100, 1);
    fade.setTextValueSuffix ("% fade out");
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
    lockBtn.setTooltip ("Locked steps stay put when you randomize.");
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
    const auto before = step;
    change (step);
    if (std::memcmp (&before, &step, sizeof (cb::Step)) != 0) proc.setStep (index, step);
    refresh();
}

void StepPanel::refresh()
{
    step = proc.getPattern().steps[(size_t) index];
    const auto loops = proc.getLoops();
    loopBox.clear (juce::dontSendNotification);
    for (int i = 0; i < cb::maxLoops; ++i)
        if (const auto& l = loops->loops[(size_t) i]) loopBox.addItem (juce::String (i + 1) + ": " + l->name, i + 1);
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
    if (! fadeIn.isMouseButtonDown()) fadeIn.setValue (juce::roundToInt (step.fadeIn * 100), juce::dontSendNotification);
    if (! fade.isMouseButtonDown()) fade.setValue (juce::roundToInt (step.fade * 100), juce::dontSendNotification);
    repaint();
}

void StepPanel::paint (juce::Graphics& g)
{
    g.setColour (stepColour ((float) index / 31.0f));
    g.setFont (font (12.5f));
    g.drawText ("STEP " + juce::String (index + 1), 0, 4, 70, 26, juce::Justification::centredLeft);
    g.setColour (Pal::dimText);
    g.setFont (font (10.5f));
    g.drawText ("RATCHET", 0, 62, 70, 26, juce::Justification::centredLeft);
    g.drawText ("SEND", 330, 62, 50, 26, juce::Justification::centredLeft);
}

void StepPanel::resized()
{
    loopBox.setBounds (72, 4, 220, 26);
    prevSlice.setBounds (300, 4, 28, 26);
    sliceLabel.setBounds (330, 4, 104, 26);
    nextSlice.setBounds (436, 4, 28, 26);
    hear.setBounds (472, 4, 56, 26);
    splitBtn.setBounds (534, 4, 56, 26);
    onBtn.setBounds (604, 4, 56, 26);
    lockBtn.setBounds (666, 4, 60, 26);
    revBtn.setBounds (732, 4, 80, 26);
    for (int i = 0; i < 4; ++i) ratchet[i].setBounds (72 + i * 62, 62, 56, 26);
    for (int i = 0; i < 3; ++i) bus[i].setBounds (380 + i * 72, 62, 66, 26);
    const int x0 = 830, w = (getWidth() - x0) ;
    pitch.setBounds (x0, 4, w, 26);
    fadeIn.setBounds (x0, 34, w, 26);
    fade.setBounds (x0, 64, w, 26);
}

// ================================================================== drag handle
void DragHandle::paint (juce::Graphics& g)
{
    using namespace juce;
    auto r = getLocalBounds().toFloat().reduced (1);
    const bool hot = isMouseOver() || dragging;
    g.setGradientFill (ColourGradient (cyan.withAlpha (hot ? 0.45f : 0.28f), r.getX(), r.getY(),
                                       pink.withAlpha (hot ? 0.45f : 0.28f), r.getRight(), r.getBottom(), false));
    g.fillRoundedRectangle (r, 10.0f);
    glowRect (g, r, cyan, 10.0f, hot ? 1.0f : 0.55f);
    // wave glyph
    Path p;
    const float cy = r.getCentreY();
    for (int i = 0; i <= 24; ++i)
    {
        const float x = r.getX() + 12 + 34.0f * i / 24.0f;
        const float y = cy + std::sin (i * 1.1f) * 9.0f * std::exp (-std::abs (i - 12) / 8.0f);
        if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
    }
    g.setColour (Colours::white);
    g.strokePath (p, PathStrokeType (1.8f));
    g.setFont (font (13.0f));
    g.drawText (dragging ? "Drop it on a track" : "Drag Audio to DAW", r.withTrimmedLeft (54), Justification::centredLeft);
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
      dragHandle (p),
      pitchKnob (p.apvts, CbID::pitch, "Pitch", cyan, "Moves every loop up or down in semitones without changing the tempo."),
      volume (p.apvts, CbID::volume, "Out", pink, "Output level."),
      stage (p),
      gate (p.apvts, CbID::gate, "Gate", pink, "How much of each step a slice may ring. Lower is choppier."),
      nudge (p.apvts, CbID::nudge, "Nudge", pink, "Pushes hits a little late at random for a looser feel."),
      chance (p.apvts, CbID::chance, "Chance", pink, "How likely each step is to play. Below 100% some hits drop out."),
      tight (p.apvts, CbID::tighten, "Tight", pink, "Skips the quiet bit at the start of each slice so hits land right on the step."),
      randPitch (p.apvts, CbID::randPitch, "Rnd Pitch", pink, "How often a hit jumps up or down by an octave, fourth or fifth."),
      wave (p), strip (p), panel (p), keys (p),
      swing (p.apvts, CbID::swing, "Swing", cyan, "Delays every other step for a shuffle."),
      bits (p.apvts, CbID::crushBits, "Bits", Pal::tone, "Lower bit depth for grit."),
      rate (p.apvts, CbID::crushRate, "Rate", Pal::tone, "Lower sample rate for aliasing crunch."),
      tone (p.apvts, CbID::crushTone, "Tone", Pal::tone, "Low-pass filter on the Crush effect."),
      crushLevel (p.apvts, CbID::crushLevel, "Level", Pal::tone, "Crush effect volume."),
      feedback (p.apvts, CbID::feedback, "Feedback", Pal::space, "How many delay repeats."),
      verb (p.apvts, CbID::verb, "Reverb", Pal::space, "Reverb amount and size."),
      spaceLevel (p.apvts, CbID::spaceLevel, "Level", Pal::space, "Space effect volume.")
{
    auto& s = proc.apvts;
    setWantsKeyboardFocus (true);

    // ---- top bar
    dragHandle.setTooltip ("Drag the pattern straight onto a track in your DAW. Effects and tails are included. "
                           "A copy is kept in Music > ChopBloom Renders.");
    dragHandle.onProblem = [this] (const juce::String& m) { showMessage (m); };
    addAndMakeVisible (dragHandle);
    styleButton (dragMenu, cyan);
    dragMenu.setTooltip ("Length of the dragged audio, and Save WAV.");
    dragMenu.onClick = [this] {
        juce::PopupMenu m;
        m.addSectionHeader ("LENGTH");
        for (int b : { 1, 2, 4, 8 }) m.addItem (b, juce::String (b) + (b == 1 ? " bar" : " bars"), true, proc.dragBars == b);
        m.addSeparator();
        m.addItem (100, "Save WAV to Music > ChopBloom Renders");
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (dragMenu), [this] (int r) {
            if (r >= 1 && r <= 8) proc.dragBars = r;
            if (r == 100)
            {
                juce::String problem;
                const auto f = proc.renderToFile (proc.dragBars, problem);
                if (f.existsAsFile()) { f.revealToUser(); showMessage ("Saved " + f.getFileName()); }
                else showMessage (problem);
            }
        });
    };
    addAndMakeVisible (dragMenu);

    styleButton (randomBtn, pink);
    randomBtn.setTooltip ("New rhythm, new slice choices. Follows the Guide. Locked steps stay put.");
    randomBtn.onClick = [this] { proc.randomize (ChopBloomProcessor::rndAll); afterPatternChange(); };
    styleButton (rndSamples, cyan);
    rndSamples.setTooltip ("Swap which loop each step uses, keeping the rhythm.");
    rndSamples.onClick = [this] { proc.randomize (ChopBloomProcessor::rndSamples); afterPatternChange(); };
    styleButton (rndSlices, cyan);
    rndSlices.setTooltip ("Pick new slices from the same loops, keeping the rhythm.");
    rndSlices.onClick = [this] { proc.randomize (ChopBloomProcessor::rndSlices); afterPatternChange(); };
    for (auto* b : { &randomBtn, &rndSamples, &rndSlices }) addAndMakeVisible (*b);

    styleButton (playBtn, Pal::width, true);
    playBtn.setTooltip ("Play the pattern without the DAW running. In a DAW, the pattern follows the DAW's transport.");
    addAndMakeVisible (playBtn);
    playAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, CbID::play, playBtn);
    tempo.setSliderStyle (juce::Slider::LinearBar);
    tempo.setColour (juce::Slider::trackColourId, Pal::width.withAlpha (0.4f));
    tempo.setColour (juce::Slider::textBoxTextColourId, Pal::text);
    tempo.setTooltip ("Tempo for the PLAY button. In a DAW, the DAW's tempo is used.");
    addAndMakeVisible (tempo);
    tempoAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (s, CbID::bpm, tempo);

    auto combo = [&] (juce::ComboBox& b, const char* id, std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>& a,
                      juce::Colour c, const juce::String& tip) {
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (s.getParameter (id))) b.addItemList (choice->choices, 1);
        b.getProperties().set ("accent", (juce::int64) c.getARGB());
        b.setTooltip (tip);
        addAndMakeVisible (b);
        a = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (s, id, b);
    };
    combo (guideBox, CbID::guide, guideAtt, cyan, "Guide rhythm for Randomize: its main hits always play and get your punchiest slices.");
    combo (keyBox, CbID::keyTarget, keyTargetAtt, cyan, "Key for Key Match. Auto uses the first loop that has a key. Picking a key turns Key Match on.");
    keyBox.onChange = [this] {
        if (keyBox.getSelectedId() > 1)
            if (auto* km = proc.apvts.getParameter (CbID::keyMatch)) km->setValueNotifyingHost (1.0f);
    };
    songKey.setFont (font (12.0f));
    songKey.setColour (juce::Label::textColourId, Pal::text);
    songKey.setJustificationType (juce::Justification::centredRight);
    songKey.setTooltip ("The key your kit plays in now, after Key Match and Pitch.");
    addAndMakeVisible (songKey);
    addAndMakeVisible (pitchKnob);
    addAndMakeVisible (volume);

    // ---- stage
    stage.onOpen = [this] (int slot) { openLoopEditor (slot); };
    stage.onAdd = [this] (int slot) { chooseFileFor (slot); };
    stage.onMenu = [this] (int slot) { openSlotMenu (slot, &stage); };
    stage.onSelectSlot = [this] (int slot) { selectSlot (slot); };
    addAndMakeVisible (stage);
    for (auto* k : { &gate, &nudge, &chance, &tight, &randPitch }) addAndMakeVisible (*k);

    styleButton (backBtn, cyan);
    backBtn.onClick = [this] { closeLoopEditor(); };
    styleButton (loopMenuBtn, cyan);
    loopMenuBtn.onClick = [this] { openSlotMenu (proc.selectedSlot, &loopMenuBtn); };
    loopTitle.setFont (font (15.0f));
    loopTitle.setColour (juce::Label::textColourId, Pal::text);
    wave.onSliceClicked = [this] (int slice) {
        auto st = proc.getPattern().steps[(size_t) strip.selected];
        st.loop = proc.selectedSlot; st.slice = slice; st.on = true;
        proc.setStep (strip.selected, st);
    };
    combo (modeBox, CbID::sliceMode, modeAtt, cyan, "Transient: cut at hits. Loudness: cut where the sound swells back up. "
           "Grid: cut on the beat grid. Equal: a fixed number of equal slices.\nChanging slicing redoes every loop's markers except ones you moved.");
    combo (gridBox, CbID::grid, gridAtt, cyan, "Grid size for Grid mode.");
    for (auto* sl : { &sens, &count })
    {
        sl->setSliderStyle (juce::Slider::LinearBar);
        sl->setColour (juce::Slider::trackColourId, cyan.withAlpha (0.4f));
        sl->setColour (juce::Slider::textBoxTextColourId, Pal::text);
        addAndMakeVisible (*sl);
    }
    sens.setTooltip ("Transient and Loudness modes: higher finds more slices.");
    count.setTooltip ("Equal mode: how many slices.");
    sensAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (s, CbID::sens, sens);
    countAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (s, CbID::count, count);
    styleButton (keyBtn, Pal::width, true);
    keyBtn.setTooltip ("Shifts loops to the chosen key (or the first loop's key on Auto). Drum loops are left alone.");
    keyAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, CbID::keyMatch, keyBtn);
    for (juce::Component* c : { (juce::Component*) &backBtn, (juce::Component*) &loopMenuBtn, (juce::Component*) &loopTitle,
                                (juce::Component*) &wave, (juce::Component*) &keyBtn })
        addChildComponent (c);

    // ---- bottom tabs
    const char* tabNames[] = { "Sequence", "Keyboard", "Effects" };
    for (int i = 0; i < 3; ++i)
    {
        tabBtns[i].setButtonText (tabNames[i]);
        styleButton (tabBtns[i], i == 0 ? pink : i == 1 ? cyan : Pal::tone);
        tabBtns[i].onClick = [this, i] { showTab (i); };
        addAndMakeVisible (tabBtns[i]);
    }
    rhythmBox.getProperties().set ("accent", (juce::int64) pink.getARGB());
    for (int i = 0; i < cb::numRhythms; ++i) rhythmBox.addItem (cb::rhythms[i].name, i + 1);
    rhythmBox.setTextWhenNothingSelected (juce::String::fromUTF8 ("Choose\xe2\x80\xa6"));
    rhythmBox.setTooltip ("Pattern library: puts a rhythm on the steps (on/off, ratchets, reverses, fades) and keeps your slice choices.");
    rhythmBox.onChange = [this] {
        const int id = rhythmBox.getSelectedId();
        if (id > 0 && id - 1 != proc.currentRhythm) { proc.applyRhythm (id - 1); afterPatternChange(); }
    };
    prevRhythm.onClick = [this] { proc.applyRhythm ((proc.currentRhythm + cb::numRhythms - 1) % cb::numRhythms); afterPatternChange(); };
    nextRhythm.onClick = [this] { proc.applyRhythm ((proc.currentRhythm + 1) % cb::numRhythms); afterPatternChange(); };
    sparkle.setTooltip ("Randomize just the rhythm: which steps play and their ratchets.");
    sparkle.onClick = [this] { proc.randomize (ChopBloomProcessor::rndRhythm); afterPatternChange(); };
    rndClear.setTooltip ("Randomize or clear one part of the sequence.");
    rndClear.onClick = [this] {
        juce::PopupMenu m;
        m.addSectionHeader ("RANDOMIZE");
        m.addItem (1, "Everything");
        m.addItem (2, "Rhythm");
        m.addItem (3, "Slices");
        m.addItem (4, "Samples");
        m.addItem (5, "Pitch");
        m.addItem (6, "Ratchets");
        m.addSectionHeader ("CLEAR");
        m.addItem (11, "Pitch");
        m.addItem (12, "Ratchets");
        m.addItem (13, "Fades");
        m.addItem (14, "Effect sends");
        m.addItem (15, "Reverses");
        m.addItem (16, "Turn every step on");
        m.addSeparator();
        m.addItem (20, "Put steps in slice order");
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (rndClear), [this] (int r) {
            if (r >= 1 && r <= 6) proc.randomize (r - 1);
            else if (r >= 11 && r <= 16) proc.clearPart (r - 11);
            else if (r == 20) proc.inOrder();
            else return;
            afterPatternChange();
        });
    };
    lockAll.setTooltip ("Lock every step so randomizing leaves them alone.");
    lockAll.onClick = [this] { proc.setAllLocks (true); afterPatternChange(); };
    unlockAll.onClick = [this] { proc.setAllLocks (false); afterPatternChange(); };
    for (auto* b : { &prevRhythm, &nextRhythm, &sparkle, &rndClear }) { styleButton (*b, pink); addAndMakeVisible (*b); }
    for (auto* b : { &lockAll, &unlockAll }) { styleButton (*b, Pal::output); addAndMakeVisible (*b); }
    addAndMakeVisible (rhythmBox);
    combo (lengthBox, CbID::length, lengthAtt, pink, "How many steps the sequence has.");
    strip.onSelect = [this] (int i) { selectStep (i); };
    addAndMakeVisible (strip);
    addAndMakeVisible (panel);
    keys.setTooltip ("Each key plays one slice (C1 is the first). Click a key to hear it, or play them from MIDI.");
    addChildComponent (keys);
    for (auto* k : { &swing, &bits, &rate, &tone, &crushLevel, &feedback, &verb, &spaceLevel }) addChildComponent (*k);
    combo (timeBox, CbID::delayDiv, timeAtt, Pal::space, "Delay time, synced to the tempo.");

    // ---- bottom bar
    styleButton (presetBtn, cyan);
    presetBtn.setTooltip ("Presets: slicing, feel, effects and steps. They never load audio.");
    presetBtn.onClick = [this] { openPresetMenu(); };
    addAndMakeVisible (presetBtn);
    filterBox.addItemList ({ "All", "Factory", "User" }, 1);
    filterBox.setSelectedId (1, juce::dontSendNotification);
    filterBox.getProperties().set ("accent", (juce::int64) cyan.getARGB());
    filterBox.setTooltip ("Show factory presets, your own, or both.");
    addAndMakeVisible (filterBox);
    prevPreset.onClick = [this] { stepPreset (-1); };
    nextPreset.onClick = [this] { stepPreset (1); };
    savePreset.setTooltip ("Save the settings and steps as a preset (no audio).");
    savePreset.onClick = [this] {
        auto* w = new juce::AlertWindow ("Save preset", "Name your preset. It saves the slicing, feel, effects and steps, not the loops.", juce::MessageBoxIconType::NoIcon);
        w->addTextEditor ("name", proc.currentPresetName);
        w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w] (int r) {
            if (r == 1 && ! proc.saveUserPreset (w->getTextEditorContents ("name"))) showMessage ("Couldn't save that preset.");
            refreshPresetBox();
        }), true);
    };
    shareBtn.setTooltip ("Save the whole kit, loops included, as one .cbshare file you can send to someone. "
                         "They open it from the preset menu or by dropping it on ChopBloom.");
    shareBtn.onClick = [this] {
        auto* w = new juce::AlertWindow ("Share kit", "Saves your loops, slices, sequence and settings in one file in Music > ChopBloom Shared.",
                                         juce::MessageBoxIconType::NoIcon);
        w->addTextEditor ("name", proc.currentPresetName);
        w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w] (int r) {
            if (r != 1) return;
            juce::String problem;
            const auto f = proc.saveShareFile (w->getTextEditorContents ("name"), problem);
            if (f.existsAsFile()) { f.revealToUser(); showMessage ("Saved " + f.getFileName()); }
            else showMessage (problem);
        }), true);
    };
    undoBtn.setTooltip ("Undo the last sequence change (Cmd+Z).");
    undoBtn.onClick = [this] { if (proc.undo()) afterPatternChange(); };
    redoBtn.setTooltip ("Redo (Cmd+Shift+Z).");
    redoBtn.onClick = [this] { if (proc.redo()) afterPatternChange(); };
    clearAllBtn.setTooltip ("Remove every loop and reset the sequence.");
    clearAllBtn.onClick = [this] {
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::WarningIcon, "Clear all?",
            "This removes every loop and resets the sequence. Your settings stay. Undo won't bring the loops back.",
            "Clear", "Cancel", this, juce::ModalCallbackFunction::create ([this] (int r) {
                if (r == 1) { closeLoopEditor(); proc.clearAll(); afterPatternChange(); }
            }));
    };
    for (auto* b : { &prevPreset, &nextPreset, &savePreset, &shareBtn }) { styleButton (*b, cyan); addAndMakeVisible (*b); }
    for (auto* b : { &undoBtn, &redoBtn, &clearAllBtn }) { styleButton (*b, Pal::output); addAndMakeVisible (*b); }
    message.setFont (font (12.5f, false));
    message.setColour (juce::Label::textColourId, Pal::width);
    message.setJustificationType (juce::Justification::centredLeft);
    message.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (message);

    refreshPresetBox();
    refreshRhythmBox();
    selectStep (0);
    showTab (0);
    setSize (ChopBloomEditor::baseW, ChopBloomEditor::baseH);
}

void EditorContent::afterPatternChange()
{
    refreshRhythmBox();
    panel.refresh();
    strip.repaint();
    stage.repaint();
}

void EditorContent::showMessage (const juce::String& m)
{
    message.setText (m, juce::dontSendNotification);
    message.toFront (false);
    messageTicks = 150;
}

void EditorContent::showTab (int t)
{
    tab = juce::jlimit (0, 2, t);
    for (int i = 0; i < 3; ++i) tabBtns[i].setToggleState (i == tab, juce::dontSendNotification);
    updateVisibility();
    repaint();
}

void EditorContent::updateVisibility()
{
    const bool seq = tab == 0;
    for (juce::Component* c : { (juce::Component*) &prevRhythm, (juce::Component*) &nextRhythm, (juce::Component*) &sparkle,
                                (juce::Component*) &rndClear, (juce::Component*) &lockAll, (juce::Component*) &unlockAll,
                                (juce::Component*) &rhythmBox, (juce::Component*) &lengthBox, (juce::Component*) &strip, (juce::Component*) &panel })
        c->setVisible (seq);
    keys.setVisible (tab == 1);
    for (juce::Component* c : { (juce::Component*) &swing, (juce::Component*) &bits, (juce::Component*) &rate, (juce::Component*) &tone,
                                (juce::Component*) &crushLevel, (juce::Component*) &feedback, (juce::Component*) &verb,
                                (juce::Component*) &spaceLevel, (juce::Component*) &timeBox })
        c->setVisible (tab == 2);

    stage.setVisible (! loopEditor);
    for (auto* k : { &gate, &nudge, &chance, &tight, &randPitch }) k->setVisible (! loopEditor);
    for (juce::Component* c : { (juce::Component*) &backBtn, (juce::Component*) &loopMenuBtn, (juce::Component*) &loopTitle,
                                (juce::Component*) &wave, (juce::Component*) &keyBtn, (juce::Component*) &modeBox,
                                (juce::Component*) &gridBox, (juce::Component*) &sens, (juce::Component*) &count })
        c->setVisible (loopEditor);
}

void EditorContent::openLoopEditor (int slot)
{
    if (! proc.getLoops()->loops[(size_t) juce::jlimit (0, 3, slot)]) return;
    loopEditor = true;
    selectSlot (slot);
    refreshEditorHeader();
    updateVisibility();
    repaint();
}

void EditorContent::closeLoopEditor()
{
    loopEditor = false;
    updateVisibility();
    repaint();
}

void EditorContent::refreshEditorHeader()
{
    const auto& l = proc.getLoops()->loops[(size_t) proc.selectedSlot];
    if (! l) { if (loopEditor) closeLoopEditor(); return; }
    static const juce::String dot = juce::String::fromUTF8 ("  \xc2\xb7  ");
    juce::String t;
    t << "Loop " << (proc.selectedSlot + 1) << dot << l->name << dot << juce::roundToInt (l->bpm);
    const double target = proc.targetBpm();
    if (l->stretch && std::abs (l->bpm - target) > 0.5) t << juce::String::fromUTF8 ("\xe2\x86\x92") << juce::roundToInt (target);
    if (l->clamped) t << "!";
    t << " BPM" << dot << cb::analysis::keyName (l->effectiveKey(), l->effectiveMinor());
    const int shift = juce::roundToInt (l->totalShift() + proc.globalShift());
    if (shift != 0) t << "  " << (shift > 0 ? "+" : juce::String::fromUTF8 ("\xe2\x88\x92")) << std::abs (shift);
    if (l->edited) t << dot << "Edited";
    loopTitle.setText (t, juce::dontSendNotification);
    loopTitle.setTooltip ("Drag markers to move them, double-click to add or remove one, click a slice to put it on the selected step."
                          + juce::String (l->clamped ? "\nTempo change limited to 2x; the tempos are far apart." : ""));
}

void EditorContent::refreshRhythmBox()
{
    if (proc.currentRhythm >= 0) rhythmBox.setSelectedId (proc.currentRhythm + 1, juce::dontSendNotification);
    else rhythmBox.setSelectedId (0, juce::dontSendNotification);
    lastRhythm = proc.currentRhythm;
}

void EditorContent::refreshPresetBox()
{
    userPresets = proc.getUserPresets();
    shownPreset = proc.currentPresetName;
    presetBtn.setButtonText (shownPreset);
}

void EditorContent::openPresetMenu()
{
    const int filter = filterBox.getSelectedId();
    userPresets = proc.getUserPresets();
    shareFiles.clear();
    for (const auto& f : ChopBloomProcessor::getShareFolder().findChildFiles (juce::File::findFiles, false, "*.cbshare")) shareFiles.add (f);
    juce::PopupMenu m;
    if (filter != 3)
    {
        m.addSectionHeader ("FACTORY");
        const auto& fp = cb::factoryPresets();
        juce::StringArray cats;
        for (const auto& f : fp) cats.addIfNotAlreadyThere (f.category);
        for (const auto& cat : cats)
        {
            juce::PopupMenu sub;
            for (int i = 0; i < (int) fp.size(); ++i)
                if (juce::String (fp[(size_t) i].category) == cat) sub.addItem (i + 1, fp[(size_t) i].name, true, proc.getCurrentProgram() == i && userIndex < 0);
            m.addSubMenu (cat, sub);
        }
    }
    if (filter != 2)
    {
        m.addSectionHeader ("USER");
        if (userPresets.isEmpty()) m.addItem (-1, "(none yet: press Save)", false);
        for (int i = 0; i < userPresets.size(); ++i) m.addItem (1001 + i, userPresets[i].getFileNameWithoutExtension(), true, userIndex == i);
    }
    m.addSeparator();
    juce::PopupMenu shared;
    for (int i = 0; i < shareFiles.size(); ++i) shared.addItem (5001 + i, shareFiles[i].getFileNameWithoutExtension());
    shared.addItem (5000, "Open share file...");
    m.addSubMenu ("Shared kits (with audio)", shared);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (presetBtn), [this] (int r) {
        if (r >= 1 && r <= cb::numFactoryPresets()) { userIndex = -1; proc.applyFactoryPreset (r - 1); }
        else if (r > 1000 && r - 1001 < userPresets.size()) { userIndex = r - 1001; proc.loadUserPreset (userPresets[userIndex]); }
        else if (r > 5000 && r - 5001 < shareFiles.size()) loadShare (shareFiles[r - 5001]);
        else if (r == 5000)
        {
            auto chooser = std::make_shared<juce::FileChooser> ("Open a ChopBloom kit", ChopBloomProcessor::getShareFolder(), "*.cbshare");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [this, chooser] (const juce::FileChooser& fc) { if (fc.getResult().existsAsFile()) loadShare (fc.getResult()); });
            return;
        }
        else return;
        selectStep (0);
        afterPatternChange();
    });
}

bool EditorContent::loadShare (const juce::File& f)
{
    closeLoopEditor();
    if (! proc.loadShareFile (f)) { showMessage ("That isn't a ChopBloom share file."); return false; }
    userIndex = -1;
    showMessage ("Opened " + f.getFileName());
    selectStep (0);
    afterPatternChange();
    return true;
}

void EditorContent::stepPreset (int delta)
{
    const int filter = filterBox.getSelectedId();
    userPresets = proc.getUserPresets();
    if (filter == 3 || (filter == 1 && userIndex >= 0))
    {
        if (! userPresets.isEmpty())
        {
            userIndex = ((userIndex < 0 ? 0 : userIndex + delta) % userPresets.size() + userPresets.size()) % userPresets.size();
            proc.loadUserPreset (userPresets[userIndex]);
        }
    }
    else
    {
        const int n = cb::numFactoryPresets();
        userIndex = -1;
        proc.applyFactoryPreset (((proc.getCurrentProgram() + delta) % n + n) % n);
    }
    selectStep (0);
    afterPatternChange();
}

void EditorContent::selectSlot (int slot)
{
    proc.selectedSlot = slot;
    wave.highlightSlice = -1;
    if (loopEditor) refreshEditorHeader();
    wave.repaint();
    stage.repaint();
}

void EditorContent::selectStep (int i)
{
    strip.selected = i;
    stage.selectedStep = i;
    panel.setStepIndex (i);
    const auto st = proc.getPattern().steps[(size_t) i];
    if (proc.getLoops()->loops[(size_t) st.loop] && st.loop != proc.selectedSlot && ! loopEditor) proc.selectedSlot = st.loop;
    wave.highlightSlice = st.loop == proc.selectedSlot ? st.slice : -1;
    strip.repaint();
    wave.repaint();
    stage.repaint();
}

void EditorContent::chooseFileFor (int slot)
{
    auto chooser = std::make_shared<juce::FileChooser> ("Load a sample", juce::File(), proc.formats.getWildcardForAllFormats());
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this, slot, chooser] (const juce::FileChooser& fc) {
                              if (fc.getResult().existsAsFile()) loadInto (slot, fc.getResult());
                          });
}

void EditorContent::openSlotMenu (int slot, juce::Component* target)
{
    const auto l = proc.getLoops()->loops[(size_t) slot];
    juce::PopupMenu m;
    m.addSectionHeader ("LOOP " + juce::String (slot + 1));
    m.addItem (1, l ? "Replace audio..." : "Load audio...");
    if (l)
    {
        m.addItem (3, "Edit slices");
        m.addSeparator();
        m.addItem (10, "Stretch to song tempo", true, l->stretch);
        m.addItem (11, "Set loop tempo... (now " + juce::String (l->bpm, 1) + " BPM)");
        m.addItem (12, "Double loop tempo");
        m.addItem (13, "Half loop tempo");
        juce::PopupMenu keyMenu;
        keyMenu.addItem (300, "Auto (detected: " + cb::analysis::keyName (l->key, l->minor) + ")", true, l->keyOverride < 0);
        keyMenu.addSeparator();
        for (int k = 0; k < 24; ++k) keyMenu.addItem (400 + k, cb::analysis::keyName (k % 12, k >= 12), true, l->keyOverride == k);
        m.addSubMenu ("Key: " + cb::analysis::keyName (l->effectiveKey(), l->effectiveMinor()), keyMenu);
        m.addItem (14, "Shift up 1 semitone", l->userShift < 12);
        m.addItem (15, "Shift down 1 semitone", l->userShift > -12);
        m.addItem (16, "Reset my shift", l->userShift != 0);
        m.addItem (17, "Re-slice this loop (undo marker edits)", l->edited);
    }
    m.addSeparator();
    m.addItem (2, "Clear", l != nullptr);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (target), [this, slot, l] (int r) {
        if (r == 1) chooseFileFor (slot);
        else if (r == 2) { if (loopEditor && slot == proc.selectedSlot) closeLoopEditor(); proc.clearSlot (slot); }
        else if (r == 3) openLoopEditor (slot);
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
    if (loopEditor) return proc.selectedSlot;
    const auto local = (p - stage.getPosition()).toFloat();
    int best = proc.selectedSlot;
    float bestD = 1e9f;
    if (stage.getLocalBounds().toFloat().contains (local))
        for (int i = 0; i < cb::maxLoops; ++i)
            if (const float d = local.getDistanceFrom (stage.orbCentre (i)); d < bestD) { bestD = d; best = i; }
    return best;
}

bool EditorContent::keyPressed (const juce::KeyPress& k)
{
    const bool cmd = k.getModifiers().isCommandDown();
    if (cmd && k.getKeyCode() == 'Z' && k.getModifiers().isShiftDown()) { if (proc.redo()) afterPatternChange(); return true; }
    if (cmd && k.getKeyCode() == 'Z') { if (proc.undo()) afterPatternChange(); return true; }
    if (k == juce::KeyPress::escapeKey && loopEditor) { closeLoopEditor(); return true; }
    return false;
}

void EditorContent::tick()
{
    const int step = proc.uiStep.load();
    if (step != lastStep) { lastStep = step; strip.playing = step; stage.playing = step; strip.repaint(); stage.repaint(); }
    const float pos = proc.uiPos.load();
    if (loopEditor && std::abs (pos - lastPos) > 0.0005f) { lastPos = pos; wave.repaint(); }
    const int note = proc.uiNote.load();
    if (note != lastNote) { lastNote = note; keys.litNote = note; keys.repaint(); }
    const int v = proc.patternVersion.load();
    if (v != lastPatternVersion) { lastPatternVersion = v; strip.repaint(); stage.repaint(); panel.refresh(); }
    if (proc.currentRhythm != lastRhythm) refreshRhythmBox();
    const auto loops = proc.getLoops();
    if (loops.get() != lastLoops)
    {
        lastLoops = loops.get();
        panel.refresh();
        if (loopEditor) refreshEditorHeader();
        const auto st = proc.getPattern().steps[(size_t) strip.selected];
        wave.highlightSlice = st.loop == proc.selectedSlot ? st.slice : -1;
        wave.repaint(); stage.repaint(); strip.repaint(); keys.repaint();
    }
    undoBtn.setEnabled (proc.canUndo());
    redoBtn.setEnabled (proc.canRedo());
    if (proc.currentPresetName != shownPreset) refreshPresetBox();
    const auto k = proc.songKey();
    if (k != shownKey) { shownKey = k; songKey.setText (k, juce::dontSendNotification); if (loopEditor) refreshEditorHeader(); }
    if (proc.sliceNoticeVersion.load() != lastNotice) { lastNotice = proc.sliceNoticeVersion.load(); showMessage (proc.sliceNotice); }
    if (std::abs (proc.targetBpm() - lastTarget) > 0.5) { lastTarget = proc.targetBpm(); if (loopEditor) refreshEditorHeader(); }
    if (messageTicks > 0 && --messageTicks == 0) message.setText ({}, juce::dontSendNotification);
}

void EditorContent::paint (juce::Graphics& g)
{
    using namespace juce;
    g.setGradientFill (ColourGradient (Colour (0xff14112e), 0, 0, Colour (0xff07071a), 0, (float) getHeight(), false));
    g.fillAll();

    // top bar labels
    g.setFont (font (10.5f));
    g.setColour (Pal::dimText);
    g.drawText ("TEMPO", 256, 8, 110, 14, Justification::centredLeft);
    g.drawText ("GUIDE", 712, 8, 124, 14, Justification::centredLeft);
    g.drawText ("KEY", 846, 8, 60, 14, Justification::centredLeft);

    // stage
    const Rectangle<float> st (20, 72, 1140, 330);
    g.setColour (stageBg);
    g.fillRoundedRectangle (st, 14.0f);
    g.setGradientFill (ColourGradient (cyan.withAlpha (0.10f), st.getX(), st.getY(), pink.withAlpha (0.10f), st.getRight(), st.getBottom(), false));
    g.fillRoundedRectangle (st, 14.0f);
    g.setColour (Colour (0x22ffffff));
    g.drawRoundedRectangle (st, 14.0f, 1.0f);
    if (loopEditor)
    {
        g.setColour (Pal::dimText);
        g.setFont (font (10.5f));
        g.drawText ("SLICE BY", 36, 362, 60, 26, Justification::centredLeft);
        g.drawText ("SENSITIVITY", 252, 362, 80, 26, Justification::centredLeft);
        g.drawText ("SLICES", 520, 362, 50, 26, Justification::centredLeft);
        g.drawText ("GRID", 714, 362, 40, 26, Justification::centredLeft);
        g.setFont (font (10.5f, false));
        g.drawText ("MIDI: C1 = slice 1", 990, 362, 154, 26, Justification::centredRight);
    }

    // bottom panel
    const Rectangle<float> bp (20, 444, 1140, 222);
    g.setColour (Colour (0xd0100d26));
    g.fillRoundedRectangle (bp, 12.0f);
    g.setColour (Colour (0x1fffffff));
    g.drawRoundedRectangle (bp, 12.0f, 1.0f);
    if (tab == 0)
    {
        g.setColour (Pal::dimText);
        g.setFont (font (10.5f));
        g.drawText ("PATTERN", 410, 410, 70, 28, Justification::centredRight);
    }
    if (tab == 2)
    {
        g.setFont (font (12.5f));
        g.setColour (cyan);     g.drawText ("GROOVE", 40, 456, 120, 16, Justification::centredLeft);
        g.setColour (Pal::tone); g.drawText ("CRUSH", 190, 456, 120, 16, Justification::centredLeft);
        g.setColour (Pal::space); g.drawText ("SPACE", 600, 456, 120, 16, Justification::centredLeft);
        g.setColour (Pal::dimText);
        g.setFont (font (11.0f));
        g.drawText ("TIME", 604, 496, 90, 16, Justification::centred);
        g.setFont (font (11.0f, false));
        g.drawText ("Send steps to Crush or Space from the Sequence tab.", 40, 630, 600, 18, Justification::centredLeft);
        g.setColour (Colour (0x1fffffff));
        g.drawVerticalLine (170, 460, 620);
        g.drawVerticalLine (580, 460, 620);
    }

    // bottom bar: logo
    g.setFont (font (22.0f));
    g.setGradientFill (ColourGradient (cyan, 20, 0, pink, 200, 0, false));
    g.drawText ("CHOPBLOOM", 20, 676, 220, 32, Justification::centredLeft);
}

void EditorContent::resized()
{
    // top bar
    dragHandle.setBounds (20, 12, 190, 48);
    dragMenu.setBounds (214, 12, 30, 48);
    tempo.setBounds (256, 26, 110, 30);
    playBtn.setBounds (378, 12, 80, 48);
    randomBtn.setBounds (470, 10, 210, 30);
    rndSamples.setBounds (470, 44, 103, 18);
    rndSlices.setBounds (577, 44, 103, 18);
    guideBox.setBounds (712, 26, 124, 28);
    keyBox.setBounds (846, 26, 124, 28);
    songKey.setBounds (890, 6, 80, 18);
    pitchKnob.setBounds (984, 2, 76, 66);
    volume.setBounds (1080, 2, 76, 66);

    // stage
    stage.setBounds (20, 72, 1140, 330);
    const int kw = 72, kx = 790;
    gate.setBounds (kx, 310, kw, 86); nudge.setBounds (kx + kw, 310, kw, 86); chance.setBounds (kx + 2 * kw, 310, kw, 86);
    tight.setBounds (kx + 3 * kw, 310, kw, 86); randPitch.setBounds (kx + 4 * kw, 310, kw, 86);
    backBtn.setBounds (36, 84, 80, 26);
    loopTitle.setBounds (126, 84, 900, 26);
    loopMenuBtn.setBounds (1034, 84, 110, 26);
    wave.setBounds (36, 118, 1108, 236);
    modeBox.setBounds (96, 362, 140, 26);
    sens.setBounds (334, 362, 170, 26);
    count.setBounds (572, 362, 130, 26);
    gridBox.setBounds (748, 362, 90, 26);
    keyBtn.setBounds (852, 362, 116, 26);
    message.setBounds (40, 376, 700, 20);

    // tabs + sequence toolbar
    for (int i = 0; i < 3; ++i) tabBtns[i].setBounds (20 + i * 114, 410, 108, 28);
    prevRhythm.setBounds (486, 410, 28, 28);
    rhythmBox.setBounds (516, 410, 190, 28);
    nextRhythm.setBounds (708, 410, 28, 28);
    sparkle.setBounds (742, 410, 34, 28);
    rndClear.setBounds (782, 410, 104, 28);
    lockAll.setBounds (894, 410, 76, 28);
    unlockAll.setBounds (974, 410, 70, 28);
    lengthBox.setBounds (1050, 410, 110, 28);

    // bottom panel
    strip.setBounds (32, 454, 1116, 100);
    panel.setBounds (32, 562, 1116, 96);
    keys.setBounds (32, 456, 1116, 198);
    const int ky = 480, kh = 100, ew = 86;
    swing.setBounds (52, ky, ew, kh);
    bits.setBounds (190, ky, ew, kh); rate.setBounds (190 + ew, ky, ew, kh); tone.setBounds (190 + 2 * ew, ky, ew, kh);
    crushLevel.setBounds (190 + 3 * ew, ky, ew, kh);
    timeBox.setBounds (604, ky + 36, 90, 26);
    feedback.setBounds (704, ky, ew, kh); verb.setBounds (704 + ew, ky, ew, kh); spaceLevel.setBounds (704 + 2 * ew, ky, ew, kh);

    // bottom bar
    prevPreset.setBounds (250, 676, 30, 32);
    presetBtn.setBounds (284, 676, 260, 32);
    nextPreset.setBounds (548, 676, 30, 32);
    filterBox.setBounds (584, 676, 96, 32);
    savePreset.setBounds (690, 676, 64, 32);
    shareBtn.setBounds (760, 676, 70, 32);
    undoBtn.setBounds (850, 676, 64, 32);
    redoBtn.setBounds (918, 676, 64, 32);
    clearAllBtn.setBounds (1066, 676, 94, 32);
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
        if (juce::File (f).hasFileExtension ("wav;aif;aiff;flac;mp3;ogg;m4a;caf;cbshare")) return true;
    return false;
}

void ChopBloomEditor::filesDropped (const juce::StringArray& files, int x, int y)
{
    const float scale = (float) getWidth() / (float) baseW;
    int slot = content.slotAt ({ juce::roundToInt (x / scale), juce::roundToInt (y / scale) });
    for (auto& f : files)
    {
        const juce::File file (f);
        if (file.hasFileExtension ("cbshare")) { content.loadShare (file); return; }
        if (slot >= cb::maxLoops) break;
        if (file.existsAsFile()) content.loadInto (slot++, file);
    }
}
