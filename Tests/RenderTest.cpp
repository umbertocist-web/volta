// Test automatico: fa suonare Volta con una "chitarra sintetica" e controlla che tutto funzioni.
// Uso: VoltaRenderTest [profilo.nam] [cartella_output]
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <juce_audio_formats/juce_audio_formats.h>

static juce::AudioBuffer<float> makeGuitar (double sr, double seconds)
{
    // Corde pizzicate (algoritmo Karplus-Strong): un accordo di Mi e qualche nota singola
    juce::AudioBuffer<float> b (1, (int) (sr * seconds));
    b.clear();
    juce::Random rnd (42);
    const float notes[] = { 82.4f, 123.5f, 164.8f, 207.7f, 246.9f, 329.6f };
    for (int k = 0; k < 6; ++k)
    {
        const int start = (int) (sr * 0.02 * k), period = (int) (sr / notes[k]);
        std::vector<float> line ((size_t) period);
        for (auto& v : line) v = rnd.nextFloat() * 2.0f - 1.0f;
        for (int i = 0, idx = 0; start + i < b.getNumSamples(); ++i, idx = (idx + 1) % period)
        {
            const int next = (idx + 1) % period;
            const float out = line[(size_t) idx];
            line[(size_t) idx] = 0.996f * 0.5f * (line[(size_t) idx] + line[(size_t) next]);
            b.addSample (0, start + i, out * 0.12f);
        }
    }
    return b;
}

struct Stats { float peak = 0, rms = 0; bool finite = true; };

static Stats render (VoltaProcessor& p, const juce::AudioBuffer<float>& in, juce::AudioBuffer<float>& out, int block)
{
    out.setSize (2, in.getNumSamples());
    juce::AudioBuffer<float> io (2, block);
    juce::MidiBuffer midi;
    Stats s; double sum = 0;
    for (int pos = 0; pos < in.getNumSamples(); pos += block)
    {
        const int n = juce::jmin (block, in.getNumSamples() - pos);
        io.setSize (2, n, false, false, true);
        io.clear();
        io.copyFrom (0, 0, in, 0, pos, n);
        p.processBlock (io, midi);
        for (int ch = 0; ch < 2; ++ch) out.copyFrom (ch, pos, io, ch, 0, n);
    }
    for (int i = 0; i < out.getNumSamples(); ++i)
    {
        const float v = out.getSample (0, i);
        if (! std::isfinite (v)) s.finite = false;
        s.peak = juce::jmax (s.peak, std::abs (v));
        sum += (double) v * v;
    }
    s.rms = (float) std::sqrt (sum / out.getNumSamples());
    return s;
}

