#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine.h"
#include "Params.h"
#include "PresetBank.h"
#include "ai/ChatAgent.h"
#include <unordered_map>

class SynthinkingAudioProcessor : public juce::AudioProcessor,
                                  public synthinking::ChatToolHost
{
public:
    SynthinkingAudioProcessor();
    ~SynthinkingAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Synthinking"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset.load(); }
    void setCurrentProgram (int index) override { applyPreset (index); }
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Presets
    void applyPreset (int index);
    int getCurrentPresetIndex() const { return currentPreset.load(); }

    // Asistente IA
    juce::String executeTool (const juce::String& name, const juce::var& input, bool& isError) override;
    juce::String getToolReference() const override;
    synthinking::ChatAgent& getChat() { return *chat; }

    synthinking::EngineTelemetry& getTelemetry() { return engine.getTelemetry(); }
    juce::AudioProcessorValueTreeState apvts;

private:
    float get (const char* id) const;
    synthinking::EngineParams readParams() const;
    juce::String setParameterFromText (const juce::String& id, const juce::String& text, bool& ok);
    juce::String describeState() const;

    synthinking::Engine engine;
    std::unordered_map<std::string, std::atomic<float>*> raw;
    std::atomic<int> currentPreset { 0 };
    std::unique_ptr<synthinking::ChatAgent> chat;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SynthinkingAudioProcessor)
};
