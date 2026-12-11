#pragma once

#include "../PluginProcessor.h"
#include "VoltaLookAndFeel.h"

namespace volta::ui
{
class Pedalboard;

// Un elemento della pedaliera (un pedale oppure il blocco ampli). Si trascina afferrandone il corpo.
class BoardItem : public juce::Component
{
public:
    BoardItem (Pedalboard& b, int slotId) : board (b), slot (slotId) {}
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    const int slot;

protected:
    Pedalboard& board;
};

// Il footswitch in metallo
class Footswitch : public juce::Button
{
public:
    Footswitch() : juce::Button ("Footswitch") { setClickingTogglesState (true); }
    void paintButton (juce::Graphics&, bool over, bool down) override;
};

class PedalComponent : public BoardItem
{
public:
    PedalComponent (Pedalboard&, VoltaProcessor&, int pedalIndex);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    const PedalInfo& info;
    std::vector<std::unique_ptr<juce::Slider>> knobs;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> knobAttachments;
    Footswitch footswitch;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> switchAttachment;
};

class AmpBlock : public BoardItem
{
public:
    AmpBlock (Pedalboard&, VoltaProcessor&);
    void paint (juce::Graphics&) override;

private:
    VoltaProcessor& proc;
};

// La pedaliera vera e propria: telaio, barre, cavi e l'ordine degli elementi.
class Pedalboard : public juce::Component
{
public:
    explicit Pedalboard (VoltaProcessor&);
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void refresh();

    // Trascinamento (chiamati dagli elementi)
    void startDrag (BoardItem&, const juce::MouseEvent&);
    void dragTo (BoardItem&, const juce::MouseEvent&);
    void endDrag (BoardItem&);

    static constexpr int pedalW = 120, pedalH = 216, ampW = 104, cableW = 20, tagH = 26, jackY = 56;

private:
    juce::Rectangle<int> surface() const;
    std::vector<juce::Rectangle<int>> slotBounds (const VoltaProcessor::Order&) const;
    void layout (bool animate);
    BoardItem* itemFor (int slot);

    VoltaProcessor& proc;
    juce::OwnedArray<BoardItem> items;
    VoltaProcessor::Order order {};
    BoardItem* dragging = nullptr;
    juce::Point<int> grabOffset;
    int dropIndex = -1;
};
} // namespace volta::ui
