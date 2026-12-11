#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace volta;

VoltaProcessor::VoltaProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Chitarra", juce::AudioChannelSet::mono(), true)
                          .withOutput ("Uscita",   juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "VoltaState", createParameterLayout()),
      packedOrder (pack (defaultOrder()))
{
    auto raw = [this] (const juce::String& id) { return apvts.getRawParameterValue (id); };

    inputParam     = raw (ids::input);
    masterParam    = raw (ids::master);
    ampSelectParam = raw (ids::ampSelect);
    ampOnParam     = raw (ids::ampOn);
    cabSelectParam = raw (ids::cabSelect);

    // Crea i pedali e li collega alle loro manopole
    auto gate = std::make_unique<GatePedal>();     gate->thresh = raw ("gate_thresh");  gate->release = raw ("gate_release");
    auto comp = std::make_unique<CompPedal>();     comp->comp = raw ("comp_comp");      comp->level = raw ("comp_level");
    auto drv  = std::make_unique<DrivePedal>();    drv->drive = raw ("drive_drive");    drv->tone = raw ("drive_tone"); drv->level = raw ("drive_level");
    auto fuzz = std::make_unique<FuzzPedal>();     fuzz->fuzz = raw ("fuzz_fuzz");      fuzz->vol = raw ("fuzz_vol");
    auto cho  = std::make_unique<ChorusPedal>();   cho->rate = raw ("chorus_rate");     cho->depth = raw ("chorus_depth");
    auto dly  = std::make_unique<DelayPedal>();    dly->time = raw ("delay_time");      dly->rep = raw ("delay_rep");   dly->mix = raw ("delay_mix");
    auto rev  = std::make_unique<ReverbPedal>();   rev->decay = raw ("reverb_decay");   rev->tone = raw ("reverb_tone"); rev->mix = raw ("reverb_mix");

    pedalSlots[Gate].fx   = std::move (gate);
    pedalSlots[Comp].fx   = std::move (comp);
    pedalSlots[Drive].fx  = std::move (drv);
    pedalSlots[Fuzz].fx   = std::move (fuzz);
    pedalSlots[Chorus].fx = std::move (cho);
    pedalSlots[Delay].fx  = std::move (dly);
    pedalSlots[Reverb].fx = std::move (rev);
    for (int i = 0; i < numPedals; ++i)
        pedalSlots[(size_t) i].onParam = raw (pid (pedals()[(size_t) i].id, "on"));

    for (int a = 0; a < 2; ++a)
    {
        const juce::String id = amps()[(size_t) a].id;
        amp.setParams (a, { raw (pid (id, "gain")), raw (pid (id, "bass")), raw (pid (id, "middle")),
                            raw (pid (id, "treble")), raw (pid (id, "presence")), raw (pid (id, "master")) });
    }
}

//==============================================================================
VoltaProcessor::Order VoltaProcessor::defaultOrder()
{
    return { Gate, Comp, Drive, Fuzz, Amp, Chorus, Delay, Reverb };
}

juce::uint32 VoltaProcessor::pack (const Order& o)
{
    juce::uint32 v = 0;
    for (int i = 0; i < NumSlots; ++i)
        v |= (juce::uint32) (o[(size_t) i] & 0xF) << (i * 4);
    return v;
}

VoltaProcessor::Order VoltaProcessor::unpack (juce::uint32 v)
{
    Order o {};
    for (int i = 0; i < NumSlots; ++i)
        o[(size_t) i] = (int) ((v >> (i * 4)) & 0xF);
    return o;
}

VoltaProcessor::Order VoltaProcessor::getOrder() const { return unpack (packedOrder.load()); }

void VoltaProcessor::setOrder (const Order& newOrder)
{
    // Accettiamo solo un ordine valido: ogni elemento esattamente una volta
    std::array<bool, NumSlots> seen {};
    for (auto s : newOrder)
    {
        if (s < 0 || s >= NumSlots || seen[(size_t) s]) return;
        seen[(size_t) s] = true;
    }
    packedOrder = pack (newOrder);
}

//==============================================================================
bool VoltaProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in  = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    const bool inOk  = in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
    const bool outOk = out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
    return inOk && outOk;
}

void VoltaProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentRate = sampleRate;
    currentBlock = juce::jmax (1, samplesPerBlock);

    mono.setSize (1, currentBlock);
    dryTmp.allocate ((size_t) currentBlock, true);

    for (auto& p : pedalSlots)
        p.prepare (sampleRate, currentBlock);
    amp.prepare (sampleRate, currentBlock);
    cab.prepare (sampleRate, currentBlock);

    inputGain.reset (sampleRate, 0.03);
    masterGain.reset (sampleRate, 0.03);
    ampMix.reset (sampleRate, 0.02);
    inputGain.setCurrentAndTargetValue (dbToGain (inputParam->load()));
    masterGain.setCurrentAndTargetValue (masterParam->load());
    ampMix.setCurrentAndTargetValue (ampOnParam->load() > 0.5f ? 1.0f : 0.0f);
}

void VoltaProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int total = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    const auto order = getOrder();
    const int ampIndex = juce::jlimit (0, 1, (int) ampSelectParam->load());
    const int cabIndex = juce::jlimit (0, 2, (int) cabSelectParam->load());

    inputGain.setTargetValue (dbToGain (inputParam->load()));
    const float m = masterParam->load();
    masterGain.setTargetValue (m * m * 2.0f);   // curva "a orecchio": metà corsa = circa -6 dB
    ampMix.setTargetValue (ampOnParam->load() > 0.5f ? 1.0f : 0.0f);

    float inPeak = 0.0f, outPeak = 0.0f;

    // Elaboriamo a blocchi della dimensione preparata (per sicurezza, se il sistema ne manda di più grandi)
    for (int start = 0; start < total; start += currentBlock)
    {
        const int n = juce::jmin (currentBlock, total - start);
        float* x = mono.getWritePointer (0);

        if (numIn > 0)
            juce::FloatVectorOperations::copy (x, buffer.getReadPointer (0, start), n);
        else
            juce::FloatVectorOperations::clear (x, n);

        inputGain.applyGain (x, n);
        inPeak = juce::jmax (inPeak, juce::FloatVectorOperations::findMaximum (x, n),
                             -juce::FloatVectorOperations::findMinimum (x, n));

        for (auto slot : order)
        {
            if (slot != Amp)
            {
                pedalSlots[(size_t) slot].process (x, n);
                continue;
            }

            // Ampli + cabinet (con "bypass" morbido se l'ampli è spento)
            if (! ampMix.isSmoothing() && ampMix.getCurrentValue() == 0.0f)
                continue;
            const bool fading = ampMix.isSmoothing();
            if (fading)
                juce::FloatVectorOperations::copy (dryTmp.get(), x, n);
            amp.process (x, n, ampIndex);
            cab.process (x, n, cabIndex);
            if (fading)
                for (int i = 0; i < n; ++i)
                    x[i] = dryTmp[i] + (x[i] - dryTmp[i]) * ampMix.getNextValue();
        }

        masterGain.applyGain (x, n);
        outPeak = juce::jmax (outPeak, juce::FloatVectorOperations::findMaximum (x, n),
                              -juce::FloatVectorOperations::findMinimum (x, n));

        for (int ch = 0; ch < numOut; ++ch)
            buffer.copyFrom (ch, start, x, n);
    }

    // Per i meter dell'interfaccia
    inputPeak  = juce::jmax (inputPeak.load(), inPeak);
    outputPeak = juce::jmax (outputPeak.load(), outPeak);
}

//==============================================================================
juce::String VoltaProcessor::loadAmpModel (int ampIndex, const juce::File& file)
{
    return amp.slots[(size_t) ampIndex].load (file, currentRate, currentBlock);
}

void VoltaProcessor::clearAmpModel (int ampIndex) { amp.slots[(size_t) ampIndex].unload(); }
void VoltaProcessor::loadCabIR (int cabIndex, const juce::File& file) { cab.loadIR (cabIndex, file); }
void VoltaProcessor::clearCabIR (int cabIndex) { cab.clearIR (cabIndex); }

void VoltaProcessor::applyPreset (int index)
{
    const auto& p = presets()[(size_t) index];
    auto set = [this] (const juce::String& id, float plainValue)
    {
        if (auto* param = apvts.getParameter (id))
            param->setValueNotifyingHost (param->convertTo0to1 (plainValue));
    };
    set (ids::ampSelect, (float) p.amp);
    set (ids::ampOn, 1.0f);
    for (int i = 0; i < numPedals; ++i)
        set (pid (pedals()[(size_t) i].id, "on"), p.on[(size_t) i] ? 1.0f : 0.0f);
    activePreset = index;
}

//==============================================================================
void VoltaProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    juce::StringArray o;
    for (auto s : getOrder()) o.add (juce::String (s));
    state.setProperty ("order", o.joinIntoString (","), nullptr);
    for (int a = 0; a < 2; ++a)
        state.setProperty ("ampModel" + juce::String (a), getAmpModelFile (a).getFullPathName(), nullptr);
    for (int c = 0; c < 3; ++c)
        state.setProperty ("cabIR" + juce::String (c), getCabIRFile (c).getFullPathName(), nullptr);
    state.setProperty ("preset", activePreset.load(), nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void VoltaProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;

    auto state = juce::ValueTree::fromXml (*xml);
    apvts.replaceState (state);

    juce::StringArray o;
    o.addTokens (state.getProperty ("order").toString(), ",", {});
    if (o.size() == NumSlots)
    {
        Order order {};
        for (int i = 0; i < NumSlots; ++i) order[(size_t) i] = o[i].getIntValue();
        setOrder (order);
    }
    activePreset = (int) state.getProperty ("preset", -1);

    // Ricarica i file usati l'ultima volta (se esistono ancora)
    for (int a = 0; a < 2; ++a)
    {
        const juce::File f (state.getProperty ("ampModel" + juce::String (a)).toString());
        if (f.existsAsFile()) loadAmpModel (a, f);
    }
    for (int c = 0; c < 3; ++c)
    {
        const juce::File f (state.getProperty ("cabIR" + juce::String (c)).toString());
        if (f.existsAsFile()) loadCabIR (c, f);
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VoltaProcessor(); }

juce::AudioProcessorEditor* VoltaProcessor::createEditor() { return new VoltaEditor (*this); }
