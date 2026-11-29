#pragma once

#include "PluginProcessor.h"
#include "ui/Theme.h"
#include "ui/NeuralCore.h"
#include "ui/ParamControl.h"
#include "ui/ChatPanel.h"

namespace synthinking
{
/** Navegador de presets: categoría + preset + anterior/siguiente. */
class PresetBrowser : public juce::Component, private juce::Timer
{
public:
    explicit PresetBrowser (SynthinkingAudioProcessor& p);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void fillPresetsForCategory (int categoryIndex);
    void step (int delta);

    SynthinkingAudioProcessor& processor;
    juce::ComboBox category, preset;
    juce::TextButton prev { "<" }, next { ">" }, random { "RND" };
    juce::Array<int> shownIndices;
    int lastPreset = -1;
};

/** Contenido a tamaño de diseño (se escala entero con el editor). */
class MainContent : public juce::Component
{
public:
    static constexpr int kWidth = 1440, kHeight = 800;

    explicit MainContent (SynthinkingAudioProcessor& p);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void showPage (int index);

    SynthinkingAudioProcessor& processor;
    NeuralCore core;
    PresetBrowser presets;
    SectionPage synthPage, fxPage;
    ChatPanel chat;
    juce::TextButton synthTab { "SYNTH ENGINE" }, fxTab { "FX RACK" };
    ParamControl mode, octave;
    juce::Rectangle<int> logoArea, statusArea;
};
} // namespace synthinking

class SynthinkingAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit SynthinkingAudioProcessorEditor (SynthinkingAudioProcessor&);
    ~SynthinkingAudioProcessorEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    synthinking::theme::NeonLookAndFeel lookAndFeel;
    synthinking::MainContent content;
    juce::TooltipWindow tooltips { this, 600 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SynthinkingAudioProcessorEditor)
};
