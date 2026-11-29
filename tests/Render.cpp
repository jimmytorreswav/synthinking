// SynthinkingRender - pruebas offline:
//  1) precisión y latencia del detector de tono por modo
//  2) los 1000 presets: NaN, picos, nivel y coste de CPU
//  3) herramientas del asistente IA (sin red)
//  4) WAVs de demostración (uno por categoría)
//
// Uso: SynthinkingRender [carpeta_salida]

#include "../Source/PluginProcessor.h"
#include <juce_audio_formats/juce_audio_formats.h>

using namespace synthinking;

namespace
{
constexpr double kFs = 48000.0;
constexpr int kBlock = 256;

struct Note { float midi; float start, dur; float vel; };

/** Señal tipo instrumento: armónicos con caída, ataque de púa y algo de ruido. */
juce::AudioBuffer<float> synthPerformance (const std::vector<Note>& notes, float total, bool voiceLike, bool vibrato = true)
{
    juce::AudioBuffer<float> b (1, (int) (total * kFs));
    b.clear();
    juce::Random rnd (42);
    auto* d = b.getWritePointer (0);
    for (auto& n : notes)
    {
        const int s0 = (int) (n.start * kFs), len = (int) (n.dur * kFs);
        double phase = 0.0;
        for (int i = 0; i < len && s0 + i < b.getNumSamples(); ++i)
        {
            const float t = (float) i / (float) kFs;
            const float vib = (voiceLike && vibrato) ? 0.25f * std::sin (2.0f * kPiF * 5.5f * t) * juce::jmin (1.0f, t * 2.0f) : 0.0f;
            const double f = midiToHz (n.midi + vib);
            phase += f / kFs;
            float s = 0.0f;
            for (int h = 1; h <= 12; ++h)
            {
                if (f * h > kFs * 0.45) break;
                const float amp = voiceLike ? (h == 1 ? 1.0f : (h < 5 ? 0.6f : 0.25f) / (float) h * 2.0f) : 1.0f / (float) h;
                s += amp * std::sin ((float) (2.0 * kPi * phase * h));
            }
            const float att = juce::jmin (1.0f, t / (voiceLike ? 0.04f : 0.004f));
            const float rel = juce::jmin (1.0f, (float) (len - i) / (float) (0.02 * kFs));
            const float env = voiceLike ? att * rel : att * rel * std::exp (-t * 1.2f);
            d[s0 + i] += 0.25f * n.vel * env * s + 0.002f * (rnd.nextFloat() - 0.5f);
        }
    }
    return b;
}

std::vector<Note> melody (float baseMidi, bool legato)
{
    const int steps[] = { 0, 3, 5, 7, 10, 7, 5, 3, 0, -2, 0, 12 };
    std::vector<Note> v;
    float t = 0.1f;
    for (int i = 0; i < 12; ++i)
    {
        const float dur = (i % 4 == 3) ? 0.6f : 0.3f;
        v.push_back ({ baseMidi + steps[i], t, legato ? dur + 0.01f : dur * 0.85f, 0.6f + 0.4f * (float) (i % 3) / 2.0f });
        t += dur;
    }
    return v;
}

void writeWav (const juce::File& f, const juce::AudioBuffer<float>& b)
{
    f.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> os (f.createOutputStream().release());
    if (auto* w = wav.createWriterFor (os.get(), kFs, (unsigned) b.getNumChannels(), 24, {}, 0))
    {
        os.release();
        std::unique_ptr<juce::AudioFormatWriter> writer (w);
        writer->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    }
}

juce::AudioBuffer<float> runThrough (SynthinkingAudioProcessor& proc, const juce::AudioBuffer<float>& input, double& seconds)
{
    juce::AudioBuffer<float> io (2, input.getNumSamples());
    io.copyFrom (0, 0, input, 0, 0, input.getNumSamples());
    io.copyFrom (1, 0, input, 0, 0, input.getNumSamples());
    juce::MidiBuffer midi;
    const auto t0 = juce::Time::getMillisecondCounterHiRes();
    for (int pos = 0; pos < io.getNumSamples(); pos += kBlock)
    {
        const int n = juce::jmin (kBlock, io.getNumSamples() - pos);
        juce::AudioBuffer<float> view (io.getArrayOfWritePointers(), 2, pos, n);
        proc.processBlock (view, midi);
    }
    seconds = (juce::Time::getMillisecondCounterHiRes() - t0) * 0.001;
    return io;
}

void setParam (SynthinkingAudioProcessor& p, const char* id, float value)
{
    auto* param = p.apvts.getParameter (id);
    param->setValueNotifyingHost (param->convertTo0to1 (value));
}

int testTracker()
{
    std::printf ("\n== 1) Detector de tono ==\n");
    int failures = 0;
    struct Case { InputMode mode; const char* name; float lo, hi; };
    for (auto c : { Case { InputMode::bass, "Bass", 28, 64 }, Case { InputMode::guitar, "Guitar", 40, 86 }, Case { InputMode::voice, "Voice", 45, 81 } })
    {
        float worstCents = 0, worstLatency = 0;
        for (float m = c.lo; m <= c.hi; m += 3.0f)
        {
            Tracker tr;
            tr.prepare (kFs);
            tr.setMode (c.mode);
            tr.setGateDb (-50);
            tr.setSensitivity (0.35f);
            auto sig = synthPerformance ({ { m, 0.05f, 0.6f, 1.0f } }, 0.7f, c.mode == InputMode::voice, false);
            int triggerAt = -1;
            float sumErr = 0; int cnt = 0;
            for (int i = 0; i < sig.getNumSamples(); ++i)
            {
                float cond;
                auto ev = tr.process (sig.getSample (0, i), cond);
                if (ev.trigger && triggerAt < 0) triggerAt = i;
                if (tr.isGateOpen() && i > (int) (0.25 * kFs) && i < (int) (0.5 * kFs))
                { sumErr += std::abs (tr.getMidiNote() - m) * 100.0f; ++cnt; }
            }
            const float cents = cnt ? sumErr / (float) cnt : 9999.0f;
            const float latency = triggerAt < 0 ? 9999.0f : (float) ((triggerAt - 0.05 * kFs) / kFs * 1000.0);
            worstCents = juce::jmax (worstCents, cents);
            worstLatency = juce::jmax (worstLatency, latency);
            if (cents > 10.0f || latency > 80.0f)
            {
                ++failures;
                std::printf ("   FALLO %s midi %.0f (%.1f Hz): error %.1f cents, latencia %.1f ms\n", c.name, m, midiToHz (m), cents, latency);
            }
        }
        std::printf ("  %-6s  peor error medio: %5.2f cents   peor latencia de disparo: %5.1f ms\n", c.name, worstCents, worstLatency);
    }
    return failures;
}
juce::Component* findById (juce::Component* c, const juce::String& id)
{
    if (c->getComponentID() == id) return c;
    for (auto* child : c->getChildren())
        if (auto* f = findById (child, id)) return f;
    return nullptr;
}

int snapshot (const juce::File& outDir)
{
    SynthinkingAudioProcessor proc;
    proc.setPlayConfigDetails (2, 2, kFs, kBlock);
    proc.prepareToPlay (kFs, kBlock);
    setParam (proc, "mode", 2);
    proc.applyPreset (118); // Supersaw
    // alimenta una nota para que el Neural Core muestre actividad
    auto sig = synthPerformance ({ { 57, 0.0f, 2.0f, 1.0f } }, 1.2f, true);
    double secs = 0;
    runThrough (proc, sig, secs);

    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    ed->setSize (1440, 800);
    for (int page = 0; page < 2; ++page)
    {
        if (auto* tab = dynamic_cast<juce::Button*> (findById (ed.get(), page == 0 ? "synthTab" : "fxTab")))
            tab->onClick();
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        auto f = outDir.getChildFile (page == 0 ? "ui_synth.png" : "ui_fx.png");
        f.deleteFile();
        juce::FileOutputStream os (f);
        juce::PNGImageFormat().writeImageToStream (img, os);
        std::printf ("snapshot -> %s\n", f.getFullPathName().toRawUTF8());
    }
    return 0;
}
} // namespace

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI juceInit;
    const juce::File outDir = (argc > 1 && juce::String (argv[1]) != "--snapshot") ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[1])
                                       : juce::File::getCurrentWorkingDirectory().getChildFile ("render-out");
    outDir.createDirectory();
    for (int i = 1; i < argc; ++i)
        if (juce::String (argv[i]) == "--snapshot") return snapshot (outDir);

    int failures = testTracker();

    // ---- 2) todos los presets
    std::printf ("\n== 2) 1000 presets ==\n");
    SynthinkingAudioProcessor proc;
    proc.setPlayConfigDetails (2, 2, kFs, kBlock);
    proc.prepareToPlay (kFs, kBlock);
    setParam (proc, "mode", 1);    // guitar
    setParam (proc, "octave", 1);

    const auto guitar = synthPerformance (melody (52, false), 4.5f, false);
    const auto voice = synthPerformance (melody (57, true), 4.5f, true);
    writeWav (outDir.getChildFile ("input_guitar.wav"), guitar);
    writeWav (outDir.getChildFile ("input_voice.wav"), voice);

    const auto& bank = PresetBank::get();
    double totalCpu = 0.0, totalAudio = 0.0;
    int silent = 0, hot = 0, nans = 0;
    for (const auto& cat : bank.getCategories())
    {
        float catPeakMax = 0, catRmsSum = 0;
        int count = 0;
        for (int idx : bank.getIndicesForCategory (cat))
        {
            proc.applyPreset (idx);
            proc.prepareToPlay (kFs, kBlock); // estado limpio por preset
            double secs = 0;
            const bool isVoiceCat = cat == "Vocoder" || cat == "Vocal & Formant";
            const auto out = runThrough (proc, isVoiceCat ? voice : guitar, secs);
            totalCpu += secs;
            totalAudio += out.getNumSamples() / kFs;

            float peak = 0; double sq = 0; bool bad = false;
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < out.getNumSamples(); ++i)
                {
                    const float s = out.getSample (ch, i);
                    if (! std::isfinite (s)) bad = true;
                    peak = juce::jmax (peak, std::abs (s));
                    sq += (double) s * s;
                }
            const float rms = (float) std::sqrt (sq / (2.0 * out.getNumSamples()));
            if (bad) { ++nans; std::printf ("   NaN/Inf en #%d %s\n", idx, bank[idx].getDisplayName().toRawUTF8()); }
            if (rms < 0.003f) { ++silent; std::printf ("   casi en silencio #%d %s (rms %.4f)\n", idx, bank[idx].getDisplayName().toRawUTF8(), rms); }
            if (peak > 1.0f) { ++hot; std::printf ("   pico alto #%d %s (%.2f)\n", idx, bank[idx].getDisplayName().toRawUTF8(), peak); }
            catPeakMax = juce::jmax (catPeakMax, peak);
            catRmsSum += rms;
            ++count;

            if (idx % 100 == 7) // un WAV de ejemplo por categoría
                writeWav (outDir.getChildFile (juce::String (idx).paddedLeft ('0', 3) + "_"
                                               + bank[idx].getDisplayName().replace (" / ", "__").replace (" ", "_").replace ("&", "and") + ".wav"), out);
        }
        std::printf ("  %-17s  rms medio %6.1f dBFS   pico max %6.1f dBFS\n", cat.toRawUTF8(),
                     gainToDb (catRmsSum / (float) count), gainToDb (catPeakMax));
    }
    std::printf ("  CPU: %.1fx tiempo real (%.2f%% de un núcleo a 48 kHz)\n", totalAudio / totalCpu, 100.0 * totalCpu / totalAudio);
    std::printf ("  NaN: %d   casi silencio: %d   picos > 0 dBFS: %d\n", nans, silent, hot);
    failures += nans + silent + hot;

    // ---- 3) herramientas de la IA
    std::printf ("\n== 3) Herramientas del asistente ==\n");
    bool err = false;
    auto changes = juce::JSON::parse (R"({"changes":[{"id":"cutoff","value":"1.2k"},{"id":"distType","value":"fold"},{"id":"revMix","value":"40%"},{"id":"legato","value":"off"},{"id":"nope","value":"1"}]})");
    auto r = proc.executeTool ("set_parameters", changes, err);
    std::printf ("  set_parameters -> %s\n", r.toRawUTF8());
    const bool okSet = std::abs (proc.apvts.getRawParameterValue ("cutoff")->load() - 1200.0f) < 1.0f
                    && (int) proc.apvts.getRawParameterValue ("distType")->load() == 2
                    && std::abs (proc.apvts.getRawParameterValue ("revMix")->load() - 0.4f) < 0.001f
                    && proc.apvts.getRawParameterValue ("legato")->load() < 0.5f
                    && r.contains ("unknown parameter");
    std::printf ("  valores aplicados correctamente: %s\n", okSet ? "OK" : "FALLO");
    failures += okSet ? 0 : 1;

    r = proc.executeTool ("search_presets", juce::JSON::parse (R"({"query":"supersaw wide delay","category":"","limit":5})"), err);
    std::printf ("  search_presets 'supersaw wide delay':\n%s", r.toRawUTF8());
    r = proc.executeTool ("search_presets", juce::JSON::parse (R"({"query":"vocoder robot","category":"Vocoder","limit":3})"), err);
    std::printf ("  search_presets 'vocoder robot' en Vocoder:\n%s", r.toRawUTF8());
    r = proc.executeTool ("load_preset", juce::JSON::parse (R"({"index":512})"), err);
    std::printf ("  load_preset 512 -> %s (preset actual %d)\n", r.toRawUTF8(), proc.getCurrentPresetIndex());
    failures += proc.getCurrentPresetIndex() == 512 ? 0 : 1;
    std::printf ("  referencia para el prompt: %d caracteres\n", proc.getToolReference().length());

    // nombres únicos
    juce::StringArray names;
    for (int i = 0; i < bank.size(); ++i) names.add (bank[i].getDisplayName());
    names.removeDuplicates (false);
    std::printf ("  presets con nombre único: %d / %d\n", names.size(), bank.size());
    failures += names.size() == bank.size() ? 0 : 1;

    std::printf ("\nWAVs en: %s\n%s (%d fallos)\n", outDir.getFullPathName().toRawUTF8(), failures == 0 ? "TODO OK" : "HAY FALLOS", failures);
    return failures == 0 ? 0 : 1;
}
