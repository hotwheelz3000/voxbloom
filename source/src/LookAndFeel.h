// BeatBloom - custom look and feel
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace vbui
{
namespace Pal
{
    const juce::Colour bgTop    { 0xff1b0f3a };
    const juce::Colour bgBottom { 0xff0a0b22 };
    const juce::Colour panel    { 0xd0140d2c };
    const juce::Colour track    { 0xff0d0820 };
    const juce::Colour text     { 0xfff4efff };
    const juce::Colour dimText  { 0xffa99cc9 };
    const juce::Colour tone     { 0xffff8a3d };
    const juce::Colour dynamics { 0xffff3da5 };
    const juce::Colour width    { 0xffb6ff3d };
    const juce::Colour space    { 0xff3dd9ff };
    const juce::Colour output   { 0xff9b7bff };
}

inline juce::Font font (float size, bool bold = true)
{
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
}

inline juce::Colour accentOf (const juce::Component& c, juce::Colour fallback = Pal::output)
{
    const auto v = c.getProperties()["accent"];
    return v.isVoid() ? fallback : juce::Colour ((juce::uint32) (juce::int64) v);
}

class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    LookAndFeel()
    {
        using namespace juce;
        setColour (Slider::textBoxTextColourId, Pal::text);
        setColour (Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (Slider::textBoxBackgroundColourId, Colour (0x66000000));
        setColour (Slider::textBoxHighlightColourId, Pal::output.withAlpha (0.5f));
        setColour (Label::textColourId, Pal::text);
        setColour (ComboBox::textColourId, Pal::text);
        setColour (ComboBox::backgroundColourId, Colour (0xff1d1540));
        setColour (ComboBox::outlineColourId, Colour (0x33ffffff));
        setColour (ComboBox::arrowColourId, Pal::text);
        setColour (PopupMenu::backgroundColourId, Colour (0xff160f33));
        setColour (PopupMenu::textColourId, Pal::text);
        setColour (PopupMenu::highlightedBackgroundColourId, Pal::dynamics.withAlpha (0.55f));
        setColour (PopupMenu::highlightedTextColourId, juce::Colours::white);
        setColour (PopupMenu::headerTextColourId, Pal::space);
        setColour (TextButton::buttonColourId, Colour (0xff1d1540));
        setColour (TextButton::buttonOnColourId, Pal::dynamics);
        setColour (TextButton::textColourOffId, Pal::text);
        setColour (TextButton::textColourOnId, juce::Colours::white);
        setColour (TooltipWindow::backgroundColourId, Colour (0xf0120a2a));
        setColour (TooltipWindow::textColourId, Pal::text);
        setColour (TooltipWindow::outlineColourId, Pal::space);
        setColour (AlertWindow::backgroundColourId, Colour (0xff160f33));
        setColour (AlertWindow::textColourId, Pal::text);
        setColour (TextEditor::backgroundColourId, Colour (0xff0d0820));
        setColour (TextEditor::textColourId, Pal::text);
        setColour (TextEditor::outlineColourId, Colour (0x55ffffff));
        setColour (TextEditor::focusedOutlineColourId, Pal::space);
    }

    void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float sliderPos, float minPos, float maxPos,
                           juce::Slider::SliderStyle style, juce::Slider& s) override
    {
        using namespace juce;
        if (style != Slider::LinearVertical)
        {
            LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, sliderPos, minPos, maxPos, style, s);
            return;
        }
        const auto accent = accentOf (s);
        const float cx = x + w * 0.5f;
        const float top = (float) y + 6.0f, bottom = (float) (y + h) - 6.0f;

        // tick marks
        g.setColour (Pal::dimText.withAlpha (0.35f));
        for (int i = 0; i <= 10; ++i)
        {
            const float ty = jmap ((float) i, 0.0f, 10.0f, bottom, top);
            const float len = (i % 5 == 0) ? 9.0f : 5.0f;
            g.fillRect (cx - 22.0f - len, ty - 0.5f, len, 1.0f);
            g.fillRect (cx + 22.0f, ty - 0.5f, len, 1.0f);
        }

        // track
        Rectangle<float> track (cx - 5.0f, top, 10.0f, bottom - top);
        g.setColour (Pal::track);
        g.fillRoundedRectangle (track, 5.0f);
        g.setColour (Colour (0x22ffffff));
        g.drawRoundedRectangle (track, 5.0f, 1.0f);

        // fill (bipolar sliders fill from centre)
        const bool bipolar = (bool) s.getProperties()["bipolar"];
        const float from = bipolar ? (top + bottom) * 0.5f : bottom;
        auto fill = Rectangle<float>::leftTopRightBottom (cx - 5.0f, jmin (from, sliderPos), cx + 5.0f, jmax (from, sliderPos));
        if (fill.getHeight() > 0.5f)
        {
            ColourGradient grad (accent.brighter (0.5f), cx, top, accent.darker (0.3f), cx, bottom, false);
            g.setColour (accent.withAlpha (0.18f));
            g.fillRoundedRectangle (fill.expanded (5.0f, 2.0f), 8.0f);
            g.setGradientFill (grad);
            g.fillRoundedRectangle (fill, 5.0f);
        }

        // thumb
        Rectangle<float> thumb (cx - 19.0f, sliderPos - 9.0f, 38.0f, 18.0f);
        g.setColour (Colour (0x66000000));
        g.fillRoundedRectangle (thumb.translated (0, 2.0f), 6.0f);
        ColourGradient tg (Colour (0xfffdfbff), cx, thumb.getY(), Colour (0xffc9bfe6), cx, thumb.getBottom(), false);
        g.setGradientFill (tg);
        g.fillRoundedRectangle (thumb, 6.0f);
        g.setColour (accent);
        g.fillRoundedRectangle (thumb.withSizeKeepingCentre (26.0f, 3.0f), 1.5f);
        if (s.isMouseOverOrDragging())
        {
            g.setColour (accent.withAlpha (0.8f));
            g.drawRoundedRectangle (thumb.expanded (1.5f), 7.0f, 1.5f);
        }
    }

    juce::Label* createSliderTextBox (juce::Slider& s) override
    {
        auto* l = LookAndFeel_V4::createSliderTextBox (s);
        l->setFont (font (13.0f));
        l->setJustificationType (juce::Justification::centred);
        return l;
    }

    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
    {
        using namespace juce;
        const auto accent = accentOf (box, Pal::space);
        Rectangle<float> r (0.5f, 0.5f, (float) w - 1.0f, (float) h - 1.0f);
        g.setColour (Colour (0xff1d1540));
        g.fillRoundedRectangle (r, h * 0.5f);
        g.setColour (accent.withAlpha (box.isMouseOver() ? 0.95f : 0.55f));
        g.drawRoundedRectangle (r, h * 0.5f, 1.3f);
        Path arrow;
        const float ax = (float) w - 14.0f, ay = h * 0.5f;
        arrow.addTriangle (ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
        g.setColour (accent);
        g.fillPath (arrow);
    }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (8, 0, box.getWidth() - 24, box.getHeight());
        label.setFont (font (12.5f));
        label.setJustificationType (juce::Justification::centred);
    }

    juce::Font getComboBoxFont (juce::ComboBox&) override { return font (12.5f); }
    juce::Font getPopupMenuFont() override { return font (14.0f, false); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return font (13.0f); }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
    {
        using namespace juce;
        auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        const auto accent = accentOf (b, Pal::dynamics);
        const bool on = b.getToggleState();
        if (on)
        {
            g.setGradientFill (ColourGradient (accent.brighter (0.3f), r.getX(), r.getY(), accent.darker (0.2f), r.getRight(), r.getBottom(), false));
            g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        }
        else
        {
            g.setColour (Colour (0xff1d1540).brighter (down ? 0.3f : over ? 0.15f : 0.0f));
            g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
            g.setColour (accent.withAlpha (over ? 0.9f : 0.5f));
            g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.2f);
        }
    }

    juce::Rectangle<int> getTooltipBounds (const juce::String& text, juce::Point<int> pos, juce::Rectangle<int> parent) override
    {
        juce::AttributedString s; s.append (text, font (13.0f, false), Pal::text);
        juce::TextLayout tl; tl.createLayoutWithBalancedLineLengths (s, 260.0f);
        const int w = (int) tl.getWidth() + 22, h = (int) tl.getHeight() + 16;
        return juce::Rectangle<int> (pos.x > parent.getCentreX() ? pos.x - (w + 12) : pos.x + 18,
                                     pos.y > parent.getCentreY() ? pos.y - (h + 8) : pos.y + 18, w, h).constrainedWithin (parent);
    }

    void drawTooltip (juce::Graphics& g, const juce::String& text, int w, int h) override
    {
        juce::Rectangle<float> r (0, 0, (float) w, (float) h);
        g.setColour (findColour (juce::TooltipWindow::backgroundColourId));
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (Pal::space.withAlpha (0.8f));
        g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);
        juce::AttributedString s; s.append (text, font (13.0f, false), Pal::text);
        s.setJustification (juce::Justification::centredLeft);
        juce::TextLayout tl; tl.createLayoutWithBalancedLineLengths (s, 260.0f);
        tl.draw (g, r.reduced (11.0f, 8.0f));
    }
};
} // namespace vbui
