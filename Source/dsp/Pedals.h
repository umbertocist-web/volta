#pragma once

#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <cmath>

// Il suono dei 7 pedali. Tutto lavora in mono (una chitarra = un canale).
namespace volta
{
using Param = std::atomic<float>*;

inline float dbToGain (float db) { return std::pow (10.0f, db / 20.0f); }

// Filtro di primo/secondo ordine con coefficienti aggiornabili senza allocare memoria (sicuro nel thread audio)
struct Biquad
{
    juce::dsp::IIR::Filter<float> f;
    // Partiamo con spazio per un filtro del secondo ordine, così gli aggiornamenti non allocano mai memoria
    Biquad() { f.coefficients = new juce::dsp::IIR::Coefficients<float> (1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f); }
    template <size_t N> void set (const std::array<float, N>& c) { *f.coefficients = c; }
    void reset() { f.reset(); }
    float process (float x) noexcept { return f.processSample (x); }
};
using AC = juce::dsp::IIR::ArrayCoefficients<float>;

struct Pedal
{
    virtual ~Pedal() = default;
    virtual void prepare (double sampleRate, int maxBlock) = 0;
    virtual void reset() = 0;
    virtual void process (float* x, int n) = 0;
};

// ---------------------------------------------------------------- Noise gate
struct GatePedal : Pedal
{
    Param thresh = nullptr, release = nullptr;
    double sr = 48000.0;
    float env = 0.0f, gain = 1.0f;
    bool open = false;

    void prepare (double s, int) override { sr = s; reset(); }
    void reset() override { env = 0.0f; gain = 1.0f; open = false; }

    void process (float* x, int n) override
    {
        const float thrOpen  = dbToGain (juce::jmap (thresh->load(), -80.0f, -25.0f));
        const float thrClose = thrOpen * 0.5f;                      // isteresi 6 dB: niente "balbettii"
        const float relMs    = juce::jmap (release->load(), 20.0f, 500.0f);
        const float envRel   = std::exp (-1.0f / (float) (0.010 * sr));
        const float attCoef  = 1.0f - std::exp (-1.0f / (float) (0.001 * sr));
        const float relCoef  = std::exp (-1.0f / (float) (relMs * 0.001 * sr));

        for (int i = 0; i < n; ++i)
        {
            const float a = std::abs (x[i]);
            env = a > env ? a : env * envRel;
            if (! open && env > thrOpen)  open = true;
            if (open && env < thrClose)   open = false;
            gain = open ? gain + (1.0f - gain) * attCoef : gain * relCoef;
            x[i] *= gain;
        }
    }
};

// ---------------------------------------------------------------- Compressore
struct CompPedal : Pedal
{
    Param comp = nullptr, level = nullptr;
    juce::dsp::Compressor<float> c;
    float makeup = 1.0f;

    void prepare (double s, int maxBlock) override
    {
        c.prepare ({ s, (juce::uint32) maxBlock, 1 });
        c.setRatio (4.0f);
        c.setAttack (8.0f);
        c.setRelease (140.0f);
    }
    void reset() override { c.reset(); }

    void process (float* x, int n) override
    {
        const float amount = comp->load();
        c.setThreshold (juce::jmap (amount, 0.0f, -40.0f));
        const float gainDb = amount * 15.0f + juce::jmap (level->load(), -12.0f, 12.0f);
        float* ch[] = { x };
        juce::dsp::AudioBlock<float> block (ch, 1, (size_t) n);
        c.process (juce::dsp::ProcessContextReplacing<float> (block));
        juce::FloatVectorOperations::multiply (x, dbToGain (gainDb), n);
    }
};

// Base per i pedali distorti: lavora a frequenza di campionamento doppia (meno "sporcizia" digitale)
struct OversampledPedal : Pedal
{
    juce::dsp::Oversampling<float> os { 1, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true };
    double sr = 48000.0;

    void prepare (double s, int maxBlock) override
    {
        sr = s;
        os.initProcessing ((size_t) maxBlock);
        prepareFilters();
        reset();
    }
    void reset() override { os.reset(); resetFilters(); }

