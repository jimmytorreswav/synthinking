#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace synthinking;

SynthinkingAudioProcessor::SynthinkingAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "SynthinkingState", createParameterLayout())
{
    for (auto& s : getParamSpecs())
        raw[s.id.toStdString()] = apvts.getRawParameterValue (s.id);
    chat = std::make_unique<ChatAgent> (*this);
    applyPreset (0);
}

SynthinkingAudioProcessor::~SynthinkingAudioProcessor()
{
    chat.reset();
}

bool SynthinkingAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    const bool inOk = in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
    const bool outOk = out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
    return inOk && outOk;
}

float SynthinkingAudioProcessor::get (const char* id) const
{
    auto it = raw.find (id);
    jassert (it != raw.end());
    return it != raw.end() ? it->second->load (std::memory_order_relaxed) : 0.0f;
}

EngineParams SynthinkingAudioProcessor::readParams() const
{
    EngineParams p;
    p.mode = (InputMode) (int) get ("mode");
    p.inGainDb = get ("inGain");
    p.gateDb = get ("gate");
    p.sensitivity = get ("sens");
    p.octave = get ("octave");
    p.semi = get ("semi");
    p.tuneAmt = get ("tuneAmt");
    p.key = (int) get ("key");
    p.scale = (int) get ("scale");
    p.legato = get ("legato") >= 0.5f;

    auto& s = p.synth;
    s.glideMs = get ("glide");
    s.osc1Wave = (Wave) (int) get ("o1Wave");
    s.unisonVoices = (int) get ("o1Voices");
    s.unisonDetune = get ("o1Detune");
    s.unisonSpread = get ("o1Spread");
    s.osc1Level = get ("o1Level");
    s.osc2Wave = (Wave) (int) get ("o2Wave");
    s.osc2Level = get ("o2Level");
    s.osc2Offset = get ("o2Oct") * 12.0f + get ("o2Semi") + get ("o2Fine") * 0.01f;
    s.ringMod = get ("ring");
    s.subLevel = get ("subLevel");
    s.noiseLevel = get ("noise");
    s.filterType = (FilterType) (int) get ("fType");
    s.cutoff = get ("cutoff");
    s.resonance = get ("reso");
    s.filterDrive = get ("fDrive");
    s.filterEnvAmt = get ("fEnv");
    s.keyTrack = get ("keyTrk");
    s.dynToCutoff = get ("dynCut");
    s.fA = get ("fA") * 0.001f; s.fD = get ("fD") * 0.001f; s.fS = get ("fS"); s.fR = get ("fR") * 0.001f;
    s.aA = get ("aA") * 0.001f; s.aD = get ("aD") * 0.001f; s.aS = get ("aS"); s.aR = get ("aR") * 0.001f;
    s.ampDynamics = get ("ampDyn");
    s.lfoWave = (LfoWave) (int) get ("lfoWave");
    s.lfoRate = get ("lfoRate");
    s.lfoPitchCents = get ("lfoPitch");
    s.lfoCutoff = get ("lfoCut");

    p.lfoVowel = get ("lfoVowel");
    p.vocMix = get ("vocMix"); p.vocShift = get ("vocShift"); p.vocRelease = get ("vocRel");
    p.fmtMix = get ("fmtMix"); p.fmtVowel = get ("fmtVowel"); p.fmtShift = get ("fmtShift"); p.fmtReso = get ("fmtReso");
    p.distType = (DistType) (int) get ("distType");
    p.distDrive = get ("distDrive"); p.distTone = get ("distTone"); p.distMix = get ("distMix");
    p.crBits = get ("crBits"); p.crRate = get ("crRate"); p.crMix = get ("crMix");
    p.choMix = get ("choMix"); p.choDepth = get ("choDepth"); p.choRate = get ("choRate");
    p.dlyMix = get ("dlyMix"); p.dlySync = get ("dlySync") >= 0.5f; p.dlyDiv = (int) get ("dlyDiv");
    p.dlyTimeMs = get ("dlyTime"); p.dlyFb = get ("dlyFb"); p.dlyPing = get ("dlyPing") >= 0.5f;
    p.revMix = get ("revMix"); p.revSize = get ("revSize"); p.revDamp = get ("revDamp");
    p.dryDb = get ("dry"); p.synthDb = get ("synthLvl"); p.outDb = get ("outGain");
    return p;
}

void SynthinkingAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.setParams (readParams());
    engine.prepare (sampleRate, samplesPerBlock);
    setLatencySamples (0);
}

void SynthinkingAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    midi.clear();

    double bpm = 120.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto b = pos->getBpm())
                bpm = *b;

    engine.setParams (readParams());
    engine.process (buffer, getTotalNumInputChannels(), bpm);
}

//==============================================================================
int SynthinkingAudioProcessor::getNumPrograms() { return PresetBank::get().size(); }

const juce::String SynthinkingAudioProcessor::getProgramName (int index)
{
    return PresetBank::get()[index].getDisplayName();
}

void SynthinkingAudioProcessor::applyPreset (int index)
{
    const auto& bank = PresetBank::get();
    index = juce::jlimit (0, bank.size() - 1, index);
    const auto& preset = bank[index];

    for (auto& s : getParamSpecs())
    {
        if (! s.inPresets) continue;
        auto* param = apvts.getParameter (s.id);
        auto it = preset.values.find (s.id);
        const float value = it != preset.values.end() ? it->second : s.def;
        param->setValueNotifyingHost (param->convertTo0to1 (value));
    }
    currentPreset = index;
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
}

void SynthinkingAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("preset", currentPreset.load(), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void SynthinkingAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            currentPreset = (int) tree.getProperty ("preset", 0);
            apvts.replaceState (tree);
        }
    }
}

//==============================================================================
// Herramientas del asistente IA
juce::String SynthinkingAudioProcessor::getToolReference() const
{
    juce::String r = "PARAMETERS (id | name | section | range or choices | description):\n";
    for (auto& s : getParamSpecs())
    {
        juce::String range;
        switch (s.kind)
        {
            case ParamSpec::Kind::choice:  range = "choices: " + s.choices.joinIntoString (", "); break;
            case ParamSpec::Kind::boolean: range = "on/off"; break;
            case ParamSpec::Kind::floating:
            case ParamSpec::Kind::integer:
                range = juce::String (s.min, 2) + " .. " + juce::String (s.max, 2) + (s.unit == "%" ? " (0..1 = 0..100%)" : (s.unit.isNotEmpty() ? " " + s.unit : juce::String()));
        }
        r << s.id << " | " << s.name << " | " << s.section << " | " << range << " | " << s.description
          << (s.inPresets ? "" : " [not stored in presets]") << "\n";
    }
    const auto& bank = PresetBank::get();
    r << "\nPRESET CATEGORIES (100 presets each): " << bank.getCategories().joinIntoString (", ") << "\n";
    r << "PRESET TAGS: " << bank.getAllTags().joinIntoString (", ") << "\n";
    return r;
}

juce::String SynthinkingAudioProcessor::describeState() const
{
    const auto& p = PresetBank::get()[currentPreset.load()];
    juce::String r = "Loaded preset: #" + juce::String (currentPreset.load()) + " " + p.getDisplayName()
                   + " (may have been edited since)\n";
    for (auto& s : getParamSpecs())
    {
        const float v = get (s.id.toRawUTF8());
        r << s.id << " = " << formatValue (s, v);
        if (s.kind == ParamSpec::Kind::floating) r << " (" << juce::String (v, 3) << ")";
        r << "\n";
    }
    return r;
}

