#include "Params.h"

namespace synthinking
{
namespace
{
using K = ParamSpec::Kind;

ParamSpec f (const char* id, const char* name, const char* section, float mn, float mx, float def,
             const char* unit, const char* desc, float centre = 0.0f, bool inPresets = true)
{
    ParamSpec s;
    s.id = id; s.name = name; s.section = section; s.unit = unit; s.description = desc;
    s.kind = K::floating; s.min = mn; s.max = mx; s.def = def; s.centre = centre; s.inPresets = inPresets;
    return s;
}

ParamSpec i (const char* id, const char* name, const char* section, int mn, int mx, int def,
             const char* unit, const char* desc, bool inPresets = true)
{
    auto s = f (id, name, section, (float) mn, (float) mx, (float) def, unit, desc, 0.0f, inPresets);
    s.kind = K::integer;
    return s;
}

ParamSpec c (const char* id, const char* name, const char* section, juce::StringArray choices, int def,
             const char* desc, bool inPresets = true)
{
    auto s = f (id, name, section, 0.0f, (float) (choices.size() - 1), (float) def, "", desc, 0.0f, inPresets);
    s.kind = K::choice;
    s.choices = std::move (choices);
    return s;
}

ParamSpec b (const char* id, const char* name, const char* section, bool def, const char* desc, bool inPresets = true)
{
    auto s = f (id, name, section, 0.0f, 1.0f, def ? 1.0f : 0.0f, "", desc, 0.0f, inPresets);
    s.kind = K::boolean;
    return s;
}

const juce::StringArray waves { "Saw", "Square", "Pulse", "Triangle", "Sine" };

std::vector<ParamSpec> buildSpecs()
{
    std::vector<ParamSpec> v;
    // INPUT (no incluidos en presets)
    v.push_back (c ("mode", "Source", "Input", { "Bass", "Guitar", "Voice" }, 1, "Instrumento de entrada; ajusta el rango del detector de tono", false));
    v.push_back (f ("inGain", "Input Gain", "Input", -24, 24, 0, "dB", "Ganancia de entrada", 0, false));
    v.push_back (f ("gate", "Gate", "Input", -80, -10, -50, "dB", "Umbral por debajo del cual el synth no suena", 0, false));
    v.push_back (f ("sens", "Sensitivity", "Input", 0, 1, 0.35f, "%", "Sensibilidad del detector de tono (alto = más permisivo)", 0, false));
    // PITCH
    v.push_back (i ("octave", "Octave", "Pitch", -3, 3, 0, "oct", "Transposición por octavas (bajo -> lead: +1/+2)", false));
    v.push_back (i ("semi", "Semitones", "Pitch", -12, 12, 0, "st", "Transposición en semitonos"));
    v.push_back (f ("tuneAmt", "Hard Tune", "Pitch", 0, 1, 0, "%", "Cuánto se corrige el tono hacia la escala (100% = efecto robótico)"));
    v.push_back (c ("key", "Key", "Pitch", { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 0, "Tónica de la escala del Hard Tune"));
    v.push_back (c ("scale", "Scale", "Pitch", Scales::names(), 0, "Escala del Hard Tune"));
    v.push_back (f ("glide", "Glide", "Pitch", 0, 1000, 30, "ms", "Portamento entre notas", 100));
    v.push_back (b ("legato", "Legato", "Pitch", true, "Si está activo, los cambios de nota no redisparan las envolventes"));
    // OSC 1
    v.push_back (c ("o1Wave", "Osc1 Wave", "Osc 1", waves, 0, "Forma de onda del oscilador 1"));
    v.push_back (i ("o1Voices", "Unison", "Osc 1", 1, 7, 1, "", "Voces de unison (supersaw)"));
    v.push_back (f ("o1Detune", "Detune", "Osc 1", 0, 1, 0.3f, "%", "Desafinación entre voces de unison"));
    v.push_back (f ("o1Spread", "Spread", "Osc 1", 0, 1, 0.6f, "%", "Apertura estéreo del unison"));
    v.push_back (f ("o1Level", "Osc1 Level", "Osc 1", 0, 1, 0.8f, "%", "Nivel del oscilador 1"));
    // OSC 2
    v.push_back (c ("o2Wave", "Osc2 Wave", "Osc 2", waves, 1, "Forma de onda del oscilador 2"));
    v.push_back (f ("o2Level", "Osc2 Level", "Osc 2", 0, 1, 0, "%", "Nivel del oscilador 2"));
    v.push_back (i ("o2Oct", "Osc2 Oct", "Osc 2", -2, 2, 0, "oct", "Octava del oscilador 2"));
    v.push_back (i ("o2Semi", "Osc2 Semi", "Osc 2", -12, 12, 0, "st", "Semitonos del oscilador 2"));
    v.push_back (f ("o2Fine", "Osc2 Fine", "Osc 2", -50, 50, 0, "ct", "Afinación fina del oscilador 2"));
    v.push_back (f ("ring", "Ring Mod", "Osc 2", 0, 1, 0, "%", "Modulación en anillo osc1 x osc2 (metálico)"));
    v.push_back (f ("subLevel", "Sub", "Osc 2", 0, 1, 0, "%", "Sub-oscilador senoidal una octava abajo"));
    v.push_back (f ("noise", "Noise", "Osc 2", 0, 1, 0, "%", "Ruido blanco (aire, soplo)"));
    // FILTER
    v.push_back (c ("fType", "Filter Type", "Filter", { "LP 24", "LP 12", "BP 12", "HP 12" }, 0, "Tipo de filtro ladder"));
    v.push_back (f ("cutoff", "Cutoff", "Filter", 20, 20000, 2500, "Hz", "Frecuencia de corte", 1000));
    v.push_back (f ("reso", "Resonance", "Filter", 0, 1, 0.25f, "%", "Resonancia (auto-oscila cerca de 100%)"));
    v.push_back (f ("fDrive", "Filter Drive", "Filter", 0, 1, 0.1f, "%", "Saturación del filtro"));
    v.push_back (f ("fEnv", "Env Amount", "Filter", -1, 1, 0.3f, "%", "Cantidad de envolvente de filtro (+-6 octavas)"));
    v.push_back (f ("keyTrk", "Key Track", "Filter", 0, 1, 0.5f, "%", "El corte sigue la nota"));
    v.push_back (f ("dynCut", "Dyn > Cutoff", "Filter", 0, 1, 0.3f, "%", "La dinámica de la interpretación abre el filtro"));
    // FILTER ENV
    v.push_back (f ("fA", "F.Attack", "Filter Env", 0.5f, 10000, 5, "ms", "Ataque envolvente filtro", 300));
    v.push_back (f ("fD", "F.Decay", "Filter Env", 0.5f, 10000, 400, "ms", "Decay envolvente filtro", 300));
    v.push_back (f ("fS", "F.Sustain", "Filter Env", 0, 1, 0.3f, "%", "Sustain envolvente filtro"));
    v.push_back (f ("fR", "F.Release", "Filter Env", 0.5f, 10000, 300, "ms", "Release envolvente filtro", 300));
    // AMP ENV
    v.push_back (f ("aA", "Attack", "Amp Env", 0.5f, 10000, 3, "ms", "Ataque de amplitud", 300));
    v.push_back (f ("aD", "Decay", "Amp Env", 0.5f, 10000, 300, "ms", "Decay de amplitud", 300));
    v.push_back (f ("aS", "Sustain", "Amp Env", 0, 1, 1, "%", "Sustain de amplitud"));
    v.push_back (f ("aR", "Release", "Amp Env", 0.5f, 10000, 150, "ms", "Release de amplitud", 300));
    v.push_back (f ("ampDyn", "Dynamics", "Amp Env", 0, 1, 0.7f, "%", "Cuánto sigue el volumen a la dinámica de entrada"));
    // LFO
    v.push_back (c ("lfoWave", "LFO Wave", "LFO", { "Sine", "Triangle", "Saw", "Square", "S&H" }, 0, "Forma del LFO"));
    v.push_back (f ("lfoRate", "LFO Rate", "LFO", 0.05f, 20, 5, "Hz", "Velocidad del LFO", 3));
    v.push_back (f ("lfoPitch", "Vibrato", "LFO", 0, 100, 0, "ct", "LFO -> tono (vibrato)"));
    v.push_back (f ("lfoCut", "LFO > Cutoff", "LFO", 0, 1, 0, "%", "LFO -> corte del filtro (wobble)"));
    v.push_back (f ("lfoVowel", "LFO > Vowel", "LFO", 0, 1, 0, "%", "LFO -> vocal del filtro de formantes"));
    // VOCODER
    v.push_back (f ("vocMix", "Vocoder", "Vocoder", 0, 1, 0, "%", "Mezcla del vocoder (la entrada articula el synth)"));
    v.push_back (f ("vocShift", "Formant Shift", "Vocoder", -12, 12, 0, "st", "Desplazamiento de formantes del vocoder"));
    v.push_back (f ("vocRel", "Voc Release", "Vocoder", 5, 300, 40, "ms", "Suavidad del seguimiento de bandas", 60));
    // FORMANT FILTER
    v.push_back (f ("fmtMix", "Formant Mix", "Formant", 0, 1, 0, "%", "Mezcla del filtro de formantes (vocales)"));
    v.push_back (f ("fmtVowel", "Vowel", "Formant", 0, 1, 0, "A-U", "Vocal: 0=A 0.25=E 0.5=I 0.75=O 1=U"));
    v.push_back (f ("fmtShift", "Fmt Shift", "Formant", -12, 12, 0, "st", "Desplazamiento del formante (voz más grande/pequeña)"));
    v.push_back (f ("fmtReso", "Fmt Reso", "Formant", 0, 1, 0.4f, "%", "Resonancia de los formantes"));
    // DISTORTION
    v.push_back (c ("distType", "Dist Type", "Distortion", { "Soft", "Hard", "Fold", "Tube", "Rectify" }, 0, "Tipo de distorsión (sobremuestreada 2x)"));
    v.push_back (f ("distDrive", "Drive", "Distortion", 0, 1, 0.3f, "%", "Cantidad de distorsión"));
    v.push_back (f ("distTone", "Tone", "Distortion", 0, 1, 0.7f, "%", "Brillo tras la distorsión"));
    v.push_back (f ("distMix", "Dist Mix", "Distortion", 0, 1, 0, "%", "Mezcla de la distorsión"));
    // CRUSHER
    v.push_back (f ("crBits", "Bits", "Crusher", 1, 16, 8, "bit", "Resolución en bits"));
    v.push_back (f ("crRate", "Downsample", "Crusher", 0, 1, 0.2f, "%", "Reducción de frecuencia de muestreo"));
    v.push_back (f ("crMix", "Crush Mix", "Crusher", 0, 1, 0, "%", "Mezcla del bitcrusher"));
    // CHORUS
    v.push_back (f ("choMix", "Chorus", "Chorus", 0, 1, 0, "%", "Mezcla del chorus"));
    v.push_back (f ("choDepth", "Ch Depth", "Chorus", 0, 1, 0.4f, "%", "Profundidad del chorus"));
    v.push_back (f ("choRate", "Ch Rate", "Chorus", 0.05f, 5, 0.8f, "Hz", "Velocidad del chorus", 1));
    // DELAY
    v.push_back (f ("dlyMix", "Delay", "Delay", 0, 1, 0, "%", "Mezcla del delay"));
    v.push_back (b ("dlySync", "Sync", "Delay", true, "Sincroniza el delay al tempo del DAW"));
    v.push_back (c ("dlyDiv", "Division", "Delay", DelayDivisions::names(), 4, "División rítmica con Sync"));
    v.push_back (f ("dlyTime", "Time", "Delay", 10, 2000, 350, "ms", "Tiempo de delay sin Sync", 400));
    v.push_back (f ("dlyFb", "Feedback", "Delay", 0, 0.95f, 0.35f, "%", "Realimentación del delay"));
    v.push_back (b ("dlyPing", "Ping-Pong", "Delay", true, "Delay alternando izquierda/derecha"));
    // REVERB
    v.push_back (f ("revMix", "Reverb", "Reverb", 0, 1, 0, "%", "Mezcla de reverb"));
    v.push_back (f ("revSize", "Size", "Reverb", 0, 1, 0.6f, "%", "Tamaño de la sala"));
    v.push_back (f ("revDamp", "Damping", "Reverb", 0, 1, 0.5f, "%", "Amortiguación de agudos"));
    // OUTPUT (no incluidos en presets)
    v.push_back (f ("dry", "Dry", "Output", -60, 0, -60, "dB", "Nivel de la señal original (-60 = apagada)", 0, false));
    v.push_back (f ("synthLvl", "Synth", "Output", -36, 12, 0, "dB", "Nivel del synth"));
    v.push_back (f ("outGain", "Output", "Output", -24, 12, 0, "dB", "Ganancia de salida", 0, false));
    return v;
}
} // namespace

const std::vector<ParamSpec>& getParamSpecs()
{
    static const std::vector<ParamSpec> specs = buildSpecs();
    return specs;
}

const ParamSpec* findSpec (const juce::String& id)
{
    for (auto& s : getParamSpecs())
        if (s.id == id) return &s;
    return nullptr;
}

juce::String formatValue (const ParamSpec& s, float v)
{
    switch (s.kind)
    {
        case K::choice:  return s.choices[juce::jlimit (0, s.choices.size() - 1, (int) std::lround (v))];
        case K::boolean: return v >= 0.5f ? "On" : "Off";
        case K::integer:
        {
            const int n = (int) std::lround (v);
            return (n > 0 && s.min < 0 ? "+" : "") + juce::String (n) + (s.unit.isNotEmpty() ? " " + s.unit : "");
        }
        case K::floating: break;
    }

    if (s.unit == "%")   return juce::String (juce::roundToInt (v * 100.0f)) + " %";
    if (s.unit == "Hz")  return v >= 1000.0f ? juce::String (v / 1000.0f, 2) + " kHz" : (v < 10 ? juce::String (v, 2) : juce::String (juce::roundToInt (v))) + " Hz";
    if (s.unit == "ms")  return v >= 1000.0f ? juce::String (v / 1000.0f, 2) + " s" : (v < 10 ? juce::String (v, 1) : juce::String (juce::roundToInt (v))) + " ms";
    if (s.unit == "dB")  return (s.id == "dry" && v <= -59.9f) ? juce::String ("Off") : juce::String (v, 1) + " dB";
    if (s.unit == "A-U")
    {
        static const char* vowels[] = { "A", "E", "I", "O", "U" };
        return vowels[juce::jlimit (0, 4, juce::roundToInt (v * 4.0f))];
    }
    if (s.unit == "bit") return juce::String (v, 1) + " bit";
    return juce::String (v, 1) + (s.unit.isNotEmpty() ? " " + s.unit : "");
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (auto& s : getParamSpecs())
    {
        const juce::ParameterID pid { s.id, 1 };
        switch (s.kind)
        {
            case K::choice:
                layout.add (std::make_unique<juce::AudioParameterChoice> (pid, s.name, s.choices, (int) s.def));
                break;
            case K::boolean:
                layout.add (std::make_unique<juce::AudioParameterBool> (pid, s.name, s.def >= 0.5f));
                break;
            case K::integer:
            {
                auto spec = s;
                layout.add (std::make_unique<juce::AudioParameterInt> (pid, s.name, (int) s.min, (int) s.max, (int) s.def,
                    juce::AudioParameterIntAttributes().withStringFromValueFunction ([spec] (int v, int) { return formatValue (spec, (float) v); })));
                break;
            }
            case K::floating:
            {
                juce::NormalisableRange<float> range (s.min, s.max);
                if (s.centre > 0.0f) range.setSkewForCentre (s.centre);
                auto spec = s;
                layout.add (std::make_unique<juce::AudioParameterFloat> (pid, s.name, range, s.def,
                    juce::AudioParameterFloatAttributes().withStringFromValueFunction ([spec] (float v, int) { return formatValue (spec, v); })));
                break;
            }
        }
    }
    return layout;
}

namespace Scales
{
const juce::StringArray& names()
{
    static const juce::StringArray n { "Chromatic", "Major", "Minor", "Dorian", "Phrygian", "Mixolydian",
                                       "Harm Minor", "Maj Penta", "Min Penta", "Blues" };
    return n;
}

int mask (int index)
{
    static const std::vector<std::vector<int>> degrees {
        { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 }, { 0, 2, 4, 5, 7, 9, 11 }, { 0, 2, 3, 5, 7, 8, 10 },
        { 0, 2, 3, 5, 7, 9, 10 }, { 0, 1, 3, 5, 7, 8, 10 }, { 0, 2, 4, 5, 7, 9, 10 }, { 0, 2, 3, 5, 7, 8, 11 },
        { 0, 2, 4, 7, 9 }, { 0, 3, 5, 7, 10 }, { 0, 3, 5, 6, 7, 10 } };
    int m = 0;
    for (int d : degrees[(size_t) juce::jlimit (0, (int) degrees.size() - 1, index)]) m |= 1 << d;
    return m;
}
} // namespace Scales

namespace DelayDivisions
{
const juce::StringArray& names()
{
    static const juce::StringArray n { "1/2", "1/4", "1/4 D", "1/4 T", "1/8", "1/8 D", "1/8 T", "1/16", "1/16 D" };
    return n;
}
float beats (int index)
{
    static const float b[] = { 2.0f, 1.0f, 1.5f, 2.0f / 3.0f, 0.5f, 0.75f, 1.0f / 3.0f, 0.25f, 0.375f };
    return b[juce::jlimit (0, 8, index)];
}
} // namespace DelayDivisions
} // namespace synthinking