static void writeWav (const juce::File& f, const juce::AudioBuffer<float>& b, double sr)
{
    f.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> os (f.createOutputStream());
    auto writer = wav.createWriterFor (os, juce::AudioFormatWriterOptions().withSampleRate (sr).withNumChannels (2).withBitsPerSample (24));
    if (writer) writer->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const double sr = 48000.0;
    const int block = 128;
    const juce::File outDir = argc > 2 ? juce::File (argv[2]) : juce::File::getCurrentWorkingDirectory();
    outDir.createDirectory();

    VoltaProcessor p;
    p.setPlayConfigDetails (1, 2, sr, block);
    p.prepareToPlay (sr, block);
    const auto guitar = makeGuitar (sr, 4.0);
    juce::AudioBuffer<float> out;
    int failures = 0;

    auto check = [&] (const juce::String& name, Stats s)
    {
        const bool ok = s.finite && s.peak > 0.005f && s.peak < 4.0f;
        std::printf ("%-34s peak %6.3f  rms %6.4f  %s\n", name.toRawUTF8(), s.peak, s.rms, ok ? "OK" : "PROBLEMA");
        if (! ok) ++failures;
        writeWav (outDir.getChildFile (name.replaceCharacter (' ', '_') + ".wav"), out, sr);
    };

    for (int i = 0; i < 3; ++i)
    {
        p.applyPreset (i);
        check (juce::String ("preset ") + volta::presets()[(size_t) i].name, render (p, guitar, out, block));
    }

    // Ogni pedale da solo, con ampli spento
    p.apvts.getParameter (volta::ids::ampOn)->setValueNotifyingHost (0.0f);
    for (int k = 0; k < volta::numPedals; ++k)
    {
        for (int j = 0; j < volta::numPedals; ++j)
            p.apvts.getParameter (volta::pid (volta::pedals()[(size_t) j].id, "on"))->setValueNotifyingHost (j == k ? 1.0f : 0.0f);
        render (p, guitar, out, block);   // un giro per far finire la dissolvenza
        check (juce::String ("solo ") + volta::pedals()[(size_t) k].name, render (p, guitar, out, block));
    }

    // Ordine diverso: tutto dopo l'ampli
    p.applyPreset (2);
    p.setOrder ({ volta::Amp, volta::Gate, volta::Comp, volta::Drive, volta::Fuzz, volta::Chorus, volta::Delay, volta::Reverb });
    check ("ordine tutto POST", render (p, guitar, out, block));
    p.setOrder ({ volta::Gate, volta::Comp, volta::Drive, volta::Fuzz, volta::Amp, volta::Chorus, volta::Delay, volta::Reverb });

    // Profilo NAM vero
    if (argc > 1)
    {
        const auto err = p.loadAmpModel (1, juce::File (argv[1]));
        std::printf ("Caricamento NAM: %s\n", err.isEmpty() ? "ok" : err.toRawUTF8());
        if (err.isNotEmpty()) ++failures;
        p.applyPreset (1);
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        const auto s = render (p, guitar, out, block);
        const auto ms = juce::Time::getMillisecondCounterHiRes() - t0;
        check ("NAM Blues Crunch", s);
        std::printf ("Carico CPU con NAM: %.1f%% di un core (4 s di audio in %.0f ms)\n", ms / 40.0, ms);
    }

    // Stato salvato e ricaricato
    juce::MemoryBlock state;
    p.getStateInformation (state);
    VoltaProcessor p2;
    p2.setStateInformation (state.getData(), (int) state.getSize());
    const bool sameOrder = p2.getOrder() == p.getOrder();
    std::printf ("Salvataggio/ripristino stato: %s\n", sameOrder ? "OK" : "PROBLEMA");
    if (! sameOrder) ++failures;

    // Fotografia dell'interfaccia
    {
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        ed->setSize (VoltaEditor::designW, VoltaEditor::designH);
        // Simula il trascinamento del Gate dopo l'ampli (sulla pedaliera)
        std::function<volta::ui::Pedalboard* (juce::Component*)> findBoard = [&] (juce::Component* c) -> volta::ui::Pedalboard*
        {
            if (auto* b = dynamic_cast<volta::ui::Pedalboard*> (c)) return b;
            for (auto* child : c->getChildren()) if (auto* b = findBoard (child)) return b;
            return nullptr;
        };
        if (auto* board = findBoard (ed.get()))
        {
            juce::Component* gate = nullptr; juce::Component* ampBlock = nullptr;
            for (auto* child : board->getChildren())
                if (auto* item = dynamic_cast<volta::ui::BoardItem*> (child))
                {
                    if (item->slot == volta::Gate) gate = child;
                    if (item->slot == volta::Amp)  ampBlock = child;
                }
            auto src = juce::Desktop::getInstance().getMainMouseSource();
            auto ev = [&] (juce::Point<float> posInBoard, bool dragged)
            {
                const auto local = posInBoard - gate->getPosition().toFloat();
                return juce::MouseEvent (src, local, {}, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, gate, gate, juce::Time::getCurrentTime(),
                                         juce::Point<float> (20, 20), juce::Time::getCurrentTime(), 1, dragged);
            };
            const auto startPos = gate->getPosition().toFloat() + juce::Point<float> (20, 20);
            board->startDrag (*dynamic_cast<volta::ui::BoardItem*> (gate), ev (startPos, false));
            const float target = (float) ampBlock->getRight() + 30.0f;
            for (float x = startPos.x; x <= target; x += 15.0f)
                board->dragTo (*dynamic_cast<volta::ui::BoardItem*> (gate), ev ({ x, startPos.y }, true));
            board->endDrag (*dynamic_cast<volta::ui::BoardItem*> (gate));
            const auto o = p.getOrder();
            juce::String s; for (auto v : o) s << v << " ";
            const bool ok = std::find (o.begin(), o.end(), (int) volta::Gate) > std::find (o.begin(), o.end(), (int) volta::Amp);
            std::printf ("Trascinamento Gate dopo l'ampli: ordine %s-> %s\n", s.toRawUTF8(), ok ? "OK" : "PROBLEMA");
            if (! ok) ++failures;
            juce::Desktop::getInstance().getAnimator().cancelAllAnimations (true);
        }
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        juce::PNGImageFormat png;
        auto f = outDir.getChildFile ("interfaccia.png");
        f.deleteFile();
        if (auto os = f.createOutputStream()) png.writeImageToStream (img, *os);
    }

    std::printf ("%s\n", failures == 0 ? "TUTTI I TEST SUPERATI" : "CI SONO PROBLEMI");
    return failures == 0 ? 0 : 1;
}
