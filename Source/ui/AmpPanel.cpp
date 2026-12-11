#include "AmpPanel.h"

namespace volta::ui
{
using APVTS = juce::AudioProcessorValueTreeState;

//==============================================================================
AmpPanel::AmpPanel (VoltaProcessor& p) : proc (p)
{
    for (int i = 0; i < 2; ++i)
    {
        auto& b = ampButtons[(size_t) i];
        b.setButtonText (juce::String (amps()[(size_t) i].name) + "   " + amps()[(size_t) i].sub);
        b.onClick = [this, i]
        {
            if (auto* param = proc.apvts.getParameter (ids::ampSelect))
                param->setValueNotifyingHost (param->convertTo0to1 ((float) i));
            proc.activePreset = -1;
        };
        addAndMakeVisible (b);
    }

    for (size_t i = 0; i < knobs.size(); ++i)
    {
        knobs[i].setName (ampKnobs()[i].label);
        addAndMakeVisible (knobs[i]);
    }

    power.setClickingTogglesState (true);
    power.setButtonText ("ON");
    powerAttachment = std::make_unique<APVTS::ButtonAttachment> (proc.apvts, ids::ampOn, power);
    addAndMakeVisible (power);

    loadModel.setButtonText ("Carica profilo .nam");
    loadModel.getProperties().set ("dashed", true);
    loadModel.onClick = [this] { chooseModel(); };
    addAndMakeVisible (loadModel);

    clearModel.setButtonText ("Rimuovi");
    clearModel.onClick = [this]
    {
        proc.clearAmpModel (currentAmp);
        currentAmp = -1;   // forza l'aggiornamento
        refresh();
    };
    addAndMakeVisible (clearModel);

    modelLabel.setFont (font (13.0f));
    modelLabel.setColour (juce::Label::textColourId, colours::muted);
    modelLabel.setJustificationType (juce::Justification::centredRight);
    modelLabel.setMinimumHorizontalScale (1.0f);
    addAndMakeVisible (modelLabel);

    refresh();
}

void AmpPanel::attachToAmp (int index)
{
    const auto& info = amps()[(size_t) index];
    for (size_t i = 0; i < knobs.size(); ++i)
    {
        knobAttachments[i].reset();
        styleKnob (knobs[i], KnobStyle::amp, juce::Colour (info.ink), juce::Colour (info.arc), juce::Colours::black.withAlpha (0.15f));
        knobs[i].setDoubleClickReturnValue (true, ampKnobs()[i].def);
        knobAttachments[i] = std::make_unique<APVTS::SliderAttachment> (proc.apvts, pid (info.id, ampKnobs()[i].id), knobs[i]);
    }
}

void AmpPanel::refresh()
{
    const int sel = (int) proc.apvts.getRawParameterValue (ids::ampSelect)->load();
    const bool on = proc.apvts.getRawParameterValue (ids::ampOn)->load() > 0.5f;

    if (sel != currentAmp)
    {
        currentAmp = sel;
        attachToAmp (sel);
        for (int i = 0; i < 2; ++i)
            ampButtons[(size_t) i].setToggleState (i == sel, juce::dontSendNotification);

        const auto f = proc.getAmpModelFile (sel);
        juce::String text = f == juce::File() ? "Ampli interno (nessun profilo caricato)"
                                              : "Profilo: " + f.getFileNameWithoutExtension();
        const double modelRate = proc.getAmpModelRate (sel);
        if (f != juce::File() && modelRate > 0 && std::abs (modelRate - proc.getCurrentRate()) > 1.0)
            text << "  (profilo a " << juce::String (modelRate / 1000.0, 1) << " kHz: imposta la scheda audio a questa frequenza)";
        modelLabel.setText (text, juce::dontSendNotification);
        clearModel.setVisible (f != juce::File());
        resized();
        repaint();
    }
    if (on != ampOn)
    {
        ampOn = on;
        power.setButtonText (on ? "ON" : "OFF");
        for (auto& k : knobs) k.setAlpha (on ? 1.0f : 0.6f);
        repaint();
    }
}

void AmpPanel::chooseModel()
{
    chooser = std::make_unique<juce::FileChooser> ("Scegli un profilo NAM", juce::File(), "*.nam");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
    {
        const auto file = fc.getResult();
        if (file == juce::File()) return;
        const auto error = proc.loadAmpModel (currentAmp, file);
        if (error.isNotEmpty())
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Volta", error);
        currentAmp = -1;
        refresh();
    });
}

juce::Rectangle<int> AmpPanel::comboArea() const { return getLocalBounds().withTrimmedTop (52); }
juce::Rectangle<int> AmpPanel::panelArea() const { return comboArea().reduced (16).removeFromTop (150); }

