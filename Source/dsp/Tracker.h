#pragma once
// Synthinking - seguimiento de la señal de entrada:
// acondicionamiento, nivel/dinámica, gate con histéresis, detección de ataques
// (re-disparo) y tono suavizado con filtro de mediana anti-saltos de octava.

#include "PitchDetector.h"

namespace synthinking
{
enum class InputMode { bass = 0, guitar, voice };

struct TrackerEvent
{
    bool trigger = false;     // disparar envolventes
    bool fromSilence = false; // el disparo viene de silencio (saltar sin glide)
    bool release = false;     // soltar nota
};

class Tracker
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        detector.prepare (sampleRate);
        levelEnv.setTimes (fs, 1.0f, 90.0f);
        fastEnv.setTimes (fs, 0.3f, 25.0f);
        slowEnv.setTimes (fs, 40.0f, 60.0f);
        holdSamples = (int) (0.035 * fs);
        cooldownSamples = (int) (0.070 * fs);
        setMode (mode);
        reset();
    }

    void reset()
    {
        detector.reset();
        hpf.reset(); levelEnv.reset(); fastEnv.reset(); slowEnv.reset();
        gateOpen = false; hasPitch = false; historyCount = 0; belowCounter = 0; cooldown = 0;
    }

    void setMode (InputMode m)
    {
        mode = m;
        switch (m)
        {
            case InputMode::bass:   detector.setRange (35.0f, 420.0f);  hpf.setHighpass (fs, 25.0, 0.707); onsetRatio = 2.0f; break;
            case InputMode::guitar: detector.setRange (70.0f, 1400.0f); hpf.setHighpass (fs, 60.0, 0.707); onsetRatio = 2.0f; break;
            case InputMode::voice:  detector.setRange (70.0f, 1100.0f); hpf.setHighpass (fs, 70.0, 0.707); onsetRatio = 3.2f; break;
        }
    }
    InputMode getMode() const { return mode; }

    void setGateDb (float db) { gateDb = db; gateLin = dbToGain (db); }
    /** sensibilidad 0..1 -> umbral YIN 0.05..0.40 */
    void setSensitivity (float s) { detector.setThreshold (0.05f + 0.35f * std::clamp (s, 0.0f, 1.0f)); }

    /** Procesa una muestra; devuelve la muestra acondicionada vía `conditioned`. */
    inline TrackerEvent process (float x, float& conditioned)
    {
        TrackerEvent ev;
        const float y = hpf.process (x);
        conditioned = y;
        const float level = levelEnv.process (y);
        const float fast = fastEnv.process (y);
        const float slow = slowEnv.process (y);

        if (detector.pushSample (y))
        {
            const auto& r = detector.getResult();
            confidence = r.confidence;
            if (r.voiced && level > gateLin * 0.5f)
            {
                pushHistory (hzToMidi (r.frequency));
                midiNote = medianHistory();
                hasPitch = true;
            }
        }

        if (cooldown > 0) --cooldown;

        if (! gateOpen)
        {
            if (level > gateLin && hasPitch)
            {
                gateOpen = true;
                ev.trigger = ev.fromSilence = true;
                cooldown = cooldownSamples;
                belowCounter = 0;
            }
        }
        else
        {
            if (level < gateLin * 0.5f)
            {
                if (++belowCounter > holdSamples)
                {
                    gateOpen = false;
                    ev.release = true;
                    hasPitch = false;
                    historyCount = 0;
                }
            }
            else
            {
                belowCounter = 0;
                if (cooldown == 0 && fast > gateLin * 1.5f && fast > slow * onsetRatio)
                {
                    ev.trigger = true;
                    cooldown = cooldownSamples;
                    historyCount = 0; // la nueva nota no hereda la mediana anterior
                }
            }
        }

        // dinámica normalizada 0..1 (gate -> -6 dBFS)
        const float levelDb = gainToDb (level);
        currentLevelDb = levelDb;
        dynamics = std::clamp ((levelDb - gateDb) / std::max (1.0f, -6.0f - gateDb), 0.0f, 1.0f);
        return ev;
    }

    float getMidiNote() const   { return midiNote; }
    float getDynamics() const   { return dynamics; }
    float getLevelDb() const    { return currentLevelDb; }
    float getConfidence() const { return confidence; }
    bool isGateOpen() const     { return gateOpen; }

private:
    void pushHistory (float m)
    {
        history[2] = history[1]; history[1] = history[0]; history[0] = m;
        historyCount = std::min (historyCount + 1, 3);
    }
    float medianHistory() const
    {
        if (historyCount < 3) return history[0];
        const float a = history[0], b = history[1], c = history[2];
        return std::max (std::min (a, b), std::min (std::max (a, b), c));
    }

    double fs = 48000.0;
    InputMode mode = InputMode::guitar;
    PitchDetector detector;
    Biquad hpf;
    EnvelopeFollower levelEnv, fastEnv, slowEnv;
    float gateDb = -50.0f, gateLin = 0.00316f, onsetRatio = 2.0f;
    float midiNote = 60.0f, dynamics = 0.0f, confidence = 0.0f, currentLevelDb = -120.0f;
    float history[3] { 60.0f, 60.0f, 60.0f };
    int historyCount = 0, holdSamples = 1600, belowCounter = 0, cooldown = 0, cooldownSamples = 3000;
    bool gateOpen = false, hasPitch = false;
};

} // namespace synthinking
