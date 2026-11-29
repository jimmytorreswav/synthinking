#include "Engine.h"
#include "Params.h"

namespace synthinking
{
namespace
{
/** Limitador suave de seguridad: transparente hasta -2 dBFS, nunca supera 0 dBFS. */
inline float safetyClip (float x)
{
    constexpr float knee = 0.8f;
    const float a = std::abs (x);
    if (a <= knee) return x;
    return std::copysign (knee + (1.0f - knee) * std::tanh ((a - knee) / (1.0f - knee)), x);
}
} // namespace

Engine::Engine() = default;

void Engine::prepare (double sampleRate, int maxBlockSize)
{
    fs = sampleRate;
    maxBlock = juce::jmax (16, maxBlockSize);

    tracker.prepare (fs);
    synth.prepare (fs);
    vocoder.prepare (fs);
    formant.prepare (fs);
    delay.prepare (fs);
    distortion.reset();

    juce::dsp::ProcessSpec spec { fs, (juce::uint32) maxBlock, 2 };
    chorus.prepare (spec);
    chorus.setCentreDelay (7.0f);
    chorus.setFeedback (0.0f);
    reverb.setSampleRate (fs);
    oversampler.initProcessing ((size_t) maxBlock);

    synthBuf.setSize (2, maxBlock);
    dryBuf.setSize (2, maxBlock);
    modBuf.assign ((size_t) maxBlock, 0.0f);
    lfoBuf.assign ((size_t) maxBlock, 0.0f);

    for (auto* s : { &inGain, &dryGain, &synthGain, &outGain })
        s->reset (fs, 0.03);

    setParams (params);
    inGain.setCurrentAndTargetValue (inGain.getTargetValue());
    dryGain.setCurrentAndTargetValue (dryGain.getTargetValue());
    synthGain.setCurrentAndTargetValue (synthGain.getTargetValue());
    outGain.setCurrentAndTargetValue (outGain.getTargetValue());
    reset();
}

void Engine::reset()
{
    tracker.reset();
    synth.reset();
    distortion.reset();
    oversampler.reset();
    chorus.reset();
    reverb.reset();
    delay.prepare (fs);
    vocoder.prepare (fs);
    formant.prepare (fs);
    currentNote = candidateNote = -1000;
}

int Engine::getLatencySamples() const
{
    return (int) std::lround (oversampler.getLatencyInSamples());
}

void Engine::setParams (const EngineParams& p)
{
    params = p;
    if (tracker.getMode() != p.mode) tracker.setMode (p.mode);
    tracker.setGateDb (p.gateDb);
    tracker.setSensitivity (p.sensitivity);

    auto sp = p.synth;
    sp.transpose = p.octave * 12.0f + p.semi;
    synth.setParams (sp);

    vocoder.setShift (p.vocShift);
    vocoder.setRelease (p.vocRelease);

    chorus.setRate (p.choRate);
    chorus.setDepth (p.choDepth);
    chorus.setMix (p.choMix);

    juce::Reverb::Parameters rp;
    rp.roomSize = p.revSize;
    rp.damping = p.revDamp;
    rp.wetLevel = p.revMix * 0.6f;
    rp.dryLevel = 1.0f - p.revMix * 0.4f;
    rp.width = 1.0f;
    reverb.setParameters (rp);

    inGain.setTargetValue (dbToGain (p.inGainDb));
    dryGain.setTargetValue (p.dryDb <= -59.9f ? 0.0f : dbToGain (p.dryDb));
    synthGain.setTargetValue (dbToGain (p.synthDb));
    outGain.setTargetValue (dbToGain (p.outDb));
}

float Engine::quantizePitch (float midi) const
{
    if (params.tuneAmt <= 0.0001f) return midi;
    const int mask = Scales::mask (params.scale);
    const int base = (int) std::lround (midi);
    int best = base;
    float bestDist = 1.0e9f;
    for (int d = -3; d <= 3; ++d)
    {
        const int n = base + d;
        const int degree = ((n - params.key) % 12 + 12) % 12;
        if ((mask >> degree) & 1)
        {
            const float dist = std::abs ((float) n - midi);
            if (dist < bestDist) { bestDist = dist; best = n; }
        }
    }
    return midi + params.tuneAmt * ((float) best - midi);
}

void Engine::process (juce::AudioBuffer<float>& buffer, int numInputChannels, double bpm)
{
    const int total = buffer.getNumSamples();
    for (int start = 0; start < total; start += maxBlock)
        processChunk (buffer, start, juce::jmin (maxBlock, total - start), numInputChannels, bpm);
}

void Engine::processChunk (juce::AudioBuffer<float>& buffer, int start, int n, int numInputChannels, double bpm)
{
    const int numOut = buffer.getNumChannels();
    const float* inL = numInputChannels > 0 ? buffer.getReadPointer (0, start) : nullptr;
    const float* inR = numInputChannels > 1 ? buffer.getReadPointer (1, start) : inL;

    float* sL = synthBuf.getWritePointer (0);
    float* sR = synthBuf.getWritePointer (1);
    float* dL = dryBuf.getWritePointer (0);
    float* dR = dryBuf.getWritePointer (1);

    const int retriggerSamples = (int) (0.015 * fs);

    // 1) Seguimiento + síntesis, muestra a muestra
    for (int i = 0; i < n; ++i)
    {
        const float l = inL ? inL[i] : 0.0f;
        const float r = inR ? inR[i] : 0.0f;
        dL[i] = l; dR[i] = r;

        const float x = 0.5f * (l + r) * inGain.getNextValue();
        float conditioned = 0.0f;
        const auto ev = tracker.process (x, conditioned);
        modBuf[(size_t) i] = conditioned;

        const float target = quantizePitch (tracker.getMidiNote());
        synth.setTargetNote (target);

        if (ev.trigger)
        {
            synth.noteOn (ev.fromSilence);
            currentNote = candidateNote = (int) std::lround (target);
            candidateCount = 0;
        }
        else if (ev.release)
        {
            synth.noteOff();
        }
        else if (! params.legato && tracker.isGateOpen())
        {
            const int note = (int) std::lround (target);
            if (note != currentNote)
            {
                if (note == candidateNote) ++candidateCount;
                else { candidateNote = note; candidateCount = 0; }
                if (candidateCount > retriggerSamples)
                {
                    synth.noteOn (false);
                    currentNote = note;
                }
            }
        }

        synth.render (tracker.getDynamics(), sL[i], sR[i]);
        lfoBuf[(size_t) i] = synth.getLastLfo();
    }

    // 2) Efectos sobre el synth (estéreo)
    vocoder.process (modBuf.data(), sL, sR, n, params.vocMix);
    formant.process (sL, sR, lfoBuf.data(), n, params.fmtMix, params.fmtVowel, params.lfoVowel, params.fmtShift, params.fmtReso);

    if (params.distMix > 0.0001f)
    {
        float* chans[2] = { sL, sR };
        juce::dsp::AudioBlock<float> block (chans, 2, (size_t) n);
        auto up = oversampler.processSamplesUp (block);
        for (int c = 0; c < 2; ++c)
            distortion.process (up.getChannelPointer ((size_t) c), c, (int) up.getNumSamples(), fs * 2.0,
                                params.distType, params.distDrive, params.distTone, params.distMix);
        oversampler.processSamplesDown (block);
    }

    if (params.crMix > 0.0001f)
    {
        crusher.process (sL, 0, n, params.crBits, params.crRate, params.crMix);
        crusher.process (sR, 1, n, params.crBits, params.crRate, params.crMix);
    }

    if (params.choMix > 0.0001f)
    {
        float* chans[2] = { sL, sR };
        juce::dsp::AudioBlock<float> block (chans, 2, (size_t) n);
        chorus.process (juce::dsp::ProcessContextReplacing<float> (block));
    }

    {
        const double tempo = bpm > 20.0 ? bpm : 120.0;
        const float timeMs = params.dlySync ? (float) (DelayDivisions::beats (params.dlyDiv) * 60000.0 / tempo)
                                            : params.dlyTimeMs;
        delay.process (sL, sR, n, juce::jmin (timeMs, 2500.0f), params.dlyFb, params.dlyPing, params.dlyMix);
    }

    if (params.revMix > 0.0001f)
        reverb.processStereo (sL, sR, n);

    // 3) Mezcla final + telemetría
    float peak = 0.0f;
    int w = telemetry.scopeWrite.load (std::memory_order_relaxed);
    for (int i = 0; i < n; ++i)
    {
        const float dg = dryGain.getNextValue(), sg = synthGain.getNextValue(), og = outGain.getNextValue();
        float l = (dg * dL[i] + sg * sL[i]) * og;
        float r = (dg * dR[i] + sg * sR[i]) * og;
        if (! std::isfinite (l) || ! std::isfinite (r)) { l = r = 0.0f; }
        l = safetyClip (l);
        r = safetyClip (r);

        if (numOut > 0) buffer.getWritePointer (0, start)[i] = numOut > 1 ? l : 0.5f * (l + r);
        if (numOut > 1) buffer.getWritePointer (1, start)[i] = r;

        peak = juce::jmax (peak, std::abs (l), std::abs (r));
        telemetry.scope[w] = 0.5f * (l + r);
        w = (w + 1) & (EngineTelemetry::kScopeSize - 1);
    }
    for (int c = 2; c < numOut; ++c)
        buffer.clear (c, start, n);

    telemetry.scopeWrite.store (w, std::memory_order_relaxed);
    telemetry.outputLevel.store (peak, std::memory_order_relaxed);
    telemetry.gate.store (tracker.isGateOpen(), std::memory_order_relaxed);
    telemetry.levelDb.store (tracker.getLevelDb(), std::memory_order_relaxed);
    telemetry.confidence.store (tracker.getConfidence(), std::memory_order_relaxed);
    telemetry.frequency.store (midiToHz (tracker.getMidiNote()), std::memory_order_relaxed);
    telemetry.targetMidi.store (quantizePitch (tracker.getMidiNote()), std::memory_order_relaxed);
}
} // namespace synthinking
