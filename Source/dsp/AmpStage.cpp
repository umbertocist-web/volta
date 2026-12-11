#include "AmpStage.h"

#include "NAM/dsp.h"
#include "NAM/get_dsp.h"
#include <filesystem>

namespace volta
{
//==============================================================================
NamSlot::NamSlot() = default;
NamSlot::~NamSlot() = default;

static std::filesystem::path toPath (const juce::File& f)
{
   #if JUCE_WINDOWS
    return std::filesystem::path (f.getFullPathName().toWideCharPointer());
   #else
    return std::filesystem::path (f.getFullPathName().toStdString());
   #endif
}

juce::String NamSlot::load (const juce::File& f, double sampleRate, int maxBlock)
{
    std::unique_ptr<nam::DSP> fresh;
    try
    {
        fresh = nam::get_dsp (toPath (f));
    }
    catch (const std::exception& e)
    {
        return "Impossibile caricare il profilo: " + juce::String (e.what());
    }
    if (fresh == nullptr)
        return "Il file non sembra un profilo NAM valido.";

    fresh->Reset (sampleRate, maxBlock);   // prepara la rete neurale (operazione lenta: la facciamo qui, non nel thread audio)

    // I profili NAM spesso dichiarano il loro volume: lo portiamo a un livello di riferimento comune
    float newGain = 1.0f;
    if (fresh->HasLoudness())
        newGain = dbToGain ((float) (-18.0 - fresh->GetLoudness()));

    expectedRate = fresh->GetExpectedSampleRate();
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        std::swap (model, fresh);
        loudnessGain = newGain;
    }
    file = f;
    loaded = true;
    return {};   // il vecchio profilo viene distrutto qui, fuori dal thread audio
}

void NamSlot::unload()
{
    std::unique_ptr<nam::DSP> old;
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        std::swap (model, old);
    }
    file = juce::File();
    loaded = false;
}

void NamSlot::prepare (double sampleRate, int maxBlock)
{
    const juce::SpinLock::ScopedLockType sl (lock);
    out.allocate ((size_t) maxBlock, true);
    blockSize = maxBlock;
    if (model != nullptr)
        model->Reset (sampleRate, maxBlock);
}

bool NamSlot::process (float* x, int n)
{
    const juce::SpinLock::ScopedTryLockType sl (lock);
    if (! sl.isLocked() || model == nullptr || n > blockSize)
        return false;

    float* in[] = { x };
    float* o[]  = { out.get() };
    model->process (in, o, n);
    juce::FloatVectorOperations::copyWithMultiply (x, out.get(), loudnessGain, n);
    return true;
}

//==============================================================================
void AmpStage::prepare (double sampleRate, int maxBlock)
{
    sr = sampleRate;
    maxBlockSize = maxBlock;
    os.initProcessing ((size_t) maxBlock);
    for (auto& s : slots)
        s.prepare (sampleRate, maxBlock);
    inGain.reset (sampleRate, 0.03);
    outGain.reset (sampleRate, 0.03);
    dcBlock.set (AC::makeFirstOrderHighPass (sampleRate, 20.0f));
    lastAmp = -1;
    for (auto& v : lastEq) v = -1.0f;
    reset();
}

void AmpStage::reset()
{
    os.reset();
    for (auto* b : { &preHp, &midPush, &bassEq, &midEq, &trebleEq, &presenceEq, &dcBlock })
        b->reset();
}

void AmpStage::updateEq (const Params& p)
{
    const float v[4] = { p.bass->load(), p.middle->load(), p.treble->load(), p.presence->load() };
    if (std::equal (std::begin (v), std::end (v), std::begin (lastEq)))
        return;
    std::copy (std::begin (v), std::end (v), std::begin (lastEq));

    // Manopola a metà = equalizzazione piatta
    bassEq.set     (AC::makeLowShelf  (sr, 120.0f,  0.7f, dbToGain (juce::jmap (v[0], -12.0f, 12.0f))));
    midEq.set      (AC::makePeakFilter (sr, 700.0f, 0.7f, dbToGain (juce::jmap (v[1], -10.0f, 10.0f))));
    trebleEq.set   (AC::makeHighShelf (sr, 2500.0f, 0.7f, dbToGain (juce::jmap (v[2], -12.0f, 12.0f))));
    presenceEq.set (AC::makeHighShelf (sr, 6000.0f, 0.7f, dbToGain (juce::jmap (v[3], -8.0f, 8.0f))));
}