void AmpPanel::resized()
{
    auto top = getLocalBounds().removeFromTop (40);
    for (auto& b : ampButtons)
    {
        b.setBounds (top.removeFromLeft (250));
        top.removeFromLeft (8);
    }
    loadModel.setBounds (top.removeFromRight (170));
    top.removeFromRight (6);
    if (clearModel.isVisible())
    {
        clearModel.setBounds (top.removeFromRight (84));
        top.removeFromRight (8);
    }
    modelLabel.setBounds (top);

    auto panel = panelArea().reduced (18, 12);
    panel.removeFromLeft (150);                       // nome dell'ampli
    auto powerCol = panel.removeFromRight (76);
    power.setBounds (powerCol.withSizeKeepingCentre (64, 40).translated (0, 22));
    const int w = panel.getWidth() / (int) knobs.size();
    for (auto& k : knobs)
        k.setBounds (panel.removeFromLeft (w).withSizeKeepingCentre (juce::jmin (w, 84), 120));
}

static void drawGrille (juce::Graphics& g, juce::Rectangle<float> r, int amp)
{
    juce::Graphics::ScopedSaveState s (g);
    juce::Path clip; clip.addRoundedRectangle (r, 8.0f);
    g.reduceClipRegion (clip);

    if (amp == 0)
    {
        // Tela argentata
        g.setColour (juce::Colour (0xff9d9b95)); g.fillRect (r);
        g.setColour (juce::Colour (0xffc8c6bf));
        for (float d = -r.getHeight(); d < r.getWidth(); d += 4.0f)
            g.drawLine (r.getX() + d, r.getBottom(), r.getX() + d + r.getHeight(), r.getY(), 1.6f);
    }
    else
    {
        // Tela scura intrecciata
        g.setColour (juce::Colour (0xff1c1b18)); g.fillRect (r);
        g.setColour (juce::Colour (0xff2e2c27));
        for (float d = -r.getHeight(); d < r.getWidth(); d += 6.0f)
            g.drawLine (r.getX() + d, r.getBottom(), r.getX() + d + r.getHeight(), r.getY(), 2.4f);
        g.setColour (juce::Colours::white.withAlpha (0.04f));
        for (float d = 0; d < r.getWidth() + r.getHeight(); d += 6.0f)
            g.drawLine (r.getX() + d, r.getBottom(), r.getX() + d - r.getHeight(), r.getY(), 2.0f);
    }

    // Gli altoparlanti si intravedono dietro la tela
    for (float cx : { r.getX() + r.getWidth() * 0.27f, r.getRight() - r.getWidth() * 0.27f })
    {
        const float rad = r.getHeight() * 0.42f;
        juce::ColourGradient sp (juce::Colours::black.withAlpha (0.35f), cx, r.getCentreY(),
                                 juce::Colours::transparentBlack, cx + rad, r.getCentreY(), true);
        g.setGradientFill (sp);
        g.fillEllipse (cx - rad, r.getCentreY() - rad, rad * 2, rad * 2);
    }

    // Ombra interna
    juce::ColourGradient vignette (juce::Colours::transparentBlack, r.getCentreX(), r.getCentreY(),
                                   juce::Colours::black.withAlpha (0.55f), r.getX(), r.getY(), true);
    g.setGradientFill (vignette);
    g.fillRect (r);

    // Logo
    g.setFont (condensed (34.0f).italicised());
    g.setColour (amp == 0 ? juce::Colour (0xff141414) : juce::Colour (0xffe2c268));
    g.drawText ("VOLTA", r.reduced (28, 18).removeFromTop (40), juce::Justification::topLeft);
}

void AmpPanel::paint (juce::Graphics& g)
{
    if (currentAmp < 0) return;
    const auto& info = amps()[(size_t) currentAmp];
    auto combo = comboArea().toFloat();

    // Bagliore caldo delle valvole quando l'ampli è acceso
    if (ampOn)
    {
        juce::DropShadow (colours::accent.withAlpha (0.12f), 60, {}).drawForRectangle (g, comboArea());
    }
    juce::DropShadow (juce::Colours::black.withAlpha (0.6f), 30, { 0, 18 }).drawForRectangle (g, comboArea());

    // Tolex
    g.setColour (juce::Colour (0xff141414));
    g.fillRoundedRectangle (combo, 18.0f);
    g.setColour (juce::Colours::white.withAlpha (0.035f));
    for (float yy = combo.getY() + 2; yy < combo.getBottom() - 2; yy += 3.0f)
        g.drawHorizontalLine ((int) yy, combo.getX() + 6, combo.getRight() - 6);

    // Pannello comandi
    auto panel = panelArea().toFloat();
    juce::ColourGradient pg (juce::Colour (info.panel).brighter (0.15f), panel.getX(), panel.getY(),
                             juce::Colour (info.panel).darker (0.15f), panel.getX(), panel.getBottom(), false);
    g.setGradientFill (pg);
    g.fillRoundedRectangle (panel, 8.0f);
    g.setColour (juce::Colours::white.withAlpha (0.45f));
    g.drawHorizontalLine ((int) panel.getY() + 1, panel.getX() + 6, panel.getRight() - 6);

    auto inner = panel.reduced (18, 12);
    auto brand = inner.removeFromLeft (150);
    g.setColour (juce::Colour (info.ink));
    g.setFont (condensed (32.0f));
    g.drawText (juce::String (info.name).toUpperCase(), brand.removeFromTop (brand.getHeight() * 0.55f), juce::Justification::bottomLeft);
    g.setColour (juce::Colour (info.ink2));
    g.setFont (font (12.0f));
    g.drawText (info.sub, brand.removeFromTop (20), juce::Justification::topLeft);

    // Spia di accensione
    auto powerCol = inner.removeFromRight (76);
    auto jewel = juce::Rectangle<float> (24, 24).withCentre ({ powerCol.getCentreX(), powerCol.getCentreY() - 24 });
    if (ampOn)
    {
        juce::ColourGradient glow (juce::Colour (0xffff4d2e).withAlpha (0.7f), jewel.getCentreX(), jewel.getCentreY(),
                                   juce::Colours::transparentBlack, jewel.getCentreX() + 26, jewel.getCentreY(), true);
        g.setGradientFill (glow);
        g.fillEllipse (jewel.expanded (16));
    }
    g.setColour (ampOn ? juce::Colour (0xffff4d2e) : juce::Colour (0xff4a1c14));
    g.fillEllipse (jewel);
    g.setColour (juce::Colours::black.withAlpha (0.4f));
    g.drawEllipse (jewel, 2.0f);

    if (! ampOn)
    {
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRoundedRectangle (panel, 8.0f);
    }

    auto grille = combo.reduced (16);
    grille.removeFromTop (150 + 12);
    drawGrille (g, grille, currentAmp);
}

