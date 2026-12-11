#pragma once

#include "../PluginProcessor.h"
#include "VoltaLookAndFeel.h"

namespace volta::ui
{
// L'ampli "combo": scelta del modello, 6 manopole, accensione e caricamento del profilo NAM.
class AmpPanel : public juce::Component
{
public:
    explicit AmpPanel (VoltaProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();   // chiamato periodicamente: segue i cambi di ampli (es. dai preset)

private:
    void attachToAmp (int index);
    void chooseModel();
    juce::Rectangle<int> comboArea() const;
    juce::Rectangle<int> panelArea() const;

    VoltaProcessor& proc;
    std::array<juce::TextButton, 2> ampButtons;
    std::array<juce::Slider, 6> knobs;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 6> knobAttachments;
    juce::TextButton power, loadModel, clearModel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> powerAttachment;
    juce::Label modelLabel;
    std::unique_ptr<juce::FileChooser> chooser;
    int currentAmp = -1;
    bool ampOn = true;
};

// Il pannello laterale: scelta del cabinet e caricamento delle risposte all'impulso (IR)
class CabPanel : public juce::Component
{
public:
    explicit CabPanel (VoltaProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();

private:
    void chooseIR();

    VoltaProcessor& proc;
    std::array<juce::TextButton, 3> cabButtons;
    juce::TextButton loadIR, clearIR;
    juce::Label irLabel;
    std::unique_ptr<juce::FileChooser> chooser;
    int currentCab = -1;
};
} // namespace volta::ui
