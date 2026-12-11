#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <vector>

// Descrizione di tutto ciò che si regola in Volta: pedali, ampli, cabinet e preset.
// Ogni manopola è un parametro da 0 a 1 (mostrato come 0-10 nell'interfaccia).
namespace volta
{
// Gli 8 elementi che si possono mettere in fila sulla pedaliera.
// L'ampli (con il cabinet) è un elemento come gli altri: ciò che sta prima è PRE, ciò che sta dopo è POST.
enum Slot : int { Gate = 0, Comp, Drive, Fuzz, Chorus, Delay, Reverb, Amp, NumSlots };
constexpr int numPedals = 7;

struct KnobInfo   { const char* id; const char* label; float def; };
struct PedalInfo  { const char* id; const char* name; const char* sub; juce::uint32 colour; juce::uint32 ink; std::vector<KnobInfo> knobs; bool defaultOn; };
struct AmpInfo    { const char* id; const char* name; const char* sub; juce::uint32 panel, ink, ink2, arc; };
struct CabInfo    { const char* name; };

inline const std::array<PedalInfo, numPedals>& pedals()
{
    static const std::array<PedalInfo, numPedals> p {{
        { "gate",   "Gate",    "Noise gate",         0xff3a3f47, 0xfff2f0ea, { { "thresh", "Thresh", 0.4f }, { "release", "Decay", 0.4f } }, true },
        { "comp",   "Squeeze", "Compressore",        0xff2f6fdb, 0xffffffff, { { "comp", "Comp", 0.5f }, { "level", "Level", 0.5f } }, false },
        { "drive",  "Drive",   "Overdrive tipo TS9", 0xff2e7d3e, 0xffffffff, { { "drive", "Drive", 0.4f }, { "tone", "Tone", 0.5f }, { "level", "Level", 0.7f } }, true },
        { "fuzz",   "Fuzz",    "Fuzz al germanio",   0xffd9662b, 0xff1a1a1a, { { "fuzz", "Fuzz", 0.8f }, { "vol", "Vol", 0.5f } }, false },
        { "chorus", "Chorus",  "Chorus analogico",   0xff6ec3e0, 0xff0f1a20, { { "rate", "Rate", 0.4f }, { "depth", "Depth", 0.5f } }, false },
        { "delay",  "Echo",    "Delay analogico",    0xffd4ae3a, 0xff1a1408, { { "time", "Time", 0.4f }, { "rep", "Rep", 0.35f }, { "mix", "Mix", 0.3f } }, true },
        { "reverb", "Hall",    "Riverbero",          0xff6b43b8, 0xffffffff, { { "decay", "Size", 0.5f }, { "tone", "Tone", 0.5f }, { "mix", "Mix", 0.25f } }, true },
    }};
    return p;
}

inline const std::array<AmpInfo, 2>& amps()
{
    static const std::array<AmpInfo, 2> a {{
        { "velvet", "Velvet 65", "Clean, stile americano",   0xffcdd0d4, 0xff15171a, 0xff3a3d44, 0xffc2410c },
        { "brit",   "Brit 800",  "Crunch, stile britannico", 0xffc9a54c, 0xff1a1408, 0xff3d3216, 0xff2a1f05 },
    }};
    return a;
}

inline const std::array<KnobInfo, 6>& ampKnobs()
{
    static const std::array<KnobInfo, 6> k {{
        { "gain", "Gain", 0.5f }, { "bass", "Bass", 0.5f }, { "middle", "Middle", 0.5f },
        { "treble", "Treble", 0.5f }, { "presence", "Presence", 0.5f }, { "master", "Master", 0.6f },
    }};
    return k;
}

inline const std::array<CabInfo, 3>& cabs()
{
    static const std::array<CabInfo, 3> c {{ { "2x12 Open back" }, { "4x12 Closed" }, { "1x12 Vintage" } }};
    return c;
}

// Identificativi dei parametri, es. "drive_tone", "brit_gain", "delay_on"
inline juce::String pid (const juce::String& owner, const juce::String& what) { return owner + "_" + what; }

namespace ids
{
    inline const juce::String input     { "input" };
    inline const juce::String master    { "master" };
    inline const juce::String ampSelect { "amp_select" };
    inline const juce::String ampOn     { "amp_on" };
    inline const juce::String cabSelect { "cab_select" };
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    int version = 1;

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ids::input, version }, "Input",
                                                       NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f,
                                                       AudioParameterFloatAttributes().withLabel ("dB")));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ids::master, version }, "Master",
                                                       NormalisableRange<float> (0.0f, 1.0f), 0.7f));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ids::ampSelect, version }, "Ampli",
                                                        StringArray { amps()[0].name, amps()[1].name }, 1));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ids::ampOn, version }, "Ampli acceso", true));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ids::cabSelect, version }, "Cabinet",
                                                        StringArray { cabs()[0].name, cabs()[1].name, cabs()[2].name }, 1));

    for (auto& amp : amps())
        for (auto& k : ampKnobs())
            layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pid (amp.id, k.id), version },
                                                               String (amp.name) + " " + k.label,
                                                               NormalisableRange<float> (0.0f, 1.0f), k.def));

    for (auto& p : pedals())
    {
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { pid (p.id, "on"), version },
                                                          String (p.name) + " On", p.defaultOn));
        for (auto& k : p.knobs)
            layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pid (p.id, k.id), version },
                                                               String (p.name) + " " + k.label,
                                                               NormalisableRange<float> (0.0f, 1.0f), k.def));
    }
    return layout;
}

// Preset di fabbrica: quale ampli e quali pedali accesi
struct Preset { const char* name; int amp; std::array<bool, numPedals> on; };

inline const std::array<Preset, 3>& presets()
{
    //                                               gate   comp   drive  fuzz   chorus delay  reverb
    static const std::array<Preset, 3> p {{
        { "Clean Sparkle", 0, { false, true,  false, false, true,  true,  true } },
        { "Blues Crunch",  1, { true,  false, true,  false, false, true,  true } },
        { "Lead",          1, { true,  false, true,  true,  false, true,  true } },
    }};
    return p;
}
} // namespace volta
