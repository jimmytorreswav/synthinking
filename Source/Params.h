#pragma once
// Synthinking - definición central de parámetros. La misma tabla alimenta el APVTS,
// la interfaz, el generador de presets y las herramientas del asistente IA.

#include <juce_audio_processors/juce_audio_processors.h>

namespace synthinking
{
struct ParamSpec
{
    enum class Kind { floating, integer, choice, boolean };

    juce::String id, name, section, unit, description;
    Kind kind = Kind::floating;
    float min = 0.0f, max = 1.0f, def = 0.0f, centre = 0.0f; // centre: valor en el centro del recorrido (0 = lineal)
    juce::StringArray choices;
    bool inPresets = true; // los parámetros de entrada/salida no los cambian los presets
};

const std::vector<ParamSpec>& getParamSpecs();
const ParamSpec* findSpec (const juce::String& id);
juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

/** Formatea un valor plano con su unidad (para UI y para la IA). */
juce::String formatValue (const ParamSpec& spec, float value);

namespace Scales
{
    const juce::StringArray& names();
    int mask (int scaleIndex); // bits 0..11 = grados permitidos
}

namespace DelayDivisions
{
    const juce::StringArray& names();
    float beats (int index); // duración en negras
}
} // namespace synthinking
