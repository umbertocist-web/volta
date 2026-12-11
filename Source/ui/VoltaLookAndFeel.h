#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// Colori e stile grafico di Volta (gli stessi del mockup).
// In una fase successiva le manopole disegnate qui verranno sostituite da foto realistiche.
namespace volta::ui
{
namespace colours
{
    const juce::Colour bg       { 0xff0c0d10 };
    const juce::Colour panel    { 0xff15171c };
    const juce::Colour panel2   { 0xff0e0f12 };
    const juce::Colour border   { 0xff23262d };
    const juce::Colour border2  { 0xff2c3038 };
    const juce::Colour text     { 0xffe8e6e1 };
    const juce::Colour muted    { 0xff9a9da6 };
    const juce::Colour accent   { 0xfff5a524 };
    const juce::Colour accentBg { 0xff2a2416 };
}

juce::Font font (float height, bool bold = false);
juce::Font condensed (float height);   // titoli in maiuscolo con lettere spaziate

// Stile delle manopole: si imposta con slider.getProperties().set ("knobStyle", ...)
enum class KnobStyle { amp, pedal, small };
void styleKnob (juce::Slider& s, KnobStyle style, juce::Colour ink, juce::Colour arc = colours::accent,
                juce::Colour track = juce::Colour (0xff2a2e36));

class VoltaLookAndFeel : public juce::LookAndFeel_V4
{
public:
    VoltaLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return font (14.0f); }
};
} // namespace volta::ui
