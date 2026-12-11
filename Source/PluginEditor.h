#pragma once

#include "PluginProcessor.h"
#include "ui/VoltaLookAndFeel.h"
#include "ui/AmpPanel.h"
#include "ui/Pedalboard.h"

// La finestra di Volta. Tutto è disegnato a una dimensione di riferimento (1280x870)
// e poi ingrandito/rimpicciolito per adattarsi alla finestra.
class VoltaEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit VoltaEditor (VoltaProcessor&);
    ~VoltaEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int designW = 1280, designH = 870;

private:
    // Contenuto a dimensione fissa, scalato dall'editor
    struct Content : public juce::Component
    {
        explicit Content (VoltaEditor& e) : editor (e) {}
        void paint (juce::Graphics& g) override { editor.paintContent (g); }
        VoltaEditor& editor;
    };

    void timerCallback() override;
    void paintContent (juce::Graphics&);
    void layoutContent();
    void updatePresetButtons();

    VoltaProcessor& proc;
    volta::ui::VoltaLookAndFeel lnf;
    Content content { *this };

    std::array<juce::TextButton, 3> presetButtons;
    juce::Slider inputKnob, masterKnob;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> inputAttachment, masterAttachment;
    volta::ui::AmpPanel ampPanel;
    volta::ui::CabPanel cabPanel;
    volta::ui::Pedalboard board;

    float inLevel = 0.0f, outLevel = 0.0f;
    juce::Rectangle<int> topBar, chainBar, meterArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoltaEditor)
};
