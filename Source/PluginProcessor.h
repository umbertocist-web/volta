#pragma once

#include "Parameters.h"
#include "dsp/AmpStage.h"

// Il "cervello" di Volta: riceve l'audio della chitarra e lo fa passare
// per pedali, ampli e cabinet nell'ordine scelto sulla pedaliera.
class VoltaProcessor : public juce::AudioProcessor
{
public:
    VoltaProcessor();
    ~VoltaProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Volta"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 3.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==========================================================================
    // Ordine degli elementi sulla pedaliera (valori di volta::Slot)
    using Order = std::array<int, volta::NumSlots>;
    Order getOrder() const;
    void setOrder (const Order& newOrder);

    // Caricamento file (da chiamare dal thread dell'interfaccia)
    juce::String loadAmpModel (int ampIndex, const juce::File& file);
    void clearAmpModel (int ampIndex);
    juce::File getAmpModelFile (int ampIndex) const { return amp.slots[(size_t) ampIndex].file; }
    double getAmpModelRate (int ampIndex) const { return amp.slots[(size_t) ampIndex].expectedRate; }
    void loadCabIR (int cabIndex, const juce::File& file);
    void clearCabIR (int cabIndex);
    juce::File getCabIRFile (int cabIndex) const { return cab.irFiles[(size_t) cabIndex]; }
    double getCurrentRate() const { return currentRate; }

    void applyPreset (int presetIndex);

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> inputPeak { 0.0f }, outputPeak { 0.0f };
    std::atomic<int> activePreset { 1 };

private:
    static Order defaultOrder();
    static juce::uint32 pack (const Order&);
    static Order unpack (juce::uint32);

    std::array<volta::PedalSlot, volta::numPedals> pedalSlots;
    volta::AmpStage amp;
    volta::CabStage cab;

    std::atomic<juce::uint32> packedOrder;
    std::atomic<float>* inputParam = nullptr;
    std::atomic<float>* masterParam = nullptr;
    std::atomic<float>* ampSelectParam = nullptr;
    std::atomic<float>* ampOnParam = nullptr;
    std::atomic<float>* cabSelectParam = nullptr;

    juce::AudioBuffer<float> mono;
    juce::SmoothedValue<float> inputGain, masterGain, ampMix;
    juce::HeapBlock<float> dryTmp;
    double currentRate = 48000.0;
    int currentBlock = 512;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoltaProcessor)
};
