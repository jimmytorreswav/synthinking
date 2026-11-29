#pragma once
// Synthinking - efectos: vocoder con formant shift, filtro de formantes (vocales),
// distorsión multimodo, bitcrusher y delay estéreo ping-pong.

#include "DspCommon.h"
#include <array>
#include <vector>

namespace synthinking
{
//==============================================================================
/** Vocoder de 16 bandas: el modulador es la entrada (voz/instrumento), el portador el synth.
    `shift` desplaza las bandas del portador respecto al modulador (cambio de formante). */
class Vocoder
{
public:
    static constexpr int kBands = 16;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        for (int b = 0; b < kBands; ++b)
            modFreq[(size_t) b] = 110.0f * std::pow (8000.0f / 110.0f, (float) b / (float) (kBands - 1));
        for (auto& m : modFilt) { m[0].reset(); m[1].reset(); }
        for (int b = 0; b < kBands; ++b)
        {
            modFilt[(size_t) b][0].setBandpass (fs, modFreq[(size_t) b], kQ);
            modFilt[(size_t) b][1].setBandpass (fs, modFreq[(size_t) b], kQ);
        }
        lastShift = 1000.0f;
        setShift (0.0f);
        setRelease (40.0f);
        for (auto& e : env) e.reset();
    }

    void setShift (float semitones)
    {
        if (std::abs (semitones - lastShift) < 0.01f) return;
        lastShift = semitones;
        const float ratio = std::exp2 (semitones / 12.0f);
        for (int b = 0; b < kBands; ++b)
            for (int c = 0; c < 2; ++c)
            {
                carFilt[(size_t) c][(size_t) b][0].setBandpass (fs, modFreq[(size_t) b] * ratio, kQ);
                carFilt[(size_t) c][(size_t) b][1].setBandpass (fs, modFreq[(size_t) b] * ratio, kQ);
            }
    }

    void setRelease (float ms)
    {
        for (auto& e : env) e.setTimes (fs, 2.0f, ms);
        totalEnv.setTimes (fs, 2.0f, ms);
    }

    /** Procesa un bloque in-place sobre l/r usando `mod` como modulador. mix 0..1 */
    void process (const float* mod, float* l, float* r, int n, float mix)
    {
        if (mix <= 0.0001f) return;
        for (int i = 0; i < n; ++i)
        {
            const float m = mod[i];
            float sumEnv = 0.0f;
            float bandEnv[kBands];
            for (int b = 0; b < kBands; ++b)
            {
                auto& f = modFilt[(size_t) b];
                const float e = env[(size_t) b].process (f[1].process (f[0].process (m)));
                bandEnv[b] = e;
                sumEnv += e;
            }
            const float total = totalEnv.process (m) + 1.0e-5f;
            float outL = 0.0f, outR = 0.0f;
            for (int b = 0; b < kBands; ++b)
            {
                const float g = bandEnv[b] / total;
                auto& fl = carFilt[0][(size_t) b];
                auto& fr = carFilt[1][(size_t) b];
                outL += g * fl[1].process (fl[0].process (l[i]));
                outR += g * fr[1].process (fr[0].process (r[i]));
            }
            (void) sumEnv;
            outL *= kMakeup; outR *= kMakeup;
            l[i] += mix * (outL - l[i]);
            r[i] += mix * (outR - r[i]);
        }
    }

private:
    static constexpr double kQ = 5.0;
    static constexpr float kMakeup = 6.0f;
    double fs = 48000.0;
    float lastShift = 1000.0f;
    std::array<float, kBands> modFreq {};
    std::array<std::array<Biquad, 2>, kBands> modFilt;
    std::array<std::array<std::array<Biquad, 2>, kBands>, 2> carFilt;
    std::array<EnvelopeFollower, kBands> env;
    EnvelopeFollower totalEnv;
};

//==============================================================================
/** Filtro de formantes: 3 resonadores en paralelo morfeando entre A-E-I-O-U. */
class FormantFilter
{
public:
    void prepare (double sampleRate) { fs = sampleRate; counter = 0; for (auto& c : bp) for (auto& f : c) f.reset(); }

