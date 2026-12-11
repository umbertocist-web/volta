#include "PluginEditor.h"

using namespace volta;
using namespace volta::ui;

VoltaEditor::VoltaEditor (VoltaProcessor& p)
    : AudioProcessorEditor (p), proc (p), ampPanel (p), cabPanel (p), board (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);

    for (int i = 0; i < (int) presetButtons.size(); ++i)
    {
        auto& b = presetButtons[(size_t) i];
        b.setButtonText (presets()[(size_t) i].name);
        b.onClick = [this, i] { proc.applyPreset (i); updatePresetButtons(); };
        content.addAndMakeVisible (b);
    }

    styleKnob (inputKnob, KnobStyle::small, colours::text);
    inputKnob.setName ("Input");
    inputKnob.setDoubleClickReturnValue (true, 0.0);
    inputAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, ids::input, inputKnob);
    content.addAndMakeVisible (inputKnob);

    styleKnob (masterKnob, KnobStyle::small, colours::text);
    masterKnob.setName ("Master");
    masterKnob.setDoubleClickReturnValue (true, 0.7);
    masterAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, ids::master, masterKnob);
    content.addAndMakeVisible (masterKnob);

    content.addAndMakeVisible (ampPanel);
    content.addAndMakeVisible (cabPanel);
    content.addAndMakeVisible (board);
    layoutContent();

    // Finestra ridimensionabile mantenendo le proporzioni; all'avvio si adatta allo schermo
    setResizable (true, true);
    setResizeLimits (designW / 2, designH / 2, designW * 2, designH * 2);
    getConstrainer()->setFixedAspectRatio ((double) designW / designH);
    float scale = 1.0f;
    if (auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
    {
        const auto area = display->userArea;
        scale = juce::jmin (1.0f, (float) (area.getWidth() - 40) / designW, (float) (area.getHeight() - 110) / designH);
    }
    setSize ((int) (designW * scale), (int) (designH * scale));

    updatePresetButtons();
    startTimerHz (30);
}

VoltaEditor::~VoltaEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void VoltaEditor::layoutContent()
{
    content.setBounds (0, 0, designW, designH);

    topBar   = { 16, 16, designW - 32, 64 };
    chainBar = { 16, 92, designW - 32, 44 };

    auto t = topBar.reduced (16, 10);
    t.removeFromLeft (150);                     // logo
    for (auto& b : presetButtons)
    {
        b.setBounds (t.removeFromLeft (132));
        t.removeFromLeft (6);
    }
    masterKnob.setBounds (t.removeFromRight (44).withSizeKeepingCentre (44, 44));
    t.removeFromRight (70);                     // scritta MASTER
    inputKnob.setBounds (t.removeFromRight (44).withSizeKeepingCentre (44, 44));
    t.removeFromRight (64);                     // scritta INPUT
    meterArea = t.removeFromRight (150).withSizeKeepingCentre (150, 30);

    ampPanel.setBounds (16, 150, 900, 386);
    cabPanel.setBounds (932, 150, designW - 32 - 916, 386);
    board.setBounds (16, 552, designW - 32, 302);
}

void VoltaEditor::resized()
{
    const float scale = juce::jmin ((float) getWidth() / designW, (float) getHeight() / designH);
    const float offX = ((float) getWidth() - designW * scale) * 0.5f;
    const float offY = ((float) getHeight() - designH * scale) * 0.5f;
    content.setTransform (juce::AffineTransform::scale (scale).translated (offX, offY));
}

void VoltaEditor::paint (juce::Graphics& g) { g.fillAll (colours::bg); }

void VoltaEditor::updatePresetButtons()
{
    for (int i = 0; i < (int) presetButtons.size(); ++i)
        presetButtons[(size_t) i].setToggleState (i == proc.activePreset.load(), juce::dontSendNotification);
}

void VoltaEditor::timerCallback()
{
    // I meter scendono dolcemente, salgono subito
    auto decay = [] (float current, float peak) { return juce::jmax (peak, current * 0.85f); };
    inLevel  = decay (inLevel,  proc.inputPeak.exchange (0.0f));
    outLevel = decay (outLevel, proc.outputPeak.exchange (0.0f));

    ampPanel.refresh();
    cabPanel.refresh();
    board.refresh();
    updatePresetButtons();
    content.repaint (topBar.getUnion (chainBar));
}

static void drawMeter (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& label, float level)
{
    g.setColour (colours::muted);
    g.setFont (condensed (11.0f));
    g.drawText (label, r.removeFromLeft (30), juce::Justification::centredLeft);
    const float db = juce::Decibels::gainToDecibels (level, -60.0f);
    const int lit = juce::roundToInt (juce::jmap (db, -48.0f, 0.0f, 0.0f, 12.0f));
    for (int i = 0; i < 12; ++i)
    {
        juce::Colour c (0xff262a31);
        if (i < lit) c = i < 8 ? juce::Colour (0xff3fb950) : (i < 10 ? colours::accent : juce::Colour (0xfff85149));
        g.setColour (c);
        g.fillRoundedRectangle ((float) r.getX() + (float) i * 10.0f, (float) r.getY(), 7.0f, (float) r.getHeight(), 1.5f);
    }
}

