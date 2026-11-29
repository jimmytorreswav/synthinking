#pragma once
// Synthinking - motor de síntesis monofónico estéreo:
// osc 1 con unison (supersaw), osc 2 + ring mod, sub, ruido,
// filtro ladder ZDF multimodo con saturación, dos ADSR y LFO.

#include "DspCommon.h"
#include <array>

namespace synthinking
{
enum class Wave { saw = 0, square, pulse, triangle, sine };
enum class FilterType { lp24 = 0, lp12, bp12, hp12 };
enum class LfoWave { sine = 0, triangle, saw, square, sampleHold };

inline float polyBlep (double t, double dt)
{
    if (t < dt)       { t /= dt; return (float) (t + t - t * t - 1.0); }
    if (t > 1.0 - dt) { t = (t - 1.0) / dt; return (float) (t * t + t + t + 1.0); }
    return 0.0f;
}

struct Oscillator
{
    double phase = 0.0;

    inline float process (double dt, Wave w)
    {
        dt = std::min (dt, 0.45);
        float out = 0.0f;
        switch (w)
        {
            case Wave::saw:
                out = (float) (2.0 * phase - 1.0) - polyBlep (phase, dt);
                break;
            case Wave::square:
            case Wave::pulse:
            {
                const double width = w == Wave::square ? 0.5 : 0.25;
                out = phase < width ? 1.0f : -1.0f;
                out += polyBlep (phase, dt);
                double p2 = phase + (1.0 - width); if (p2 >= 1.0) p2 -= 1.0;
                out -= polyBlep (p2, dt);
                if (w == Wave::pulse) out += 0.5f; // centrar DC del pulso al 25%
                break;
            }
            case Wave::triangle:
                out = (float) (4.0 * std::abs (phase - 0.5) - 1.0);
                break;
            case Wave::sine:
                out = std::sin ((float) (2.0 * kPi * phase));
                break;
        }
        phase += dt;
        if (phase >= 1.0) phase -= 1.0;
        return out;
    }
};

/** Ladder de 4 polos tipo Moog, zero-delay-feedback (Zavalishin) con tanh en la realimentación. */
class LadderFilter
{
public:
    void prepare (double sampleRate) { fs = sampleRate; reset(); }
    void reset() { s[0] = s[1] = s[2] = s[3] = 0.0f; }

