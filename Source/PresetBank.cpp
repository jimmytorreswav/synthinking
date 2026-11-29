#include "PresetBank.h"
#include "Params.h"

namespace synthinking
{
namespace
{
struct Gen
{
    juce::Random rng;
    std::map<juce::String, float>& v;

    float u (float a, float b) { return a + (b - a) * rng.nextFloat(); }
    float logU (float a, float b) { return a * std::pow (b / a, rng.nextFloat()); }
    int ri (int a, int b) { return a + rng.nextInt (b - a + 1); }
    bool chance (float p) { return rng.nextFloat() < p; }
    template <typename T> T pick (std::initializer_list<T> list) { return *(list.begin() + rng.nextInt ((int) list.size())); }
    void set (const char* id, float value) { v[id] = value; }
};

enum Wave { saw = 0, square, pulse, triangle, sine };
enum Scale { chromatic = 0, major, minor, dorian, phrygian, mixolydian, harmMinor, majPenta, minPenta, blues };

void commonLead (Gen& g)
{
    g.set ("glide", g.logU (10, 90));
    g.set ("ampDyn", g.u (0.4f, 0.8f));
    g.set ("aA", g.logU (1, 12));
    g.set ("aR", g.logU (80, 400));
    g.set ("dynCut", g.u (0.1f, 0.5f));
    if (g.chance (0.5f)) { g.set ("dlyMix", g.u (0.08f, 0.3f)); g.set ("dlyDiv", (float) g.pick ({ 1, 4, 5, 6 })); g.set ("dlyFb", g.u (0.2f, 0.5f)); }
    if (g.chance (0.4f)) { g.set ("revMix", g.u (0.05f, 0.25f)); g.set ("revSize", g.u (0.4f, 0.8f)); }
}

void vibrato (Gen& g, float maxCents)
{
    g.set ("lfoWave", 0);
    g.set ("lfoRate", g.u (4.5f, 6.5f));
    g.set ("lfoPitch", g.u (0, maxCents));
}

void classic (Gen& g)
{
    commonLead (g);
    g.set ("o1Wave", (float) g.pick ({ saw, saw, square, pulse }));
    if (g.chance (0.6f))
    {
        g.set ("o2Wave", (float) g.pick ({ saw, square, pulse, triangle }));
        g.set ("o2Level", g.u (0.2f, 0.6f));
        g.set ("o2Oct", (float) g.pick ({ 0, 0, -1, 1 }));
        g.set ("o2Fine", g.u (-15, 15));
    }
    g.set ("cutoff", g.logU (1200, 6000));
    g.set ("reso", g.u (0.1f, 0.5f));
    g.set ("fEnv", g.u (0.1f, 0.5f));
    g.set ("fD", g.logU (150, 800));
    g.set ("fDrive", g.u (0.0f, 0.4f));
    g.set ("glide", g.logU (20, 150));
    vibrato (g, 25);
    if (g.chance (0.3f)) g.set ("subLevel", g.u (0.1f, 0.4f));
}

void supersaw (Gen& g)
{
    commonLead (g);
    g.set ("o1Wave", g.chance (0.9f) ? (float) saw : (float) pulse);
    g.set ("o1Voices", (float) g.ri (5, 7));
    g.set ("o1Detune", g.u (0.3f, 0.7f));
    g.set ("o1Spread", g.u (0.6f, 1.0f));
    if (g.chance (0.5f)) { g.set ("o2Wave", saw); g.set ("o2Level", g.u (0.1f, 0.4f)); g.set ("o2Oct", (float) g.pick ({ -1, 1 })); }
    g.set ("cutoff", g.logU (3000, 12000));
    g.set ("reso", g.u (0.0f, 0.25f));
    g.set ("fEnv", g.u (0.0f, 0.3f));
    if (g.chance (0.5f)) { g.set ("choMix", g.u (0.2f, 0.5f)); g.set ("choDepth", g.u (0.3f, 0.6f)); }
    g.set ("revMix", g.u (0.15f, 0.4f));
    g.set ("revSize", g.u (0.6f, 0.9f));
    g.set ("dlyMix", g.u (0.12f, 0.3f));
    g.set ("aR", g.logU (150, 600));
    if (g.chance (0.4f)) g.set ("subLevel", g.u (0.1f, 0.3f));
    vibrato (g, 10);
}

void hardTune (Gen& g)
{
    commonLead (g);
    g.set ("tuneAmt", g.u (0.9f, 1.0f));
    g.set ("scale", (float) g.pick ({ major, minor, minPenta, majPenta, dorian, harmMinor, chromatic }));
    g.set ("key", (float) g.ri (0, 11));
    g.set ("glide", g.logU (1, 25));
    g.set ("legato", g.chance (0.5f) ? 1.0f : 0.0f);
    g.set ("o1Wave", (float) g.pick ({ square, pulse, saw, saw }));
    g.set ("o1Voices", (float) g.ri (1, 3));
    g.set ("o1Detune", g.u (0.1f, 0.3f));
    g.set ("cutoff", g.logU (2500, 10000));
    g.set ("reso", g.u (0.05f, 0.35f));
    if (g.chance (0.3f)) { g.set ("fmtMix", g.u (0.2f, 0.5f)); g.set ("fmtVowel", g.u (0, 1)); }
    if (g.chance (0.4f)) { g.set ("o2Wave", sine); g.set ("o2Level", g.u (0.2f, 0.5f)); g.set ("o2Oct", 1); }
    g.set ("dlyMix", g.u (0.1f, 0.3f));
    g.set ("dlySync", 1);
    g.set ("dlyDiv", (float) g.pick ({ 4, 5, 7 }));
    g.set ("lfoPitch", 0);
}

void vocal (Gen& g)
{
    commonLead (g);
    g.set ("fmtMix", g.u (0.6f, 1.0f));
    g.set ("fmtVowel", g.u (0, 1));
    g.set ("fmtShift", g.u (-7, 7));
    g.set ("fmtReso", g.u (0.3f, 0.8f));
    if (g.chance (0.6f))
    {
        g.set ("lfoVowel", g.u (0.15f, 0.7f));
        g.set ("lfoWave", (float) g.pick ({ 0, 1, 4 }));
        g.set ("lfoRate", g.logU (0.2f, 4.0f));
    }
    g.set ("o1Wave", (float) g.pick ({ saw, saw, pulse }));
    g.set ("o1Voices", (float) g.ri (1, 4));
    g.set ("cutoff", g.logU (6000, 14000));
    g.set ("reso", g.u (0.0f, 0.2f));
    g.set ("noise", g.u (0.0f, 0.1f));
    if (g.chance (0.4f)) g.set ("choMix", g.u (0.15f, 0.4f));
}

void vocoderCat (Gen& g)
{
    commonLead (g);
    g.set ("vocMix", g.u (0.8f, 1.0f));
    g.set ("vocShift", g.chance (0.3f) ? 0.0f : g.u (-12, 12));
    g.set ("vocRel", g.logU (15, 80));
    g.set ("o1Wave", (float) g.pick ({ saw, saw, pulse, square }));
    g.set ("o1Voices", (float) g.ri (1, 7));
    g.set ("o1Detune", g.u (0.1f, 0.5f));
    g.set ("o2Wave", saw);
    g.set ("o2Level", g.u (0.0f, 0.5f));
    g.set ("o2Oct", (float) g.pick ({ 0, -1, 1 }));
    g.set ("noise", g.u (0.05f, 0.2f));
    g.set ("cutoff", g.logU (8000, 18000));
    g.set ("reso", g.u (0.0f, 0.15f));
    g.set ("fEnv", 0.0f);
    g.set ("revMix", g.u (0.1f, 0.3f));
    if (g.chance (0.4f)) { g.set ("tuneAmt", 1.0f); g.set ("scale", (float) g.pick ({ major, minor, minPenta })); g.set ("key", (float) g.ri (0, 11)); g.set ("glide", 5); }
}

void distorted (Gen& g)
{
    commonLead (g);
    g.set ("distMix", g.u (0.6f, 1.0f));
    g.set ("distType", (float) g.ri (0, 4));
    g.set ("distDrive", g.u (0.4f, 1.0f));
    g.set ("distTone", g.u (0.3f, 0.8f));
    g.set ("fDrive", g.u (0.3f, 0.8f));
    g.set ("reso", g.u (0.2f, 0.7f));
    g.set ("cutoff", g.logU (1500, 8000));
    g.set ("o1Wave", (float) g.pick ({ saw, square, pulse }));
    if (g.chance (0.5f)) { g.set ("o2Wave", (float) g.pick ({ saw, square })); g.set ("o2Level", g.u (0.2f, 0.5f)); g.set ("o2Semi", (float) g.pick ({ 0, 7, 12, -12 })); }
    if (g.chance (0.4f)) g.set ("subLevel", g.u (0.2f, 0.5f));
    vibrato (g, 20);
}

void lofi (Gen& g)
{
    commonLead (g);
    g.set ("crMix", g.u (0.5f, 1.0f));
    g.set ("crBits", g.u (3, 10));
    g.set ("crRate", g.u (0.1f, 0.7f));
    g.set ("o1Wave", (float) g.pick ({ square, pulse, triangle, saw }));
    g.set ("glide", g.logU (1, 30));
    g.set ("fType", 1);
    g.set ("cutoff", g.logU (3000, 16000));
    g.set ("reso", g.u (0.0f, 0.3f));
    if (g.chance (0.5f)) { g.set ("tuneAmt", g.u (0.7f, 1.0f)); g.set ("scale", chromatic); }
    if (g.chance (0.3f)) { g.set ("distMix", g.u (0.2f, 0.5f)); g.set ("distType", 0); }
    vibrato (g, 30);
}

void acid (Gen& g)
{
    commonLead (g);
    g.set ("o1Wave", (float) g.pick ({ saw, saw, square }));
    g.set ("fType", 0);
    g.set ("reso", g.u (0.6f, 0.92f));
    g.set ("cutoff", g.logU (200, 1200));
    g.set ("fEnv", g.u (0.4f, 0.9f));
    g.set ("fA", g.logU (0.5f, 5));
    g.set ("fD", g.logU (80, 400));
    g.set ("fS", g.u (0.0f, 0.2f));
    g.set ("glide", g.logU (30, 120));
    g.set ("legato", g.chance (0.5f) ? 1.0f : 0.0f);
    g.set ("keyTrk", g.u (0.3f, 0.8f));
    if (g.chance (0.7f)) { g.set ("distMix", g.u (0.2f, 0.6f)); g.set ("distType", (float) g.pick ({ 0, 3 })); g.set ("distDrive", g.u (0.2f, 0.6f)); }
    g.set ("dlyMix", g.u (0.1f, 0.3f));
}

void ambient (Gen& g)
{
    commonLead (g);
    g.set ("aA", g.logU (80, 1500));
    g.set ("aR", g.logU (600, 4000));
    g.set ("o1Voices", (float) g.ri (3, 7));
    g.set ("o1Spread", g.u (0.8f, 1.0f));
    g.set ("o1Detune", g.u (0.2f, 0.5f));
    g.set ("o1Wave", (float) g.pick ({ saw, triangle, sine, pulse }));
    g.set ("choMix", g.u (0.3f, 0.7f));
    g.set ("revMix", g.u (0.4f, 0.8f));
    g.set ("revSize", g.u (0.7f, 1.0f));
    g.set ("dlyMix", g.u (0.2f, 0.4f));
    g.set ("dlyFb", g.u (0.4f, 0.7f));
    g.set ("cutoff", g.logU (1500, 6000));
    g.set ("lfoWave", (float) g.pick ({ 0, 1 }));
    g.set ("lfoRate", g.logU (0.1f, 1.0f));
    g.set ("lfoCut", g.u (0.05f, 0.25f));
    g.set ("glide", g.logU (80, 400));
    g.set ("ampDyn", g.u (0.2f, 0.5f));
}

void glitch (Gen& g)
{
    commonLead (g);
    g.set ("lfoWave", (float) g.pick ({ 4, 4, 3, 2 }));
    g.set ("lfoRate", g.logU (2, 15));
    g.set ("lfoCut", g.u (0.3f, 0.9f));
    g.set ("o1Wave", (float) g.ri (0, 4));
    g.set ("o2Wave", (float) g.ri (0, 4));
    g.set ("o2Level", g.u (0.2f, 0.6f));
    g.set ("o2Semi", (float) g.pick ({ 5, 7, 12, -5, 3, 6 }));
    g.set ("reso", g.u (0.3f, 0.8f));
    g.set ("cutoff", g.logU (500, 5000));
    if (g.chance (0.5f)) g.set ("ring", g.u (0.3f, 1.0f));
    if (g.chance (0.5f)) { g.set ("distMix", g.u (0.4f, 1.0f)); g.set ("distType", (float) g.pick ({ 2, 4 })); g.set ("distDrive", g.u (0.3f, 0.9f)); }
    if (g.chance (0.4f)) { g.set ("crMix", g.u (0.3f, 0.8f)); g.set ("crBits", g.u (4, 12)); g.set ("crRate", g.u (0.0f, 0.5f)); }
    if (g.chance (0.3f)) { g.set ("fmtMix", g.u (0.4f, 0.9f)); g.set ("lfoVowel", g.u (0.5f, 1.0f)); }
}

struct CategoryDef
{
    const char* name;
    void (*fn) (Gen&);
    const char* adjectives[10];
    const char* nouns[10];
};

const CategoryDef kCategories[] = {
    { "Classic Leads", classic, { "Golden", "Vintage", "Silver", "Analog", "Velvet", "Royal", "Burning", "Midnight", "Crystal", "Electric" },
                                { "Lead", "Solo", "Line", "Voice", "Hero", "Flight", "Sky", "Anthem", "Wire", "Saw" } },
    { "Supersaw", supersaw, { "Neon", "Hyper", "Euphoric", "Massive", "Stellar", "Titan", "Prism", "Arena", "Infinite", "Solar" },
                            { "Wall", "Horizon", "Trance", "Storm", "Rise", "Wave", "Choir", "Beam", "Galaxy", "Drop" } },
    { "Hard Tune", hardTune, { "Robo", "Chrome", "Auto", "Cyber", "Pixel", "Liquid", "Glossy", "Digital", "Snap", "Laser" },
                             { "Tune", "Voice", "Pop", "Hook", "Diva", "Star", "Glide", "Step", "Idol", "Melody" } },
    { "Vocal & Formant", vocal, { "Human", "Talking", "Whisper", "Choral", "Throat", "Mouth", "Vowel", "Siren", "Ghost", "Spirit" },
                                { "Formant", "Ahh", "Ooh", "Yeah", "Speaker", "Chant", "Breath", "Mantra", "Echo", "Tongue" } },
    { "Vocoder", vocoderCat, { "Machine", "Android", "Synthetic", "Radio", "Orbital", "Neural", "Binary", "Quantum", "Tin", "Satellite" },
                             { "Vocoder", "Speech", "Broadcast", "Choir", "Transmit", "Talker", "Signal", "Oracle", "Message", "Mind" } },
    { "Distorted", distorted, { "Savage", "Molten", "Brutal", "Scorched", "Feral", "Rusty", "Volcanic", "Toxic", "Grinding", "Raging" },
                              { "Scream", "Fuzz", "Razor", "Beast", "Engine", "Blade", "Riot", "Howl", "Saw", "Crunch" } },
    { "Lo-Fi & Crushed", lofi, { "8-Bit", "Dusty", "Broken", "Cassette", "Retro", "Arcade", "Crushed", "Cheap", "Pocket", "Faded" },
                               { "Chip", "Console", "Tape", "Toy", "Bit", "Cartridge", "Pixel", "Memory", "Radio", "Glitch" } },
    { "Acid & Squelch", acid, { "Acid", "Squelchy", "Rubber", "Wet", "Sticky", "Sour", "Bubbly", "Slimy", "Twisted", "Chewy" },
                              { "303", "Line", "Worm", "Squelch", "Jelly", "Drip", "Snake", "Loop", "Slide", "Bubble" } },
    { "Ambient & Wide", ambient, { "Floating", "Distant", "Frozen", "Endless", "Misty", "Lunar", "Ethereal", "Deep", "Celestial", "Glass" },
                                 { "Pad", "Drift", "Bloom", "Halo", "Space", "Aurora", "Tide", "Dream", "Ocean", "Cloud" } },
    { "Glitch & FX", glitch, { "Glitchy", "Random", "Chaotic", "Fractured", "Mutant", "Alien", "Warped", "Stuttering", "Corrupted", "Unstable" },
                             { "Matrix", "Circuit", "Data", "Error", "Signal", "Swarm", "Code", "Core", "Pulse", "Void" } },
};

juce::StringArray deriveTags (const std::map<juce::String, float>& v, const juce::String& category)
{
    juce::StringArray t;
    auto get = [&v] (const char* id) { auto it = v.find (id); return it != v.end() ? it->second : 0.0f; };
    static const char* waveNames[] = { "saw", "square", "pulse", "triangle", "sine" };
    t.add (waveNames[juce::jlimit (0, 4, (int) get ("o1Wave"))]);
    if (get ("o1Voices") >= 4) { t.add ("unison"); if ((int) get ("o1Wave") == 0) t.add ("supersaw"); }
    if (get ("o1Voices") >= 3 && get ("o1Spread") > 0.6f) t.add ("wide");
    if (get ("o1Voices") <= 1 && get ("choMix") < 0.1f) t.add ("mono");
    if (get ("cutoff") > 6000) t.add ("bright");
    if (get ("cutoff") < 1200) t.add ("dark");
    if (get ("reso") > 0.6f) t.add ("resonant");
    if (get ("distMix") > 0.3f)
    {
        static const char* d[] = { "soft-clip", "hard-clip", "wavefold", "tube", "rectify" };
        t.add ("distorted"); t.add ("aggressive"); t.add (d[juce::jlimit (0, 4, (int) get ("distType"))]);
    }
    if (get ("crMix") > 0.3f) { t.add ("lofi"); t.add ("bitcrushed"); t.add ("chiptune"); }
    if (get ("vocMix") > 0.5f) { t.add ("vocoder"); t.add ("talking"); t.add ("robot"); }
    if (get ("fmtMix") > 0.4f) { t.add ("formant"); t.add ("vowel"); t.add ("vocal"); }
    if (get ("tuneAmt") > 0.7f) { t.add ("hardtune"); t.add ("autotune"); }
    if (get ("revMix") > 0.3f) { t.add ("ambient"); t.add ("reverb"); }
    if (get ("dlyMix") > 0.2f) t.add ("delay");
    if (get ("choMix") > 0.2f) t.add ("chorus");
    if (get ("glide") > 120) { t.add ("glide"); t.add ("portamento"); }
    if (get ("lfoPitch") > 15) t.add ("vibrato");
    if (get ("lfoCut") > 0.3f) t.add ("wobble");
    if ((int) get ("lfoWave") == 4 && get ("lfoCut") > 0.3f) t.add ("random");
    if (get ("aA") > 150) { t.add ("slow"); t.add ("swell"); }
    if (get ("ring") > 0.3f) { t.add ("metallic"); t.add ("ring-mod"); }
    if (get ("subLevel") > 0.3f) { t.add ("sub"); t.add ("fat"); }
    if (get ("reso") > 0.6f && get ("cutoff") < 1200 && get ("fEnv") > 0.3f) t.add ("acid");
    if (get ("aA") < 15 && get ("revMix") < 0.3f) t.add ("punchy");
    t.add (category.toLowerCase().replace (" & ", " ").replace (" ", "-"));
    t.removeDuplicates (false);
    return t;
}
} // namespace

const PresetBank& PresetBank::get()
{
    static const PresetBank bank;
    return bank;
}

PresetBank::PresetBank()
{
    presets.reserve (1000);
    int catIndex = 0;
    for (auto& cat : kCategories)
    {
        categories.add (cat.name);
        for (int i = 0; i < 100; ++i)
        {
            Preset p;
            p.category = cat.name;
            const int a = i % 10;
            const int n = (i / 10 + a * 3) % 10;
            p.name = juce::String (cat.adjectives[a]) + " " + cat.nouns[n];

            for (auto& s : getParamSpecs())
                if (s.inPresets) p.values[s.id] = s.def;

            Gen g { juce::Random ((juce::int64) (catIndex * 7919 + i * 104729 + 17)), p.values };
            cat.fn (g);

            // límites de seguridad
            for (auto& [id, val] : p.values)
                if (auto* s = findSpec (id))
                    val = juce::jlimit (s->min, s->max, val);

            p.tags = deriveTags (p.values, p.category);
            presets.push_back (std::move (p));
        }
        ++catIndex;
    }
}

juce::Array<int> PresetBank::getIndicesForCategory (const juce::String& category) const
{
    juce::Array<int> r;
    for (int i = 0; i < size(); ++i)
        if (presets[(size_t) i].category == category) r.add (i);
    return r;
}

juce::StringArray PresetBank::getAllTags() const
{
    juce::StringArray all;
    for (auto& p : presets) all.addArray (p.tags);
    all.removeDuplicates (true);
    all.sort (true);
    return all;
}

juce::Array<int> PresetBank::search (const juce::String& query, const juce::String& category, int limit) const
{
    juce::StringArray tokens;
    tokens.addTokens (query.toLowerCase(), " ,;/", "\"");
    tokens.removeEmptyStrings();

    std::vector<std::pair<int, int>> scored; // (score, index)
    for (int i = 0; i < size(); ++i)
    {
        const auto& p = presets[(size_t) i];
        if (category.isNotEmpty() && ! p.category.equalsIgnoreCase (category)
            && ! p.category.containsIgnoreCase (category))
            continue;

        int score = tokens.isEmpty() ? 1 : 0;
        const auto name = p.name.toLowerCase(), cat = p.category.toLowerCase();
        for (auto& t : tokens)
        {
            if (name.contains (t)) score += 3;
            if (cat.contains (t)) score += 2;
            for (auto& tag : p.tags)
            {
                if (tag == t) score += 2;
                else if (tag.contains (t) || t.contains (tag)) score += 1;
            }
        }
        if (score > 0) scored.emplace_back (score, i);
    }
    std::stable_sort (scored.begin(), scored.end(), [] (auto& a, auto& b) { return a.first > b.first; });

    juce::Array<int> r;
    for (auto& s : scored)
    {
        if (r.size() >= limit) break;
        r.add (s.second);
    }
    return r;
}
} // namespace synthinking