void VoltaEditor::paintContent (juce::Graphics& g)
{
    g.fillAll (colours::bg);

    // Barra superiore
    g.setColour (colours::panel);
    g.fillRoundedRectangle (topBar.toFloat(), 14.0f);
    g.setColour (colours::border);
    g.drawRoundedRectangle (topBar.toFloat().reduced (0.5f), 14.0f, 1.0f);

    auto logo = topBar.reduced (16, 0).removeFromLeft (150).toFloat();
    juce::Path wave;
    const float lx = logo.getX(), ly = logo.getCentreY();
    wave.startNewSubPath (lx, ly + 9); wave.lineTo (lx + 7, ly - 8); wave.lineTo (lx + 11, ly + 3);
    wave.lineTo (lx + 15, ly - 4); wave.lineTo (lx + 22, ly + 9);
    g.setColour (colours::accent);
    g.strokePath (wave, juce::PathStrokeType (2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (colours::text);
    g.setFont (condensed (26.0f).withExtraKerningFactor (0.2f));
    g.drawText ("VOLTA", logo.withTrimmedLeft (32), juce::Justification::centredLeft);

    auto meters = meterArea;
    drawMeter (g, meters.removeFromTop (12), "IN", inLevel);
    meters.removeFromTop (6);
    drawMeter (g, meters, "OUT", outLevel);

    g.setColour (colours::muted);
    g.setFont (condensed (12.0f));
    g.drawText ("INPUT",  inputKnob.getBounds().translated (-60, 0).withWidth (56), juce::Justification::centredRight);
    g.drawText ("MASTER", masterKnob.getBounds().translated (-66, 0).withWidth (62), juce::Justification::centredRight);

    // Catena del segnale
    g.setColour (colours::panel);
    g.fillRoundedRectangle (chainBar.toFloat(), 14.0f);
    g.setColour (colours::border);
    g.drawRoundedRectangle (chainBar.toFloat().reduced (0.5f), 14.0f, 1.0f);

    auto row = chainBar.reduced (16, 9);
    g.setColour (colours::muted);
    g.setFont (condensed (12.0f));
    g.drawText ("CATENA", row.removeFromLeft (64), juce::Justification::centredLeft);

    struct Chip { juce::String name; juce::Colour bg, fg, bd; };
    std::vector<Chip> chips;
    chips.push_back ({ "IN", colours::panel2, colours::muted, colours::border2 });
    const bool ampOn = proc.apvts.getRawParameterValue (ids::ampOn)->load() > 0.5f;
    const int ampIndex = (int) proc.apvts.getRawParameterValue (ids::ampSelect)->load();
    const int cabIndex = (int) proc.apvts.getRawParameterValue (ids::cabSelect)->load();
    for (auto s : proc.getOrder())
    {
        if (s == Amp)
        {
            chips.push_back ({ juce::String (amps()[(size_t) ampIndex].name).toUpperCase(),
                               ampOn ? colours::accent : juce::Colour (0xff22262e),
                               ampOn ? juce::Colour (0xff1a1408) : juce::Colour (0xff8a8e97), colours::accent });
            chips.push_back ({ juce::String ("CAB ") + cabs()[(size_t) cabIndex].name, juce::Colour (0xff22262e),
                               colours::text, juce::Colour (0xff5b606b) });
        }
        else
        {
            const auto& info = pedals()[(size_t) s];
            const bool on = proc.apvts.getRawParameterValue (pid (info.id, "on"))->load() > 0.5f;
            chips.push_back ({ juce::String (info.name).toUpperCase(),
                               on ? juce::Colour (0xff22262e) : juce::Colours::transparentBlack,
                               on ? colours::text : juce::Colour (0xff8a8e97),
                               on ? juce::Colour (info.colour) : colours::border2 });
        }
    }
    chips.push_back ({ "OUT", colours::panel2, colours::muted, colours::border2 });

    const auto chipFont = condensed (13.0f);
    float x = (float) row.getX();
    for (size_t i = 0; i < chips.size(); ++i)
    {
        const auto& c = chips[i];
        const float w = juce::GlyphArrangement::getStringWidth (chipFont, c.name) + 20.0f;
        juce::Rectangle<float> r (x, (float) row.getY(), w, (float) row.getHeight());
        g.setColour (c.bg);  g.fillRoundedRectangle (r, 7.0f);
        g.setColour (c.bd);  g.drawRoundedRectangle (r.reduced (0.5f), 7.0f, 1.0f);
        g.setColour (c.fg);  g.setFont (chipFont); g.drawText (c.name, r, juce::Justification::centred);
        x += w + 6.0f;
        if (i + 1 < chips.size())
        {
            juce::Path arrow;
            const float cy = r.getCentreY();
            arrow.startNewSubPath (x, cy); arrow.lineTo (x + 11, cy);
            arrow.startNewSubPath (x + 7, cy - 4); arrow.lineTo (x + 11, cy); arrow.lineTo (x + 7, cy + 4);
            g.setColour (juce::Colour (0xff5b606b));
            g.strokePath (arrow, juce::PathStrokeType (1.5f));
            x += 18.0f;
        }
    }
}
