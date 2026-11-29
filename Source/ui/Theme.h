#pragma once
// Synthinking - estética "neural HUD": fondo casi negro, neón cian/magenta/violeta.

#include <juce_gui_basics/juce_gui_basics.h>

namespace synthinking::theme
{
inline const juce::Colour bg0       { 0xff04060c };
inline const juce::Colour bg1       { 0xff0a0f1e };
inline const juce::Colour panel     { 0xc00c1326 };
inline const juce::Colour line      { 0xff1b2a4c };
inline const juce::Colour cyan      { 0xff00e5ff };
inline const juce::Colour magenta   { 0xffff2bd6 };
inline const juce::Colour violet    { 0xff7b5cff };
inline const juce::Colour text      { 0xffd4ecff };
inline const juce::Colour dim       { 0xff6a7fa8 };
inline const juce::Colour danger    { 0xffff4d6d };
inline const juce::Colour ok        { 0xff3dffa8 };

inline juce::Font mono (float size, bool bold = false)
{
    return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), size,
                                          bold ? juce::Font::bold : juce::Font::plain));
}
inline juce::Font sans (float size, bool bold = false)
{
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
}

/** Panel HUD: fondo translúcido, borde fino y esquinas en corchete con brillo. */
inline void drawHudPanel (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title, juce::Colour accent = cyan)
{
    g.setColour (panel);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (line);
    g.drawRoundedRectangle (r, 6.0f, 1.0f);

    const float c = 12.0f;
    juce::Path brackets;
    brackets.startNewSubPath (r.getX(), r.getY() + c); brackets.lineTo (r.getX(), r.getY()); brackets.lineTo (r.getX() + c, r.getY());
    brackets.startNewSubPath (r.getRight() - c, r.getY()); brackets.lineTo (r.getRight(), r.getY()); brackets.lineTo (r.getRight(), r.getY() + c);
    brackets.startNewSubPath (r.getX(), r.getBottom() - c); brackets.lineTo (r.getX(), r.getBottom()); brackets.lineTo (r.getX() + c, r.getBottom());
    brackets.startNewSubPath (r.getRight() - c, r.getBottom()); brackets.lineTo (r.getRight(), r.getBottom()); brackets.lineTo (r.getRight(), r.getBottom() - c);
    g.setColour (accent.withAlpha (0.25f));
    g.strokePath (brackets, juce::PathStrokeType (4.0f));
    g.setColour (accent.withAlpha (0.9f));
    g.strokePath (brackets, juce::PathStrokeType (1.5f));

    if (title.isNotEmpty())
    {
        g.setFont (mono (11.0f, true));
        g.setColour (accent.withAlpha (0.9f));
        g.drawText ("// " + title.toUpperCase(), r.reduced (14, 6).removeFromTop (16), juce::Justification::centredLeft);
        g.setColour (accent.withAlpha (0.15f));
        g.fillRect (r.getX() + 14, r.getY() + 24, r.getWidth() - 28, 1.0f);
    }
}