    inline float process (float x, float cutoffHz, float resonance, float drive, FilterType type)
    {
        cutoffHz = std::clamp (cutoffHz, 12.0f, (float) fs * 0.45f);
        const float g = std::tan (kPiF * cutoffHz / (float) fs);
        const float G = g / (1.0f + g);
        const float k = 3.95f * std::clamp (resonance, 0.0f, 1.0f);
        const float driveGain = 1.0f + 6.0f * drive;

        const float G2 = G * G, G3 = G2 * G, G4 = G3 * G;
        const float oneMinusG = 1.0f - G;
        const float sigma = G3 * oneMinusG * s[0] + G2 * oneMinusG * s[1] + G * oneMinusG * s[2] + oneMinusG * s[3];

        const float xin = x * driveGain * (1.0f + 0.5f * k); // compensación de graves con resonancia
        const float y4est = (G4 * xin + sigma) / (1.0f + k * G4);
        const float u = std::tanh (xin - k * y4est);

        float stage[5];
        stage[0] = u;
        float in = u;
        for (int i = 0; i < 4; ++i)
        {
            const float v = (in - s[i]) * G;
            const float y = v + s[i];
            s[i] = y + v;
            stage[i + 1] = y;
            in = y;
        }

        float out = 0.0f;
        switch (type)
        {
            case FilterType::lp24: out = stage[4]; break;
            case FilterType::lp12: out = stage[2]; break;
            case FilterType::bp12: out = 2.0f * (stage[1] - stage[2]); break;
            case FilterType::hp12: out = stage[0] - 2.0f * stage[1] + stage[2]; break;
        }
        return out / std::sqrt (driveGain);
    }

private:
    double fs = 48000.0;
    float s[4] {};
};

struct SynthParams
{
    // tono
    float transpose = 0.0f;   // semitonos (octava*12 + semis)
    float glideMs = 0.0f;
    // osc 1
    Wave osc1Wave = Wave::saw;
    int unisonVoices = 1;
    float unisonDetune = 0.2f; // 0..1 -> 0..60 cents
    float unisonSpread = 0.5f;
    float osc1Level = 1.0f;
    // osc 2
    Wave osc2Wave = Wave::square;
    float osc2Level = 0.0f;
    float osc2Offset = 0.0f; // semitonos (oct*12 + semi + fine/100)
    float ringMod = 0.0f;
    float subLevel = 0.0f, noiseLevel = 0.0f;
    // filtro
    FilterType filterType = FilterType::lp24;
    float cutoff = 2000.0f, resonance = 0.2f, filterDrive = 0.0f;
    float filterEnvAmt = 0.3f; // -1..1 -> +-6 octavas
    float keyTrack = 0.5f, dynToCutoff = 0.3f;
    float fA = 0.005f, fD = 0.3f, fS = 0.3f, fR = 0.2f;
    float aA = 0.003f, aD = 0.2f, aS = 1.0f, aR = 0.15f;
    float ampDynamics = 0.7f;
    // LFO
    LfoWave lfoWave = LfoWave::sine;
    float lfoRate = 5.0f, lfoPitchCents = 0.0f, lfoCutoff = 0.0f;
};

class MonoSynth
{
public:
    static constexpr int kMaxUnison = 7;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        ampEnv.setSampleRate (fs);
        filtEnv.setSampleRate (fs);
        filterL.prepare (fs);
        filterR.prepare (fs);
        FastRandom r;
        for (auto& o : unison) o.phase = r.nextUnipolar();
        setParams (params);
    }

