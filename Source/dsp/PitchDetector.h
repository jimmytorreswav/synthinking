#pragma once
// Synthinking - detector de tono monofónico (YIN) con diezmado a ~12 kHz.
// El análisis a baja frecuencia de muestreo reduce mucho el coste y permite
// ventanas largas para el bajo sin disparar el uso de CPU.

#include "DspCommon.h"
#include <vector>

namespace synthinking
{
class PitchDetector
{
public:
    struct Result
    {
        float frequency = 0.0f;
        float confidence = 0.0f; // 1 - CMNDF en el mínimo
        bool voiced = false;
    };

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        decimation = std::max (1, (int) std::lround (sampleRate / 12000.0));
        analysisRate = sampleRate / decimation;
        buffer.assign (kBufferSize, 0.0f);
        writePos = decimCounter = hopCounter = 0;
        configure();
    }

    void setRange (float minHz, float maxHz)
    {
        minFreq = minHz;
        maxFreq = maxHz;
        configure();
    }

    void setThreshold (float t) { threshold = std::clamp (t, 0.02f, 0.6f); }

    /** Devuelve true cuando hay un resultado nuevo disponible. */
    inline bool pushSample (float x)
    {
        const float y = aaf2.process (aaf1.process (x));
        if (++decimCounter < decimation)
            return false;
        decimCounter = 0;

        buffer[(size_t) writePos] = y;
        writePos = (writePos + 1) & kMask;

        if (++hopCounter < kHop)
            return false;
        hopCounter = 0;
        analyse();
        return true;
    }

    const Result& getResult() const { return result; }
    double getAnalysisRate() const { return analysisRate; }
    void reset()
    {
        std::fill (buffer.begin(), buffer.end(), 0.0f);
        aaf1.reset(); aaf2.reset();
        result = {};
    }

private:
    static constexpr int kBufferSize = 4096;
    static constexpr int kMask = kBufferSize - 1;
    static constexpr int kHop = 32; // ~2.7 ms a 12 kHz

    void configure()
    {
        if (analysisRate <= 0) return;
        tauMin = std::max (2, (int) std::floor (analysisRate / maxFreq));
        tauMax = std::min (kBufferSize / 2 - 4, (int) std::ceil (analysisRate / minFreq));
        window = tauMax;
        cmndf.assign ((size_t) tauMax + 2, 1.0f);
        frame.assign ((size_t) (window + tauMax + 2), 0.0f);

        // Butterworth de 4º orden (dos biquads) antes del diezmado.
        const double fc = std::min ((double) maxFreq * 2.5, 0.4 * analysisRate);
        aaf1.setLowpass (fs, fc, 0.5412);
        aaf2.setLowpass (fs, fc, 1.3066);
    }

    void analyse()
    {
        const int n = window + tauMax + 1;
        const int start = (writePos - n + kBufferSize) & kMask;
        float energy = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            const float s = buffer[(size_t) ((start + i) & kMask)];
            frame[(size_t) i] = s;
            energy += s * s;
        }

        if (energy / (float) n < 1.0e-9f)
        {
            result = {};
            return;
        }

        // Función de diferencia + normalización acumulativa (CMNDF)
        cmndf[0] = 1.0f;
        float running = 0.0f;
        const float* f = frame.data();
        for (int tau = 1; tau <= tauMax; ++tau)
        {
            float sum = 0.0f;
            const float* g = f + tau;
            for (int j = 0; j < window; ++j)
            {
                const float d = f[j] - g[j];
                sum += d * d;
            }
            running += sum;
            cmndf[(size_t) tau] = running > 0.0f ? sum * (float) tau / running : 1.0f;
        }

        int best = -1;
        for (int tau = tauMin; tau <= tauMax; ++tau)
        {
            if (cmndf[(size_t) tau] < threshold)
            {
                while (tau + 1 <= tauMax && cmndf[(size_t) tau + 1] < cmndf[(size_t) tau])
                    ++tau;
                best = tau;
                break;
            }
        }

        bool voiced = true;
        if (best < 0)
        {
            best = tauMin;
            for (int tau = tauMin + 1; tau <= tauMax; ++tau)
                if (cmndf[(size_t) tau] < cmndf[(size_t) best])
                    best = tau;
            voiced = cmndf[(size_t) best] < threshold * 1.8f;
        }

        // Interpolación parabólica para resolución sub-muestra
        float shift = 0.0f;
        if (best > 1 && best < tauMax)
        {
            const float s0 = cmndf[(size_t) best - 1], s1 = cmndf[(size_t) best], s2 = cmndf[(size_t) best + 1];
            const float denom = s0 - 2.0f * s1 + s2;
            if (std::abs (denom) > 1.0e-9f)
                shift = std::clamp (0.5f * (s0 - s2) / denom, -1.0f, 1.0f);
        }

        const float freq = (float) (analysisRate / ((double) best + shift));
        result.frequency = freq;
        result.confidence = std::clamp (1.0f - cmndf[(size_t) best], 0.0f, 1.0f);
        result.voiced = voiced && freq >= minFreq * 0.9f && freq <= maxFreq * 1.1f;
    }

    double fs = 48000.0, analysisRate = 12000.0;
    int decimation = 4, decimCounter = 0, hopCounter = 0, writePos = 0;
    int tauMin = 10, tauMax = 400, window = 400;
    float minFreq = 35.0f, maxFreq = 1200.0f, threshold = 0.15f;
    std::vector<float> buffer, frame, cmndf;
    Biquad aaf1, aaf2;
    Result result;
};

} // namespace synthinking