class NeonLookAndFeel : public juce::LookAndFeel_V4
{
public:
    NeonLookAndFeel()
    {
        setColour (juce::ResizableWindow::backgroundColourId, bg0);
        setColour (juce::Label::textColourId, text);
        setColour (juce::Slider::textBoxTextColourId, cyan);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::ComboBox::backgroundColourId, bg1);
        setColour (juce::ComboBox::textColourId, text);
        setColour (juce::ComboBox::outlineColourId, line);
        setColour (juce::ComboBox::arrowColourId, cyan);
        setColour (juce::PopupMenu::backgroundColourId, bg1);
        setColour (juce::PopupMenu::textColourId, text);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, cyan.withAlpha (0.2f));
        setColour (juce::PopupMenu::highlightedTextColourId, cyan);
        setColour (juce::TextEditor::backgroundColourId, bg1);
        setColour (juce::TextEditor::textColourId, text);
        setColour (juce::TextEditor::outlineColourId, line);
        setColour (juce::TextEditor::focusedOutlineColourId, cyan.withAlpha (0.7f));
        setColour (juce::TextEditor::highlightColourId, cyan.withAlpha (0.3f));
        setColour (juce::CaretComponent::caretColourId, cyan);
        setColour (juce::TextButton::buttonColourId, bg1);
        setColour (juce::TextButton::buttonOnColourId, cyan.withAlpha (0.25f));
        setColour (juce::TextButton::textColourOffId, text);
        setColour (juce::TextButton::textColourOnId, cyan);
        setColour (juce::ScrollBar::thumbColourId, cyan.withAlpha (0.35f));
        setColour (juce::TooltipWindow::backgroundColourId, bg1);
        setColour (juce::TooltipWindow::textColourId, text);
        setColour (juce::TooltipWindow::outlineColourId, cyan.withAlpha (0.5f));
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float start, float end, juce::Slider& s) override
    {
        auto b = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (4.0f);
        const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
        const auto c = b.getCentre();
        const float angle = start + pos * (end - start);
        const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
        const float from = bipolar ? (start + end) * 0.5f : start;
        const bool hover = s.isMouseOverOrDragging();

        // pista
        juce::Path track;
        track.addCentredArc (c.x, c.y, r - 3, r - 3, 0, start, end, true);
        g.setColour (line);
        g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // ticks
        g.setColour (dim.withAlpha (0.35f));
        for (int i = 0; i <= 10; ++i)
        {
            const float a = start + (end - start) * (float) i / 10.0f;
            const auto p1 = c.getPointOnCircumference (r + 1.0f, a), p2 = c.getPointOnCircumference (r + 3.5f, a);
            g.drawLine ({ p1, p2 }, 1.0f);
        }

        // valor con brillo
        if (std::abs (angle - from) > 0.001f)
        {
            juce::Path value;
            value.addCentredArc (c.x, c.y, r - 3, r - 3, 0, juce::jmin (from, angle), juce::jmax (from, angle), true);
            juce::ColourGradient grad (cyan, c.x - r, c.y, magenta, c.x + r, c.y, false);
            g.setGradientFill (grad);
            g.setOpacity (hover ? 0.35f : 0.22f);
            g.strokePath (value, juce::PathStrokeType (9.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setOpacity (1.0f);
            g.strokePath (value, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // cuerpo
        const float ir = r * 0.68f;
        juce::ColourGradient body (bg1.brighter (0.25f), c.x, c.y - ir, bg0, c.x, c.y + ir, false);
        g.setGradientFill (body);
        g.fillEllipse (c.x - ir, c.y - ir, ir * 2, ir * 2);
        g.setColour (cyan.withAlpha (hover ? 0.6f : 0.25f));
        g.drawEllipse (c.x - ir, c.y - ir, ir * 2, ir * 2, 1.0f);

        // indicador
        const auto tip = c.getPointOnCircumference (ir * 0.82f, angle);
        const auto base = c.getPointOnCircumference (ir * 0.35f, angle);
        g.setColour (cyan.withAlpha (0.35f));
        g.drawLine ({ base, tip }, 5.0f);
        g.setColour (juce::Colours::white);
        g.drawLine ({ base, tip }, 1.8f);
    }

    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
    {
        auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
        g.setColour (bg1);
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (box.isMouseOver (true) ? cyan.withAlpha (0.8f) : line.brighter (0.3f));
        g.drawRoundedRectangle (r, 4.0f, 1.0f);
        juce::Path arrow;
        const float ax = (float) w - 14.0f, ay = (float) h * 0.5f;
        arrow.addTriangle (ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
        g.setColour (cyan);
        g.fillPath (arrow);
    }

    juce::Font getComboBoxFont (juce::ComboBox&) override { return mono (12.0f); }
    juce::Font getPopupMenuFont() override { return mono (13.0f); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return mono (11.5f, true); }
    juce::Font getLabelFont (juce::Label& l) override { return l.getFont(); }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (6, 1, box.getWidth() - 24, box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        const bool on = b.getToggleState();
        g.setColour (on ? cyan.withAlpha (0.18f) : bg1);
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (on ? cyan : (over ? cyan.withAlpha (0.7f) : line.brighter (0.3f)));
        g.drawRoundedRectangle (r, 4.0f, down ? 2.0f : 1.0f);
    }

    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool) override
    {
        auto r = b.getLocalBounds().toFloat();
        auto pill = juce::Rectangle<float> (34, 18).withCentre (r.getCentre());
        const bool on = b.getToggleState();
        g.setColour (on ? cyan.withAlpha (0.25f) : bg1);
        g.fillRoundedRectangle (pill, 9.0f);
        g.setColour (on ? cyan : (over ? cyan.withAlpha (0.6f) : line.brighter (0.4f)));
        g.drawRoundedRectangle (pill, 9.0f, 1.2f);
        const float kx = on ? pill.getRight() - 16 : pill.getX() + 2;
        if (on)
        {
            g.setColour (cyan.withAlpha (0.3f));
            g.fillEllipse (kx - 3, pill.getY() - 1, 20, 20);
        }
        g.setColour (on ? cyan : dim);
        g.fillEllipse (kx, pill.getY() + 2, 14, 14);
    }

    void drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int w, int h, bool vertical,
                        int thumbStart, int thumbSize, bool over, bool) override
    {
        auto thumb = vertical ? juce::Rectangle<int> (x + w / 2 - 2, thumbStart, 4, thumbSize)
                              : juce::Rectangle<int> (thumbStart, y + h / 2 - 2, thumbSize, 4);
        g.setColour (cyan.withAlpha (over ? 0.6f : 0.3f));
        g.fillRoundedRectangle (thumb.toFloat(), 2.0f);
    }
};
} // namespace synthinking::theme
