#pragma once
// Synthinking - motor completo: tracker -> synth -> vocoder -> formantes ->
// distorsión (2x OS) -> bitcrusher -> chorus -> delay -> reverb -> mezcla.

#include <juce_dsp/juce_dsp.h>
#include "dsp/Tracker.h"
#include "dsp/MonoSynth.h"
#include "dsp/Effects.h"
#include <atomic>

namespace synthinking
{
struct EngineParams
{
    InputMode mode = InputMode::guitar;
    float inGainDb = 0, gateDb = -50, sensitivity = 0.35f;
    float octave = 0, semi = 0, tuneAmt = 0;
    int key = 0, scale = 0;
    bool legato = true;
    SynthParams synth;
    float vocMix = 0, vocShift = 0, vocRelease = 40;
    float fmtMix = 0, fmtVowel = 0, fmtShift = 0, fmtReso = 0.4f, lfoVowel = 0;
    DistType distType = DistType::soft;
    float distDrive = 0.3f, distTone = 0.7f, distMix = 0;
    float crBits = 8, crRate = 0.2f, crMix = 0;
    float choMix = 0, choDepth = 0.4f, choRate = 0.8f;
    float dlyMix = 0, dlyTimeMs = 350, dlyFb = 0.35f;
    bool dlySync = true, dlyPing = true;
    int dlyDiv = 4;
    float revMix = 0, revSize = 0.6f, revDamp = 0.5f;
    float dryDb = -60, synthDb = 0, outDb = 0;
};

/** Datos para la interfaz (escritos en el hilo de audio, leídos en el de UI). */
struct EngineTelemetry
{
    std::atomic<float> frequency { 0 }, targetMidi { 0 }, levelDb { -120 }, confidence { 0 }, outputLevel { 0 };
    std::atomic<bool> gate { false };
    static constexpr int kScopeSize = 1024;
    float scope[kScopeSize] {};
    std::atomic<int> scopeWrite { 0 };
};

class Engine
{
public:
    Engine();
    void prepare (double sampleRate, int maxBlockSize);
    void reset();
    void setParams (const EngineParams& p);

    /** Procesa in-place. numInputChannels: canales con señal de entrada válida. */
    void process (juce::AudioBuffer<float>& buffer, int numInputChannels, double bpm);

    EngineTelemetry& getTelemetry() { return telemetry; }
    int getLatencySamples() const;

private:
    void processChunk (juce::AudioBuffer<float>& buffer, int start, int n, int numInputChannels, double bpm);
    float quantizePitch (float midi) const;

    double fs = 48000.0;
    int maxBlock = 512;
    EngineParams params;

    Tracker tracker;
    MonoSynth synth;
    Vocoder vocoder;
    FormantFilter formant;
    Distortion distortion;
    BitCrusher crusher;
    StereoDelay delay;
    juce::dsp::Chorus<float> chorus;
    juce::Reverb reverb;
    juce::dsp::Oversampling<float> oversampler { 2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, false };

    juce::AudioBuffer<float> synthBuf, dryBuf;
    std::vector<float> modBuf, lfoBuf;
    juce::SmoothedValue<float> inGain, dryGain, synthGain, outGain;

    int currentNote = -1000, candidateNote = -1000, candidateCount = 0;
    EngineTelemetry telemetry;
};
} // namespace synthinking
