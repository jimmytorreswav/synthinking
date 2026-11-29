#pragma once
// Synthinking - "Neural Core": visualizador central animado. Red neuronal que reacciona
// a la entrada, osciloscopio radial de la salida y lectura de nota/frecuencia.

#include "Theme.h"
#include "../Engine.h"

namespace synthinking
{
class NeuralCore : public juce::Component, private juce::Timer
{
public:
    explicit NeuralCore (EngineTelemetry& t) : telemetry (t) { startTimerHz (40); }

    void paint (juce::Graphics& g) override
    {
        using namespace theme;
        auto b = getLocalBounds().toFloat();
        const auto c = b.getCentre();
        const float R = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f - 4.0f;
        const bool gate = telemetry.gate.load();
        const float levelDb = telemetry.levelDb.load();
        const float lvl = juce::jlimit (0.0f, 1.0f, (levelDb + 70.0f) / 64.0f);
        const float out = juce::jlimit (0.0f, 1.0f, telemetry.outputLevel.load());

        // halo
        juce::ColourGradient halo (violet.withAlpha (0.25f + 0.25f * smoothOut), c.x, c.y,
                                   juce::Colours::transparentBlack, c.x + R * 1.1f, c.y, true);
        g.setGradientFill (halo);
        g.fillEllipse (b.withSizeKeepingCentre (R * 2.2f, R * 2.2f));

        // anillos HUD giratorios
        for (int ring = 0; ring < 3; ++ring)
        {
            const float rr = R * (0.95f - 0.09f * (float) ring);
            const float rot = phase * (ring % 2 == 0 ? 0.25f : -0.4f) * (1.0f + (float) ring);
            for (int seg = 0; seg < 6 + ring * 2; ++seg)
            {
                juce::Path arc;
                const float a0 = rot + (float) seg * juce::MathConstants<float>::twoPi / (float) (6 + ring * 2);
                arc.addCentredArc (c.x, c.y, rr, rr, 0, a0, a0 + 0.35f, true);
                g.setColour ((ring == 1 ? magenta : cyan).withAlpha (0.18f + 0.2f * lvl));
                g.strokePath (arc, juce::PathStrokeType (ring == 0 ? 2.0f : 1.0f));
            }
        }

        // nivel de entrada como arco
        {
            juce::Path a;
            const float s = -juce::MathConstants<float>::pi * 0.8f;
            a.addCentredArc (c.x, c.y, R * 0.99f, R * 0.99f, 0, s, s + juce::MathConstants<float>::pi * 1.6f * smoothLevel, true);
            g.setColour (gate ? cyan : dim);
            g.strokePath (a, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // red neuronal
        constexpr int outer = 20, inner = 10;
        juce::Point<float> po[outer], pi[inner];
        for (int i = 0; i < outer; ++i)
            po[i] = c.getPointOnCircumference (R * 0.74f, phase * 0.12f + (float) i * juce::MathConstants<float>::twoPi / outer);
        for (int i = 0; i < inner; ++i)
            pi[i] = c.getPointOnCircumference (R * 0.44f, -phase * 0.2f + (float) i * juce::MathConstants<float>::twoPi / inner);

        for (int i = 0; i < inner; ++i)
            for (int k = 0; k < 3; ++k)
            {
                const int j = (i * 2 + k) % outer;
                const float pulse = 0.5f + 0.5f * std::sin (phase * 3.0f + (float) (i * 7 + k * 3));
                const float a = 0.05f + (gate ? 0.55f : 0.12f) * pulse * (0.3f + smoothLevel);
                g.setColour ((k == 1 ? magenta : cyan).withAlpha (a));
                g.drawLine ({ pi[i], po[j] }, 1.0f);
            }
        for (auto& p : po) { g.setColour (cyan.withAlpha (0.25f)); g.fillEllipse (p.x - 4, p.y - 4, 8, 8); g.setColour (cyan); g.fillEllipse (p.x - 1.6f, p.y - 1.6f, 3.2f, 3.2f); }
        for (auto& p : pi) { g.setColour (magenta.withAlpha (0.3f)); g.fillEllipse (p.x - 5, p.y - 5, 10, 10); g.setColour (magenta); g.fillEllipse (p.x - 2, p.y - 2, 4, 4); }

        // osciloscopio radial de la salida
        {
            juce::Path scope;
            const int N = 160;
            const int w = telemetry.scopeWrite.load();
            for (int i = 0; i <= N; ++i)
            {
                const int idx = (w - 1 - (N - 1 - (i % N)) * 4) & (EngineTelemetry::kScopeSize - 1);
                const float s = juce::jlimit (-1.0f, 1.0f, telemetry.scope[idx] * 1.5f);
                const float rr = R * 0.6f + s * R * 0.18f;
                const auto p = c.getPointOnCircumference (rr, (float) i * juce::MathConstants<float>::twoPi / N);
                if (i == 0) scope.startNewSubPath (p); else scope.lineTo (p);
            }
            scope.closeSubPath();
            g.setColour (cyan.withAlpha (0.2f + 0.3f * out));
            g.strokePath (scope, juce::PathStrokeType (5.0f));
            g.setColour (juce::Colours::white.withAlpha (0.5f + 0.5f * out));
            g.strokePath (scope, juce::PathStrokeType (1.2f));
        }

        // núcleo
        const float cr = R * 0.32f;
        juce::ColourGradient core (bg1.brighter (0.15f), c.x, c.y - cr, bg0, c.x, c.y + cr, false);
        g.setGradientFill (core);
        g.fillEllipse (c.x - cr, c.y - cr, cr * 2, cr * 2);
        g.setColour ((gate ? cyan : violet).withAlpha (0.8f));
        g.drawEllipse (c.x - cr, c.y - cr, cr * 2, cr * 2, 1.5f);

        auto textArea = juce::Rectangle<float> (cr * 2, cr * 2).withCentre (c);
        if (gate)
        {
            const float midi = telemetry.targetMidi.load();
            const int n = (int) std::lround (midi);
            static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
            const juce::String note = juce::String (names[((n % 12) + 12) % 12]) + juce::String (n / 12 - 1);
            const int cents = juce::roundToInt ((midi - (float) n) * 100.0f);

            g.setColour (juce::Colours::white);
            g.setFont (sans (cr * 0.62f, true));
            g.drawText (note, textArea.withTrimmedBottom (cr * 0.55f), juce::Justification::centredBottom);
            g.setFont (mono (cr * 0.2f));
            g.setColour (cyan);
            g.drawText (juce::String (telemetry.frequency.load(), 1) + " Hz", textArea.withTrimmedTop (cr * 1.3f).withHeight (cr * 0.3f), juce::Justification::centred);
            // barra de cents
            auto bar = juce::Rectangle<float> (cr * 1.1f, 3.0f).withCentre ({ c.x, c.y + cr * 0.72f });
            g.setColour (line);
            g.fillRect (bar);
            g.setColour (std::abs (cents) < 8 ? ok : magenta);
            g.fillRect (juce::Rectangle<float> (4.0f, 7.0f).withCentre ({ c.x + bar.getWidth() * 0.5f * (float) cents / 50.0f, bar.getCentreY() }));
        }
        else
        {
            g.setColour (dim.withAlpha (0.6f + 0.4f * std::sin (phase * 2.0f)));
            g.setFont (mono (cr * 0.17f, true));
            g.drawText ("LISTENING", textArea, juce::Justification::centred);
        }
    }

private:
    void timerCallback() override
    {
        phase += 0.04f;
        const float lvl = juce::jlimit (0.0f, 1.0f, (telemetry.levelDb.load() + 70.0f) / 64.0f);
        smoothLevel += 0.25f * (lvl - smoothLevel);
        smoothOut += 0.2f * (juce::jlimit (0.0f, 1.0f, telemetry.outputLevel.load()) - smoothOut);
        repaint();
    }

    EngineTelemetry& telemetry;
    float phase = 0.0f, smoothLevel = 0.0f, smoothOut = 0.0f;
};
} // namespace synthinking