    /** vowelMod: valor por muestra (-1..1) del LFO para modular la vocal. */
    void process (float* l, float* r, const float* vowelMod, int n,
                  float mix, float vowel, float lfoAmount, float shiftSemis, float resonance)
    {
        if (mix <= 0.0001f) return;
        const float ratio = std::exp2 (shiftSemis / 12.0f);
        for (int i = 0; i < n; ++i)
        {
            if (counter-- <= 0)
            {
                counter = 16;
                const float v = std::clamp (vowel + lfoAmount * 0.5f * vowelMod[i], 0.0f, 1.0f);
                updateCoefficients (v, ratio, resonance);
            }
            float wl = 0.0f, wr = 0.0f;
            for (int k = 0; k < 3; ++k)
            {
                wl += gains[k] * bp[0][(size_t) k].process (l[i]);
                wr += gains[k] * bp[1][(size_t) k].process (r[i]);
            }
            wl *= 5.0f; wr *= 5.0f;
            l[i] += mix * (wl - l[i]);
            r[i] += mix * (wr - r[i]);
        }
    }

private:
    void updateCoefficients (float vowel, float ratio, float resonance)
    {
        // Tabla de formantes (Hz, dB) para A E I O U
        static constexpr float freqs[5][3] = { { 800, 1150, 2900 }, { 350, 2000, 2800 }, { 270, 2140, 2950 },
                                               { 450, 800, 2830 },  { 325, 700, 2700 } };
        static constexpr float amps[5][3]  = { { 0, -6, -32 }, { 0, -20, -15 }, { 0, -12, -26 },
                                               { 0, -11, -22 }, { 0, -16, -35 } };
        const float pos = vowel * 4.0f;
        const int i0 = std::min (3, (int) pos);
        const float frac = pos - (float) i0;
        const float q = 4.0f + 16.0f * resonance;
        for (int k = 0; k < 3; ++k)
        {
            const float f = (freqs[i0][k] + frac * (freqs[i0 + 1][k] - freqs[i0][k])) * ratio;
            const float a = amps[i0][k] + frac * (amps[i0 + 1][k] - amps[i0][k]);
            gains[k] = dbToGain (a * 0.6f); // formantes altos un poco más presentes que en la voz real
            bp[0][(size_t) k].setBandpass (fs, f, q);
            bp[1][(size_t) k].setBandpass (fs, f, q);
        }
    }

    double fs = 48000.0;
    int counter = 0;
    float gains[3] { 1, 0.5f, 0.1f };
    std::array<std::array<Biquad, 3>, 2> bp;
};

//==============================================================================
enum class DistType { soft = 0, hard, fold, tube, rectify };

/** Distorsión waveshaper (pensada para correr sobremuestreada). */
struct Distortion
{
    float dcX[2] {}, dcY[2] {};
    float toneZ[2] {};
    float inEnv[2] {}, outEnv[2] {};

    void reset()
    {
        for (int c = 0; c < 2; ++c) dcX[c] = dcY[c] = toneZ[c] = inEnv[c] = outEnv[c] = 0.0f;
    }

    static inline float shape (float x, DistType t)
    {
        switch (t)
        {
            case DistType::soft:    return std::tanh (x);
            case DistType::hard:    return std::clamp (x, -1.0f, 1.0f);
            case DistType::fold:    return std::sin (x * 1.5f);
            case DistType::tube:    return x >= 0.0f ? std::tanh (x) : std::tanh (0.6f * x) * 1.25f;
            case DistType::rectify: return 1.6f * std::abs (std::tanh (x)) - 0.8f;
        }
        return x;
    }

    /** sr = frecuencia de muestreo efectiva (sobremuestreada).
        Incluye compensación automática de nivel: la señal saturada mantiene la energía de la entrada. */
    void process (float* data, int ch, int n, double sr, DistType type, float drive, float tone, float mix)
    {
        if (mix <= 0.0001f) return;
        const float pre = dbToGain (drive * 36.0f) * 2.0f; // la entrada del synth ronda -18 dBFS
        const float fc = 800.0f * std::pow (25.0f, tone); // 800 Hz .. 20 kHz
        const float toneCoef = (float) std::exp (-2.0 * kPi * fc / sr);
        const float dcCoef = (float) std::exp (-2.0 * kPi * 10.0 / sr);
        const float envCoef = (float) std::exp (-1.0 / (0.08 * sr));
        for (int i = 0; i < n; ++i)
        {
            const float x = data[i];
            float y = shape (x * pre, type);
            const float dc = y - dcX[ch] + dcCoef * dcY[ch]; // bloqueo de DC (tube/rectify)
            dcX[ch] = y; dcY[ch] = dc;
            toneZ[ch] = dc + toneCoef * (toneZ[ch] - dc);
            y = toneZ[ch];

            inEnv[ch]  = x * x + envCoef * (inEnv[ch] - x * x);
            outEnv[ch] = y * y + envCoef * (outEnv[ch] - y * y);
            const float gain = std::clamp (std::sqrt ((inEnv[ch] + 1.0e-9f) / (outEnv[ch] + 1.0e-9f)), 0.05f, 4.0f);
            y *= gain * 1.12f; // +1 dB: la distorsión suena algo más presente

            data[i] = x + mix * (y - x);
        }
    }
};