// Ampli interno, usato finché non carichi un profilo NAM: semplice ma suonabile.
void AmpStage::builtInAmp (float* x, int n, int ampIndex, float gainKnob)
{
    if (ampIndex != lastAmp)
    {
        const double osr = sr * 2.0;
        preHp.set   (AC::makeFirstOrderHighPass (osr, ampIndex == 0 ? 70.0f : 110.0f));
        midPush.set (AC::makePeakFilter (osr, ampIndex == 0 ? 400.0f : 900.0f, 0.8f, dbToGain (ampIndex == 0 ? -2.0f : 6.0f)));
        lastAmp = ampIndex;
    }

    // Velvet: pulito con un filo di saturazione. Brit: molto più guadagno e clipping asimmetrico.
    const float drive = ampIndex == 0 ? juce::jmap (gainKnob * gainKnob, 1.0f, 18.0f)
                                      : juce::jmap (gainKnob * gainKnob, 4.0f, 180.0f);
    const float norm = 1.0f / std::tanh (std::min (drive, 3.0f));

    float* ch[] = { x };
    juce::dsp::AudioBlock<float> block (ch, 1, (size_t) n);
    auto up = os.processSamplesUp (block);
    auto* u = up.getChannelPointer (0);
    for (size_t i = 0; i < up.getNumSamples(); ++i)
    {
        const float s = drive * midPush.process (preHp.process (u[i]));
        u[i] = ampIndex == 0 ? std::tanh (s) * norm * 0.5f
                             : (s > 0.0f ? std::tanh (s) : 0.85f * std::tanh (0.8f * s)) * 0.5f;
    }
    os.processSamplesDown (block);
}

void AmpStage::process (float* x, int n, int ampIndex)
{
    const auto& p = params[(size_t) ampIndex];
    auto& slot = slots[(size_t) ampIndex];

    const float g = p.gain->load();
    inGain.setTargetValue (dbToGain (juce::jmap (g, -20.0f, 20.0f)));
    outGain.setTargetValue (p.master->load() < 0.001f ? 0.0f : dbToGain (juce::jmap (p.master->load(), -40.0f, 6.0f)));

    bool usedNam = false;
    if (slot.loaded)
    {
        inGain.applyGain (x, n);   // con NAM la manopola Gain "spinge" il profilo più o meno forte
        usedNam = slot.process (x, n);
    }
    if (! usedNam)
    {
        inGain.skip (n);
        builtInAmp (x, n, ampIndex, g);
    }

    updateEq (p);
    for (int i = 0; i < n; ++i)
        x[i] = dcBlock.process (presenceEq.process (trebleEq.process (midEq.process (bassEq.process (x[i])))));

    outGain.applyGain (x, n);
}

//==============================================================================
void CabStage::prepare (double sampleRate, int maxBlock)
{
    sr = sampleRate;
    for (auto& c : conv)
        c.prepare ({ sampleRate, (juce::uint32) maxBlock, 1 });

    // Simulazioni interne (taglio bassi, taglio acuti, risonanze tipiche) per i 3 cabinet
    struct V { float hp, lp, peakF, peakDb, notchF; };
    const V voices[3] = { { 70.0f, 6000.0f, 2200.0f, 4.0f, 500.0f },    // 2x12 aperto: brillante, arioso
                          { 90.0f, 4800.0f, 1800.0f, 5.0f, 400.0f },    // 4x12 chiuso: medi pieni, bassi stretti
                          { 110.0f, 3800.0f, 1500.0f, 3.0f, 600.0f } }; // 1x12 vintage: più scuro
    for (int i = 0; i < 3; ++i)
    {
        sim[(size_t) i][0].set (AC::makeHighPass (sampleRate, voices[i].hp, 0.8f));
        sim[(size_t) i][1].set (AC::makeLowPass  (sampleRate, voices[i].lp, 0.9f));
        sim[(size_t) i][2].set (AC::makePeakFilter (sampleRate, voices[i].peakF, 1.2f, dbToGain (voices[i].peakDb)));
        sim[(size_t) i][3].set (AC::makePeakFilter (sampleRate, voices[i].notchF, 1.0f, dbToGain (-4.0f)));
    }
    reset();
}

void CabStage::reset()
{
    for (auto& c : conv) c.reset();
    for (auto& s : sim) for (auto& b : s) b.reset();
}

void CabStage::loadIR (int i, const juce::File& f)
{
    conv[(size_t) i].loadImpulseResponse (f, juce::dsp::Convolution::Stereo::no,
                                          juce::dsp::Convolution::Trim::yes, 0,
                                          juce::dsp::Convolution::Normalise::yes);
    irFiles[(size_t) i] = f;
    hasIR[(size_t) i] = true;
}

void CabStage::clearIR (int i)
{
    hasIR[(size_t) i] = false;
    irFiles[(size_t) i] = juce::File();
}

void CabStage::process (float* x, int n, int i)
{
    if (hasIR[(size_t) i])
    {
        float* ch[] = { x };
        juce::dsp::AudioBlock<float> block (ch, 1, (size_t) n);
        conv[(size_t) i].process (juce::dsp::ProcessContextReplacing<float> (block));
        return;
    }
    auto& s = sim[(size_t) i];
    for (int k = 0; k < n; ++k)
        x[k] = s[3].process (s[2].process (s[1].process (s[0].process (x[k]))));
}
} // namespace volta
