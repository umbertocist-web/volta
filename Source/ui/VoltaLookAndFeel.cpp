#include "VoltaLookAndFeel.h"

namespace volta::ui
{
juce::Font font (float height, bool bold)
{
    return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain));
}

juce::Font condensed (float height)
{
    return juce::Font (juce::FontOptions (height, juce::Font::bold)).withHorizontalScale (0.85f).withExtraKerningFactor (0.08f);
}

void styleKnob (juce::Slider& s, KnobStyle style, juce::Colour ink, juce::Colour arc, juce::Colour track)
{
    s.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    s.setMouseDragSensitivity (180);
    s.setVelocityBasedMode (false);
    s.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
    s.setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    s.getProperties().set ("knobStyle", (int) style);
    s.getProperties().set ("ink", (juce::int64) ink.getARGB());
    s.getProperties().set ("arc", (juce::int64) arc.getARGB());
    s.getProperties().set ("track", (juce::int64) track.getARGB());
}

VoltaLookAndFeel::VoltaLookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, colours::bg);
    setColour (juce::TextButton::buttonColourId, colours::panel2);
    setColour (juce::TextButton::textColourOffId, colours::text);
    setColour (juce::TextButton::textColourOnId, colours::text);
    setColour (juce::PopupMenu::backgroundColourId, colours::panel);
    setColour (juce::PopupMenu::textColourId, colours::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, colours::accentBg);
    setColour (juce::AlertWindow::backgroundColourId, colours::panel);
    setColour (juce::AlertWindow::textColourId, colours::text);
}

void VoltaLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                         float startAngle, float endAngle, juce::Slider& s)
{
    const auto style = (KnobStyle) (int) s.getProperties().getWithDefault ("knobStyle", 0);
    const juce::Colour ink   ((juce::uint32) (juce::int64) s.getProperties().getWithDefault ("ink", (juce::int64) 0xffe8e6e1));
    const juce::Colour arc   ((juce::uint32) (juce::int64) s.getProperties().getWithDefault ("arc", (juce::int64) 0xfff5a524));
    const juce::Colour track ((juce::uint32) (juce::int64) s.getProperties().getWithDefault ("track", (juce::int64) 0xff2a2e36));

    auto area = juce::Rectangle<int> (x, y, w, h).toFloat();
    const bool withText = style != KnobStyle::small;
    const float textH = style == KnobStyle::amp ? 16.0f : 14.0f;

    // Etichetta sopra e valore (0-10) sotto
    if (withText)
    {
        g.setColour (ink);
        g.setFont (condensed (style == KnobStyle::amp ? 13.0f : 11.5f));
        g.drawText (s.getName().toUpperCase(), area.removeFromTop (textH), juce::Justification::centred);
        g.setFont (font (style == KnobStyle::amp ? 12.0f : 11.0f, true));
        g.drawText (juce::String (pos * 10.0f, 1), area.removeFromBottom (textH), juce::Justification::centred);
    }

    const float size = juce::jmin (area.getWidth(), area.getHeight()) - 2.0f;
    auto ring = area.withSizeKeepingCentre (size, size);
    const float angle = startAngle + pos * (endAngle - startAngle);

    // Arco colorato che mostra il livello (ampli e master)
    float knobInset = 0.0f;
    if (style != KnobStyle::pedal)
    {
        const float thickness = style == KnobStyle::amp ? 7.0f : 5.0f;
        auto arcArea = ring.reduced (thickness * 0.5f);
        juce::Path bgArc, valArc;
        bgArc.addCentredArc (arcArea.getCentreX(), arcArea.getCentreY(), arcArea.getWidth() / 2, arcArea.getHeight() / 2,
                             0.0f, startAngle, endAngle, true);
        valArc.addCentredArc (arcArea.getCentreX(), arcArea.getCentreY(), arcArea.getWidth() / 2, arcArea.getHeight() / 2,
                              0.0f, startAngle, angle, true);
        const juce::PathStrokeType stroke (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::butt);
        g.setColour (track);   g.strokePath (bgArc, stroke);
        g.setColour (arc);     g.strokePath (valArc, stroke);
        knobInset = thickness + 2.0f;
    }

    auto knob = ring.reduced (knobInset);
    const auto c = knob.getCentre();
    const float r = knob.getWidth() * 0.5f;

    // Ombra
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillEllipse (knob.translated (0.0f, r * 0.12f));

    // Corpo della manopola, con luce dall'alto a sinistra
    juce::ColourGradient body (juce::Colour (0xff5a5a5a), c.x - r * 0.35f, c.y - r * 0.45f,
                               juce::Colour (0xff0b0b0b), c.x + r * 0.5f, c.y + r * 0.7f, true);
    g.setGradientFill (body);
    g.fillEllipse (knob);

    // Cappello interno (solo sulle manopole grandi)
    if (style == KnobStyle::amp)
    {
        auto cap = knob.reduced (r * 0.18f);
        juce::ColourGradient capGrad (juce::Colour (0xff303030), cap.getX() + cap.getWidth() * 0.35f, cap.getY() + cap.getHeight() * 0.3f,
                                      juce::Colour (0xff060606), cap.getRight(), cap.getBottom(), true);
        g.setGradientFill (capGrad);
        g.fillEllipse (cap);
    }
    g.setColour (juce::Colours::white.withAlpha (0.15f));
    g.drawEllipse (knob.reduced (0.5f), 1.0f);

    // Indice bianco
    juce::Path pointer;
    const float pw = juce::jmax (2.0f, r * 0.1f);
    pointer.addRoundedRectangle (-pw * 0.5f, -r + r * 0.12f, pw, r * 0.5f, pw * 0.5f);
    g.setColour (juce::Colour (0xfff2f0ea));
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (c));

    if (s.hasKeyboardFocus (true))
    {
        g.setColour (colours::accent);
        g.drawEllipse (ring.reduced (-1.0f), 1.5f);
    }
}

void VoltaLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = b.getToggleState();
    const bool dashed = (bool) b.getProperties().getWithDefault ("dashed", false);

    g.setColour (on ? colours::accentBg : (dashed ? juce::Colours::transparentBlack : colours::panel2));
    g.fillRoundedRectangle (r, 9.0f);
    if (over || down)
    {
        g.setColour (juce::Colours::white.withAlpha (down ? 0.08f : 0.04f));
        g.fillRoundedRectangle (r, 9.0f);
    }

    g.setColour (on ? colours::accent : juce::Colour (dashed ? 0xff3a3f49 : 0xff2c3038));
    if (dashed)
    {
        juce::Path p; p.addRoundedRectangle (r, 9.0f);
        const float dashes[] = { 4.0f, 3.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (p, p, dashes, 2);
        g.fillPath (p);
    }
    else
    {
        g.drawRoundedRectangle (r, 9.0f, 1.0f);
    }
}

void VoltaLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    g.setFont (getTextButtonFont (b, b.getHeight()));
    g.setColour (b.isEnabled() ? colours::text : colours::muted);
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (10, 2), juce::Justification::centred, 2);
}
} // namespace volta::ui
