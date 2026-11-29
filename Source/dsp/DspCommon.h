#pragma once
// Synthinking - utilidades DSP comunes (sin dependencias de JUCE)

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace synthinking
{
constexpr double kPi = 3.14159265358979323846;
constexpr float kPiF = 3.14159265358979323846f;

inline float midiToHz (float midi) { return 440.0f * std::exp2 ((midi - 69.0f) / 12.0f); }
inline float hzToMidi (float hz)   { return 69.0f + 12.0f * std::log2 (std::max (hz, 1.0e-3f) / 440.0f); }
inline float dbToGain (float db)   { return std::pow (10.0f, db / 20.0f); }
inline float gainToDb (float g)    { return 20.0f * std::log10 (std::max (g, 1.0e-9f)); }

/** Biquad (RBJ cookbook), transposed direct form II. */
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    float z1 = 0, z2 = 0;

    void reset() { z1 = z2 = 0; }

    void setLowpass (double fs, double fc, double q)
    {
        const double w = 2.0 * kPi * std::clamp (fc, 5.0, fs * 0.49) / fs;
        const double c = std::cos (w), alpha = std::sin (w) / (2.0 * q);
        const double a0 = 1.0 + alpha;
        set ((1.0 - c) * 0.5 / a0, (1.0 - c) / a0, (1.0 - c) * 0.5 / a0, -2.0 * c / a0, (1.0 - alpha) / a0);
    }

    void setHighpass (double fs, double fc, double q)
    {
        const double w = 2.0 * kPi * std::clamp (fc, 5.0, fs * 0.49) / fs;
        const double c = std::cos (w), alpha = std::sin (w) / (2.0 * q);
        const double a0 = 1.0 + alpha;
        set ((1.0 + c) * 0.5 / a0, -(1.0 + c) / a0, (1.0 + c) * 0.5 / a0, -2.0 * c / a0, (1.0 - alpha) / a0);
    }

    /** Paso banda con ganancia de pico 0 dB. */
    void setBandpass (double fs, double fc, double q)
    {
        const double w = 2.0 * kPi * std::clamp (fc, 5.0, fs * 0.49) / fs;
        const double c = std::cos (w), alpha = std::sin (w) / (2.0 * q);
        const double a0 = 1.0 + alpha;
        set (alpha / a0, 0.0, -alpha / a0, -2.0 * c / a0, (1.0 - alpha) / a0);
    }

    inline float process (float x)
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }

private:
    void set (double nb0, double nb1, double nb2, double na1, double na2)
    {
        b0 = (float) nb0; b1 = (float) nb1; b2 = (float) nb2; a1 = (float) na1; a2 = (float) na2;
    }
};

/** Seguidor de envolvente de pico con ataque/release independientes. */
struct EnvelopeFollower
{
    float attackCoef = 0, releaseCoef = 0, env = 0;

    void setTimes (double fs, float attackMs, float releaseMs)
    {
        attackCoef  = (float) std::exp (-1.0 / (std::max (0.01f, attackMs)  * 0.001 * fs));
        releaseCoef = (float) std::exp (-1.0 / (std::max (0.01f, releaseMs) * 0.001 * fs));
    }
    void reset() { env = 0; }

    inline float process (float x)
    {
        const float a = std::abs (x);
        const float c = a > env ? attackCoef : releaseCoef;
        env = a + c * (env - a);
        return env;
    }
};

/** ADSR: ataque lineal, decay/release exponenciales. Re-disparo sin clicks. */
class Adsr
{
public:
    void setSampleRate (double newFs) { fs = newFs; }

    void setParameters (float attackS, float decayS, float sustainLevel, float releaseS)
    {
        attackInc   = (float) (1.0 / (std::max (0.0005f, attackS) * fs));
        decayCoef   = (float) std::exp (-4.6 / (std::max (0.001f, decayS) * fs));   // ~99% en decayS
        releaseCoef = (float) std::exp (-4.6 / (std::max (0.001f, releaseS) * fs));
        sustain     = std::clamp (sustainLevel, 0.0f, 1.0f);
    }

    void noteOn()  { stage = Stage::attack; }
    void noteOff() { if (stage != Stage::idle) stage = Stage::release; }
    void reset()   { stage = Stage::idle; value = 0; }
    bool isActive() const { return stage != Stage::idle; }

    inline float next()
    {
        switch (stage)
        {
            case Stage::idle: value = 0; break;
            case Stage::attack:
                value += attackInc;
                if (value >= 1.0f) { value = 1.0f; stage = Stage::decay; }
                break;
            case Stage::decay:
                value = sustain + (value - sustain) * decayCoef;
                if (std::abs (value - sustain) < 1.0e-4f) { value = sustain; stage = Stage::sustain; }
                break;
            case Stage::sustain: value = sustain; break;
            case Stage::release:
                value *= releaseCoef;
                if (value < 1.0e-5f) { value = 0; stage = Stage::idle; }
                break;
        }
        return value;
    }

private:
    enum class Stage { idle, attack, decay, sustain, release };
    Stage stage = Stage::idle;
    double fs = 48000.0;
    float value = 0, attackInc = 0.01f, decayCoef = 0.999f, releaseCoef = 0.999f, sustain = 1.0f;
};

/** Generador pseudoaleatorio rápido (xorshift32). */
struct FastRandom
{
    uint32_t state = 0x12345678u;
    inline float nextBipolar()
    {
        state ^= state << 13; state ^= state >> 17; state ^= state << 5;
        return (float) state * (2.0f / 4294967295.0f) - 1.0f;
    }
    inline float nextUnipolar() { return 0.5f * (nextBipolar() + 1.0f); }
};

/** Filtro de un polo para suavizar parámetros. */
struct OnePole
{
    float coef = 0, value = 0;
    void setTime (double fs, float ms) { coef = (float) std::exp (-1.0 / (std::max (0.01f, ms) * 0.001 * fs)); }
    inline float process (float target) { value = target + coef * (value - target); return value; }
};

} // namespace synthinking