    void setParams (const SynthParams& p)
    {
        params = p;
        params.unisonVoices = std::clamp (p.unisonVoices, 1, kMaxUnison);
        ampEnv.setParameters (p.aA, p.aD, p.aS, p.aR);
        filtEnv.setParameters (p.fA, p.fD, p.fS, p.fR);
        glideCoef = (float) std::exp (-1.0 / (std::max (0.5f, p.glideMs) * 0.001 * fs));

        const int n = params.unisonVoices;
        const float detuneCents = 60.0f * p.unisonDetune * p.unisonDetune;
        float gainSum = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            const float pos = n == 1 ? 0.0f : (float) i / (float) (n - 1) * 2.0f - 1.0f;
            unisonRatio[(size_t) i] = std::exp2 (pos * detuneCents / 1200.0f);
            const float pan = std::clamp (pos * p.unisonSpread, -1.0f, 1.0f);
            const float angle = (pan + 1.0f) * 0.25f * kPiF;
            panL[(size_t) i] = std::cos (angle);
            panR[(size_t) i] = std::sin (angle);
            gainSum += 1.0f;
        }
        unisonNorm = 1.0f / std::sqrt (gainSum);
    }

    void setTargetNote (float midi) { targetNote = midi; }

    void noteOn (bool fromSilence)
    {
        if (fromSilence || ! ampEnv.isActive())
            currentNote = targetNote;
        ampEnv.noteOn();
        filtEnv.noteOn();
    }
    void noteOff() { ampEnv.noteOff(); filtEnv.noteOff(); }
    void reset() { ampEnv.reset(); filtEnv.reset(); filterL.reset(); filterR.reset(); }

    float getLastLfo() const { return lfoValue; }
    bool isActive() const { return ampEnv.isActive(); }

    /** Renderiza una muestra estéreo. `dynamics` 0..1 viene del seguidor de entrada. */
    inline void render (float dynamics, float& outL, float& outR)
    {
        const float lfo = nextLfo();

        if (! ampEnv.isActive())
        {
            currentNote = targetNote;
            outL = outR = 0.0f;
            return;
        }

        currentNote = targetNote + glideCoef * (currentNote - targetNote);
        const float note = currentNote + params.transpose + lfo * params.lfoPitchCents * 0.01f;
        const double baseHz = midiToHz (note);
        const double dt = baseHz / fs;

        // osc 1 (unison)
        float l = 0.0f, r = 0.0f, osc1Mono = 0.0f;
        for (int i = 0; i < params.unisonVoices; ++i)
        {
            const float v = unison[(size_t) i].process (dt * unisonRatio[(size_t) i], params.osc1Wave);
            l += v * panL[(size_t) i];
            r += v * panR[(size_t) i];
            osc1Mono += v;
        }
        const float o1Gain = params.osc1Level * unisonNorm;
        l *= o1Gain * 1.41421f;
        r *= o1Gain * 1.41421f;
        osc1Mono /= (float) params.unisonVoices;

        // osc 2 + ring + sub + ruido (centro)
        const float o2 = osc2.process (dt * std::exp2 (params.osc2Offset / 12.0f), params.osc2Wave);
        float centre = params.osc2Level * o2
                     + params.ringMod * osc1Mono * o2
                     + params.subLevel * sub.process (dt * 0.5, Wave::sine)
                     + params.noiseLevel * 0.5f * noise.nextBipolar();
        l = (l + centre) * 0.5f;
        r = (r + centre) * 0.5f;

        // filtro
        const float fe = filtEnv.next();
        const float cutoffOct = std::log2 (params.cutoff)
                              + params.filterEnvAmt * 6.0f * fe
                              + params.keyTrack * (note - 60.0f) / 12.0f
                              + params.dynToCutoff * 4.0f * (dynamics - 0.5f)
                              + params.lfoCutoff * 3.0f * lfo;
        const float fc = std::exp2 (std::clamp (cutoffOct, 3.5f, 14.5f));
        l = filterL.process (l, fc, params.resonance, params.filterDrive, params.filterType);
        r = filterR.process (r, fc, params.resonance, params.filterDrive, params.filterType);

        // amplificador
        const float ae = ampEnv.next();
        const float amp = ae * (1.0f - params.ampDynamics + params.ampDynamics * dynamics);
        constexpr float headroom = 0.32f; // ~-10 dB: deja margen para FX y mezcla
        outL = l * amp * headroom;
        outR = r * amp * headroom;
    }

private:
    inline float nextLfo()
    {
        lfoPhase += params.lfoRate / fs;
        bool wrapped = false;
        if (lfoPhase >= 1.0) { lfoPhase -= 1.0; wrapped = true; }
        const float p = (float) lfoPhase;
        switch (params.lfoWave)
        {
            case LfoWave::sine:       lfoValue = std::sin (2.0f * kPiF * p); break;
            case LfoWave::triangle:   lfoValue = 4.0f * std::abs (p - 0.5f) - 1.0f; break;
            case LfoWave::saw:        lfoValue = 1.0f - 2.0f * p; break;
            case LfoWave::square:     lfoValue = p < 0.5f ? 1.0f : -1.0f; break;
            case LfoWave::sampleHold: if (wrapped) shValue = lfoRandom.nextBipolar(); lfoValue = shValue; break;
        }
        return lfoValue;
    }

    double fs = 48000.0;
    SynthParams params;
    std::array<Oscillator, kMaxUnison> unison;
    std::array<float, kMaxUnison> unisonRatio {}, panL {}, panR {};
    float unisonNorm = 1.0f;
    Oscillator osc2, sub;
    FastRandom noise, lfoRandom { 0xBEEF1234u };
    LadderFilter filterL, filterR;
    Adsr ampEnv, filtEnv;
    float targetNote = 60.0f, currentNote = 60.0f, glideCoef = 0.0f;
    double lfoPhase = 0.0;
    float lfoValue = 0.0f, shValue = 0.0f;
};

} // namespace synthinking