    void process (float* x, int n) override
    {
        float* ch[] = { x };
        juce::dsp::AudioBlock<float> block (ch, 1, (size_t) n);
        auto up = os.processSamplesUp (block);
        processOversampled (up.getChannelPointer (0), (int) up.getNumSamples());
        os.processSamplesDown (block);
        processAfter (x, n);
    }

    virtual void prepareFilters() = 0;
    virtual void resetFilters() = 0;
    virtual void processOversampled (float* x, int n) = 0;
    virtual void processAfter (float* x, int n) = 0;
};

// ---------------------------------------------------------------- Overdrive tipo TS9
// Come l'originale: il segnale pulito passa, la parte distorta viene filtrata (taglio dei bassi a ~720 Hz)
// e sommata: è questo a dare la classica "gobba" sui medi.
struct DrivePedal : OversampledPedal
{
    Param drive = nullptr, tone = nullptr, level = nullptr;
    Biquad hp720, preLp, toneLp, outHp;

    void prepareFilters() override
    {
        const double osr = sr * 2.0;
        hp720.set (AC::makeFirstOrderHighPass (osr, 720.0f));
        preLp.set (AC::makeFirstOrderLowPass (osr, 7000.0f));
        outHp.set (AC::makeFirstOrderHighPass (sr, 40.0f));
    }
    void resetFilters() override { hp720.reset(); preLp.reset(); toneLp.reset(); outHp.reset(); }

    void processOversampled (float* x, int n) override
    {
        const float d = drive->load();
        const float g = juce::jmap (d * d, 3.0f, 160.0f);
        for (int i = 0; i < n; ++i)
        {
            const float wet = std::tanh (g * preLp.process (hp720.process (x[i])));
            x[i] = 0.35f * x[i] + 0.45f * wet;
        }
    }
    void processAfter (float* x, int n) override
    {
        toneLp.set (AC::makeFirstOrderLowPass (sr, juce::jmap (tone->load(), 700.0f, 6500.0f)));
        const float out = dbToGain (juce::jmap (level->load(), -24.0f, 6.0f));
        for (int i = 0; i < n; ++i)
            x[i] = outHp.process (toneLp.process (x[i])) * out;
    }
};

// ---------------------------------------------------------------- Fuzz
// Distorsione molto spinta e asimmetrica (le due metà dell'onda clippano in modo diverso).
struct FuzzPedal : OversampledPedal
{
    Param fuzz = nullptr, vol = nullptr;
    Biquad inHp, postLp, dcBlock;

    void prepareFilters() override
    {
        const double osr = sr * 2.0;
        inHp.set (AC::makeFirstOrderHighPass (osr, 90.0f));
        postLp.set (AC::makeFirstOrderLowPass (sr, 4800.0f));
        dcBlock.set (AC::makeFirstOrderHighPass (sr, 25.0f));
    }
    void resetFilters() override { inHp.reset(); postLp.reset(); dcBlock.reset(); }

    void processOversampled (float* x, int n) override
    {
        const float f = fuzz->load();
        const float g = juce::jmap (std::pow (f, 1.5f), 6.0f, 450.0f);
        for (int i = 0; i < n; ++i)
        {
            const float v = g * inHp.process (x[i]) + 0.12f;          // la "polarizzazione" crea l'asimmetria
            x[i] = v > 0.0f ? std::tanh (v) : 0.8f * std::tanh (0.6f * v);
        }
    }
    void processAfter (float* x, int n) override
    {
        const float out = dbToGain (juce::jmap (vol->load(), -36.0f, 0.0f));
        for (int i = 0; i < n; ++i)
            x[i] = dcBlock.process (postLp.process (x[i])) * out;
    }
};

// ---------------------------------------------------------------- Chorus
struct ChorusPedal : Pedal
{
    Param rate = nullptr, depth = nullptr;
    juce::dsp::Chorus<float> c;

    void prepare (double s, int maxBlock) override
    {
        c.prepare ({ s, (juce::uint32) maxBlock, 1 });
        c.setCentreDelay (7.0f);
        c.setFeedback (0.0f);
        c.setMix (0.5f);
    }
    void reset() override { c.reset(); }

