#pragma once

#include "Pedals.h"
#include <memory>

namespace nam { class DSP; }

namespace volta
{
// Uno "slot" ampli: contiene un profilo NAM caricato da file (se c'è).
// Il profilo si carica fuori dal thread audio e viene scambiato in modo sicuro.
struct NamSlot
{
    NamSlot();
    ~NamSlot();

    // Da chiamare dal thread dell'interfaccia. Restituisce un messaggio d'errore oppure stringa vuota.
    juce::String load (const juce::File& file, double sampleRate, int maxBlock);
    void unload();
    void prepare (double sampleRate, int maxBlock);

    // Thread audio: true se ha elaborato, false se non c'è un profilo (o se è in corso un caricamento)
    bool process (float* x, int n);

    juce::File file;
    std::atomic<bool> loaded { false };
    std::atomic<double> expectedRate { 0.0 };

private:
    juce::SpinLock lock;
    std::unique_ptr<nam::DSP> model;
    float loudnessGain = 1.0f;
    juce::HeapBlock<float> out;
    int blockSize = 0;
};

// Ampli completo: guadagno d'ingresso, profilo NAM (o ampli interno se manca), equalizzatore, master.
class AmpStage
{
public:
    struct Params { Param gain, bass, middle, treble, presence, master; };

    void setParams (int ampIndex, Params p) { params[(size_t) ampIndex] = p; }
    void prepare (double sampleRate, int maxBlock);
    void reset();
    void process (float* x, int n, int ampIndex);

    std::array<NamSlot, 2> slots;

private:
    void updateEq (const Params& p);
    void builtInAmp (float* x, int n, int ampIndex, float gain);

    std::array<Params, 2> params {};
    double sr = 48000.0;
    int maxBlockSize = 512;
    juce::dsp::Oversampling<float> os { 1, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true };
    Biquad preHp, midPush, bassEq, midEq, trebleEq, presenceEq, dcBlock;
    float lastEq[4] = { -1, -1, -1, -1 };
    int lastAmp = -1;
    juce::SmoothedValue<float> inGain, outGain;
};

// Cabinet: risposta all'impulso (file .wav) se caricata, altrimenti una simulazione interna.
class CabStage
{
public:
    void prepare (double sampleRate, int maxBlock);
    void reset();
    void process (float* x, int n, int cabIndex);

    // Dal thread dell'interfaccia. Il caricamento vero avviene in background (lo gestisce JUCE).
    void loadIR (int cabIndex, const juce::File& file);
    void clearIR (int cabIndex);

    std::array<juce::File, 3> irFiles;
    std::array<std::atomic<bool>, 3> hasIR {};

private:
    std::array<juce::dsp::Convolution, 3> conv {};
    std::array<std::array<Biquad, 4>, 3> sim;
    double sr = 48000.0;
};
} // namespace volta