//==============================================================================
/** Bitcrusher: reducción de bits + reducción de frecuencia de muestreo (sample & hold). */
struct BitCrusher
{
    float held[2] {};
    float phase[2] {};

    void process (float* data, int ch, int n, float bits, float rate, float mix)
    {
        if (mix <= 0.0001f) return;
        const float step = 2.0f / std::exp2 (std::clamp (bits, 1.0f, 16.0f));
        const float holdFactor = 1.0f + rate * rate * 63.0f;
        const float inc = 1.0f / holdFactor;
        for (int i = 0; i < n; ++i)
        {
            phase[ch] += inc;
            if (phase[ch] >= 1.0f)
            {
                phase[ch] -= 1.0f;
                held[ch] = std::round (data[i] / step) * step;
            }
            data[i] += mix * (held[ch] - data[i]);
        }
    }
};

//==============================================================================
/** Delay estéreo con realimentación filtrada y modo ping-pong. */
class StereoDelay
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        size = (int) (sampleRate * 2.6) + 4;
        buf[0].assign ((size_t) size, 0.0f);
        buf[1].assign ((size_t) size, 0.0f);
        writePos = 0;
        timeSmooth.setTime (fs, 120.0f);
        timeSmooth.value = 0.3f * (float) fs;
        lp[0].reset(); lp[1].reset(); hp[0].reset(); hp[1].reset();
        lp[0].setLowpass (fs, 6500.0, 0.707); lp[1].setLowpass (fs, 6500.0, 0.707);
        hp[0].setHighpass (fs, 150.0, 0.707); hp[1].setHighpass (fs, 150.0, 0.707);
    }

    void process (float* l, float* r, int n, float timeMs, float feedback, bool pingPong, float mix)
    {
        if (mix <= 0.0001f) { tail = 0; return; }
        const float targetSamples = std::clamp (timeMs * 0.001f * (float) fs, 16.0f, (float) size - 4.0f);
        feedback = std::clamp (feedback, 0.0f, 0.95f);
        for (int i = 0; i < n; ++i)
        {
            const float d = timeSmooth.process (targetSamples);
            const float dl = read (0, d), dr = read (1, d);
            const float inL = l[i], inR = r[i];
            float fbL = hp[0].process (lp[0].process (dl)) * feedback;
            float fbR = hp[1].process (lp[1].process (dr)) * feedback;
            if (pingPong)
            {
                const float mono = 0.5f * (inL + inR);
                buf[0][(size_t) writePos] = mono + fbR;
                buf[1][(size_t) writePos] = fbL;
            }
            else
            {
                buf[0][(size_t) writePos] = inL + fbL;
                buf[1][(size_t) writePos] = inR + fbR;
            }
            writePos = (writePos + 1) % size;
            l[i] = inL + mix * dl;
            r[i] = inR + mix * dr;
        }
        tail = 1;
    }

private:
    inline float read (int ch, float delaySamples) const
    {
        float pos = (float) writePos - delaySamples;
        while (pos < 0.0f) pos += (float) size;
        const int i0 = (int) pos;
        const int i1 = (i0 + 1) % size;
        const float frac = pos - (float) i0;
        const auto& b = buf[ch];
        return b[(size_t) i0] + frac * (b[(size_t) i1] - b[(size_t) i0]);
    }

    double fs = 48000.0;
    int size = 1, writePos = 0, tail = 0;
    std::vector<float> buf[2];
    OnePole timeSmooth;
    Biquad lp[2], hp[2];
};

} // namespace synthinking