//==============================================================================
CabPanel::CabPanel (VoltaProcessor& p) : proc (p)
{
    for (int i = 0; i < 3; ++i)
    {
        auto& b = cabButtons[(size_t) i];
        b.onClick = [this, i]
        {
            if (auto* param = proc.apvts.getParameter (ids::cabSelect))
                param->setValueNotifyingHost (param->convertTo0to1 ((float) i));
        };
        addAndMakeVisible (b);
    }
    loadIR.setButtonText ("Carica IR (.wav)");
    loadIR.getProperties().set ("dashed", true);
    loadIR.onClick = [this] { chooseIR(); };
    addAndMakeVisible (loadIR);

    clearIR.setButtonText ("Usa simulazione interna");
    clearIR.onClick = [this] { proc.clearCabIR (currentCab); currentCab = -1; refresh(); };
    addAndMakeVisible (clearIR);

    irLabel.setFont (font (12.0f));
    irLabel.setColour (juce::Label::textColourId, colours::muted);
    irLabel.setJustificationType (juce::Justification::topLeft);
    irLabel.setMinimumHorizontalScale (1.0f);
    addAndMakeVisible (irLabel);
    refresh();
}

void CabPanel::refresh()
{
    const int sel = (int) proc.apvts.getRawParameterValue (ids::cabSelect)->load();
    if (sel == currentCab) return;
    currentCab = sel;
    for (int i = 0; i < 3; ++i)
    {
        const auto f = proc.getCabIRFile (i);
        cabButtons[(size_t) i].setButtonText (juce::String (cabs()[(size_t) i].name)
                                              + (f == juce::File() ? "" : "  (IR)"));
        cabButtons[(size_t) i].setToggleState (i == sel, juce::dontSendNotification);
    }
    const auto f = proc.getCabIRFile (sel);
    irLabel.setText (f == juce::File() ? juce::String::fromUTF8 ("Simulazione interna. Carica un file IR per un suono da studio: "
                                                                  "il tipo di microfono e la posizione sono già \"dentro\" il file.")
                                       : "IR: " + f.getFileName(),
                     juce::dontSendNotification);
    clearIR.setVisible (f != juce::File());
}

void CabPanel::chooseIR()
{
    chooser = std::make_unique<juce::FileChooser> ("Scegli una risposta all'impulso (IR)", juce::File(), "*.wav;*.aif;*.aiff");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
    {
        const auto file = fc.getResult();
        if (file == juce::File()) return;
        proc.loadCabIR (currentCab, file);
        currentCab = -1;
        refresh();
    });
}

void CabPanel::resized()
{
    auto r = getLocalBounds().reduced (16);
    r.removeFromTop (28);
    for (auto& b : cabButtons)
    {
        b.setBounds (r.removeFromTop (40));
        r.removeFromTop (8);
    }
    irLabel.setBounds (r.removeFromTop (56));
    r.removeFromTop (8);
    loadIR.setBounds (r.removeFromTop (44));
    r.removeFromTop (8);
    clearIR.setBounds (r.removeFromTop (36));
}

void CabPanel::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (colours::panel);
    g.fillRoundedRectangle (r, 16.0f);
    g.setColour (colours::border);
    g.drawRoundedRectangle (r.reduced (0.5f), 16.0f, 1.0f);
    g.setColour (colours::muted);
    g.setFont (condensed (14.0f));
    g.drawText ("CABINET", getLocalBounds().reduced (16).removeFromTop (20), juce::Justification::topLeft);
}
} // namespace volta::ui