    void process (float* x, int n) override
    {
        c.setRate (juce::jmap (rate->load(), 0.1f, 4.0f));
        c.setDepth (juce::jmap (depth->load(), 0.05f, 0.6f));
        float* ch[] = { x };
        juce::dsp::AudioBlock<float> block (ch, 1, (size_t) n);
        c.process (juce::dsp::ProcessContextReplacing<float> (block));
    }
};

// ---------------------------------------------------------------- Delay "analogico"
// Le ripetizioni perdono gli acuti a ogni giro, come nei delay a BBD.
struct DelayPedal : Pedal
{
    Param time = nullptr, rep = nullptr, mix = nullptr;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> line { 4 };
    juce::SmoothedValue<float> delaySamples;
    Biquad fbLp, fbHp;
    double sr = 48000.0;

    void prepare (double s, int maxBlock) override
    {
        sr = s;
        line.setMaximumDelayInSamples ((int) (1.3 * s) + 8);
        line.prepare ({ s, (juce::uint32) maxBlock, 1 });
        delaySamples.reset (s, 0.25);
        fbLp.set (AC::makeFirstOrderLowPass (s, 3200.0f));
        fbHp.set (AC::makeFirstOrderHighPass (s, 120.0f));
        reset();
    }
    void reset() override
    {
        line.reset(); fbLp.reset(); fbHp.reset();
        delaySamples.setCurrentAndTargetValue (targetSamples());
    }
    float targetSamples() const { return (float) (juce::jmap (time->load(), 0.06f, 1.2f) * sr); }

    void process (float* x, int n) override
    {
        delaySamples.setTargetValue (targetSamples());
        const float fb = juce::jmap (rep->load(), 0.0f, 0.88f);
        const float wet = mix->load();
        for (int i = 0; i < n; ++i)
        {
            line.setDelay (delaySamples.getNextValue());
            const float d = line.popSample (0);
            line.pushSample (0, x[i] + fb * fbHp.process (fbLp.process (d)));
            x[i] += wet * d;
        }
    }
};

// ---------------------------------------------------------------- Riverbero
struct ReverbPedal : Pedal
{
    Param decay = nullptr, tone = nullptr, mix = nullptr;
    juce::Reverb r;

    void prepare (double s, int) override { r.setSampleRate (s); reset(); }
    void reset() override { r.reset(); }

    void process (float* x, int n) override
    {
        juce::Reverb::Parameters p;
        const float m = mix->load();
        p.roomSize   = juce::jmap (decay->load(), 0.3f, 0.97f);
        p.damping    = juce::jmap (1.0f - tone->load(), 0.1f, 0.9f);
        p.wetLevel   = m * 0.7f;
        p.dryLevel   = 1.0f - m * 0.4f;
        p.width      = 1.0f;
        p.freezeMode = 0.0f;
        r.setParameters (p);
        r.processMono (x, n);
    }
};

// ---------------------------------------------------------------- Slot di un pedale
// Accende/spegne il pedale con una dissolvenza di pochi millisecondi: niente "click".
struct PedalSlot
{
    std::unique_ptr<Pedal> fx;
    Param onParam = nullptr;
    juce::SmoothedValue<float> mix;
    juce::HeapBlock<float> dry;

    void prepare (double sr, int maxBlock)
    {
        fx->prepare (sr, maxBlock);
        dry.allocate ((size_t) maxBlock, true);
        mix.reset (sr, 0.015);
        mix.setCurrentAndTargetValue (onParam->load() > 0.5f ? 1.0f : 0.0f);
    }

    void process (float* x, int n)
    {
        const bool on = onParam->load() > 0.5f;
        const bool wasSilent = ! mix.isSmoothing() && mix.getCurrentValue() == 0.0f;
        mix.setTargetValue (on ? 1.0f : 0.0f);

        if (! on && wasSilent)
            return;                                  // pedale spento: il segnale passa invariato
        if (on && wasSilent)
            fx->reset();                             // riacceso: riparte pulito

        if (! mix.isSmoothing())
        {
            fx->process (x, n);
            return;
        }
        juce::FloatVectorOperations::copy (dry.get(), x, n);
        fx->process (x, n);
        for (int i = 0; i < n; ++i)
        {
            const float m = mix.getNextValue();
            x[i] = dry[i] + (x[i] - dry[i]) * m;
        }
    }
};
} // namespace volta