juce::String SynthinkingAudioProcessor::setParameterFromText (const juce::String& id, const juce::String& text, bool& ok)
{
    ok = false;
    const auto* spec = findSpec (id);
    auto* param = apvts.getParameter (id);
    if (spec == nullptr || param == nullptr)
        return "unknown parameter '" + id + "'";

    const auto t = text.trim();
    float value = 0.0f;
    switch (spec->kind)
    {
        case ParamSpec::Kind::choice:
        {
            int idx = -1;
            for (int i = 0; i < spec->choices.size(); ++i)
                if (spec->choices[i].equalsIgnoreCase (t) || spec->choices[i].removeCharacters (" ").equalsIgnoreCase (t.removeCharacters (" ")))
                    idx = i;
            if (idx < 0 && t.containsOnly ("0123456789")) idx = t.getIntValue();
            if (idx < 0 || idx >= spec->choices.size())
                return id + ": invalid choice '" + t + "' (valid: " + spec->choices.joinIntoString (", ") + ")";
            value = (float) idx;
            break;
        }
        case ParamSpec::Kind::boolean:
        {
            const auto l = t.toLowerCase();
            value = (l == "on" || l == "true" || l == "1" || l == "yes" || l == "si" || l == "sí") ? 1.0f : 0.0f;
            break;
        }
        case ParamSpec::Kind::floating:
        case ParamSpec::Kind::integer:
        {
            auto l = t.toLowerCase().removeCharacters (" ");
            if (! l.containsAnyOf ("0123456789"))
                return id + ": value '" + t + "' is not a number";
            double mult = 1.0;
            if (l.endsWithChar ('%')) mult = 0.01;
            else if (l.endsWith ("khz") || l.endsWithChar ('k')) mult = 1000.0;
            else if (l.endsWith ("s") && ! l.endsWith ("ms") && spec->unit == "ms") mult = 1000.0;
            value = (float) (l.retainCharacters ("0123456789.-").getDoubleValue() * mult);
        }
    }

    value = juce::jlimit (spec->min, spec->max, value);
    param->setValueNotifyingHost (param->convertTo0to1 (value));
    ok = true;
    return spec->name + " -> " + formatValue (*spec, get (id.toRawUTF8()));
}

juce::String SynthinkingAudioProcessor::executeTool (const juce::String& name, const juce::var& input, bool& isError)
{
    isError = false;
    const auto& bank = PresetBank::get();

    if (name == "get_state")
        return describeState();

    if (name == "set_parameters")
    {
        juce::StringArray done, errors;
        if (auto* changes = input["changes"].getArray())
        {
            for (auto& c : *changes)
            {
                bool ok = false;
                auto res = setParameterFromText (c["id"].toString(), c["value"].toString(), ok);
                (ok ? done : errors).add (res);
            }
        }
        if (done.isEmpty() && errors.isEmpty()) { isError = true; return "no changes given"; }
        isError = done.isEmpty();
        juce::String r = done.joinIntoString (" | ");
        if (! errors.isEmpty()) r << (r.isNotEmpty() ? "\n" : "") << "Errors: " << errors.joinIntoString ("; ");
        return r;
    }

    if (name == "search_presets")
    {
        const int limit = juce::jlimit (1, 30, (int) input["limit"]);
        const auto results = bank.search (input["query"].toString(), input["category"].toString(), limit);
        if (results.isEmpty()) return "No presets matched. Try other tags or an empty category.";
        juce::String r;
        for (int idx : results)
        {
            const auto& p = bank[idx];
            r << "#" << idx << " | " << p.name << " | " << p.category << " | " << p.tags.joinIntoString (", ") << "\n";
        }
        return r;
    }

    if (name == "load_preset")
    {
        const int idx = (int) input["index"];
        if (idx < 0 || idx >= bank.size()) { isError = true; return "index out of range (0-999)"; }
        applyPreset (idx);
        return "Preset cargado: " + bank[idx].getDisplayName();
    }

    isError = true;
    return "unknown tool " + name;
}

//==============================================================================
juce::AudioProcessorEditor* SynthinkingAudioProcessor::createEditor()
{
    return new SynthinkingAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SynthinkingAudioProcessor();
}
