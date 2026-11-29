#pragma once
// Synthinking - banco de 1000 presets de fábrica (10 categorías x 100).
// Se generan de forma determinista: siempre los mismos nombres y sonidos.

#include <juce_core/juce_core.h>
#include <map>

namespace synthinking
{
struct Preset
{
    juce::String name, category;
    juce::StringArray tags;
    std::map<juce::String, float> values; // id -> valor plano (solo parámetros de preset)

    juce::String getDisplayName() const { return category + " / " + name; }
};

class PresetBank
{
public:
    static const PresetBank& get();

    int size() const { return (int) presets.size(); }
    const Preset& operator[] (int index) const { return presets[(size_t) juce::jlimit (0, size() - 1, index)]; }
    const juce::StringArray& getCategories() const { return categories; }
    juce::Array<int> getIndicesForCategory (const juce::String& category) const;

    /** Búsqueda por palabras (nombre, categoría, tags). category vacío = todas. */
    juce::Array<int> search (const juce::String& query, const juce::String& category, int limit) const;

    juce::StringArray getAllTags() const;

private:
    PresetBank();
    std::vector<Preset> presets;
    juce::StringArray categories;
};
} // namespace synthinking
