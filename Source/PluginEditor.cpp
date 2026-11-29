#include "PluginEditor.h"

using namespace synthinking;
using namespace synthinking::theme;

namespace
{
using Sec = SectionPage::Section;

std::vector<std::vector<Sec>> synthLayout()
{
    return {
        { { "Input", { "inGain", "gate", "sens", "semi" }, cyan },
          { "Pitch / Hard Tune", { "tuneAmt", "key", "scale", "glide", "legato", "lfoPitch", "lfoRate", "lfoWave" }, magenta },
          { "Osc 1 / Unison", { "o1Wave", "o1Voices", "o1Detune", "o1Spread", "o1Level" }, cyan },
          { "Osc 2 / Sub", { "o2Wave", "o2Level", "o2Oct", "o2Semi", "o2Fine", "ring", "subLevel", "noise" }, violet } },
        { { "Filter", { "fType", "cutoff", "reso", "fDrive", "fEnv", "keyTrk", "dynCut", "lfoCut" }, magenta },
          { "Filter Env", { "fA", "fD", "fS", "fR" }, cyan },
          { "Amp Env", { "aA", "aD", "aS", "aR", "ampDyn" }, violet },
          { "Output", { "synthLvl", "dry", "outGain" }, cyan } },
    };
}

std::vector<std::vector<Sec>> fxLayout()
{
    return {
        { { "Vocoder", { "vocMix", "vocShift", "vocRel" }, magenta },
          { "Formant", { "fmtMix", "fmtVowel", "fmtShift", "fmtReso", "lfoVowel" }, cyan },
          { "Distortion", { "distType", "distDrive", "distTone", "distMix" }, magenta },
          { "Bitcrusher", { "crBits", "crRate", "crMix" }, violet } },
        { { "Chorus", { "choMix", "choDepth", "choRate" }, cyan },
          { "Delay", { "dlyMix", "dlySync", "dlyDiv", "dlyTime", "dlyFb", "dlyPing" }, violet },
          { "Reverb", { "revMix", "revSize", "revDamp" }, magenta },
          { "Output", { "synthLvl", "dry", "outGain" }, cyan } },
    };
}
} // namespace

//==============================================================================
PresetBrowser::PresetBrowser (SynthinkingAudioProcessor& p) : processor (p)
{
    const auto& bank = PresetBank::get();
    category.addItemList (bank.getCategories(), 1);
    category.onChange = [this] { fillPresetsForCategory (category.getSelectedItemIndex()); };
    preset.onChange = [this]
    {
        const int i = preset.getSelectedItemIndex();
        if (i >= 0 && i < shownIndices.size() && shownIndices[i] != processor.getCurrentPresetIndex())
            processor.applyPreset (shownIndices[i]);
    };
    prev.onClick = [this] { step (-1); };
    next.onClick = [this] { step (1); };
    random.onClick = [this] { processor.applyPreset (juce::Random::getSystemRandom().nextInt (PresetBank::get().size())); };
    random.setTooltip ("Preset aleatorio");
    for (auto* c : { (juce::Component*) &category, (juce::Component*) &preset, (juce::Component*) &prev,
                     (juce::Component*) &next, (juce::Component*) &random })
        addAndMakeVisible (c);
    timerCallback();
    startTimerHz (10);
}

void PresetBrowser::fillPresetsForCategory (int categoryIndex)
{
    const auto& bank = PresetBank::get();
    shownIndices = bank.getIndicesForCategory (bank.getCategories()[categoryIndex]);
    preset.clear (juce::dontSendNotification);
    for (int i = 0; i < shownIndices.size(); ++i)
        preset.addItem (juce::String (shownIndices[i] % 100 + 1).paddedLeft ('0', 3) + "  " + bank[shownIndices[i]].name, i + 1);
    const int pos = shownIndices.indexOf (processor.getCurrentPresetIndex());
    preset.setSelectedItemIndex (pos, juce::dontSendNotification);
}

void PresetBrowser::step (int delta)
{
    const int n = PresetBank::get().size();
    processor.applyPreset ((processor.getCurrentPresetIndex() + delta + n) % n);
}

void PresetBrowser::timerCallback()
{
    const int cur = processor.getCurrentPresetIndex();
    if (cur == lastPreset) return;
    lastPreset = cur;
    const auto& bank = PresetBank::get();
    const int catIndex = bank.getCategories().indexOf (bank[cur].category);
    if (category.getSelectedItemIndex() != catIndex)
    {
        category.setSelectedItemIndex (catIndex, juce::dontSendNotification);
        fillPresetsForCategory (catIndex);
    }
    preset.setSelectedItemIndex (shownIndices.indexOf (cur), juce::dontSendNotification);
    repaint();
}

void PresetBrowser::paint (juce::Graphics& g)
{
    drawHudPanel (g, getLocalBounds().toFloat(), "Preset Matrix", cyan);
    const auto& p = PresetBank::get()[processor.getCurrentPresetIndex()];
    auto r = getLocalBounds().reduced (14, 0).withTrimmedTop (98);
    g.setFont (mono (10.0f));
    g.setColour (dim);
    g.drawText ("#" + juce::String (processor.getCurrentPresetIndex() + 1).paddedLeft ('0', 4) + " / 1000   TAGS: "
                    + p.tags.joinIntoString (" "), r.removeFromTop (16), juce::Justification::centredLeft, true);
}

void PresetBrowser::resized()
{
    auto r = getLocalBounds().reduced (14, 0).withTrimmedTop (32);
    auto row1 = r.removeFromTop (26);
    category.setBounds (row1);
    r.removeFromTop (8);
    auto row2 = r.removeFromTop (28);
    random.setBounds (row2.removeFromRight (44));
    row2.removeFromRight (4);
    next.setBounds (row2.removeFromRight (30));
    row2.removeFromRight (4);
    prev.setBounds (row2.removeFromRight (30));
    row2.removeFromRight (6);
    preset.setBounds (row2);
}

//==============================================================================
MainContent::MainContent (SynthinkingAudioProcessor& p)
    : processor (p),
      core (p.getTelemetry()),
      presets (p),
      synthPage (p.apvts, synthLayout()),
      fxPage (p.apvts, fxLayout()),
      chat (p.getChat()),
      mode (p.apvts, "mode"),
      octave (p.apvts, "octave")
{
    addAndMakeVisible (core);
    addAndMakeVisible (presets);
    addChildComponent (synthPage);
    addChildComponent (fxPage);
    addAndMakeVisible (chat);
    addAndMakeVisible (mode);
    addAndMakeVisible (octave);

    for (auto* t : { &synthTab, &fxTab })
    {
        t->setClickingTogglesState (false);
        addAndMakeVisible (t);
    }
    synthTab.setComponentID ("synthTab");
    fxTab.setComponentID ("fxTab");
    synthTab.onClick = [this] { showPage (0); };
    fxTab.onClick = [this] { showPage (1); };
    showPage (0);
}

void MainContent::showPage (int index)
{
    synthPage.setVisible (index == 0);
    fxPage.setVisible (index == 1);
    synthTab.setToggleState (index == 0, juce::dontSendNotification);
    fxTab.setToggleState (index == 1, juce::dontSendNotification);
}

void MainContent::paint (juce::Graphics& g)
{
    // fondo: degradado + rejilla en perspectiva
    juce::ColourGradient bg (bg1, 0, 0, bg0, 0, (float) getHeight(), false);
    bg.addColour (0.5, juce::Colour (0xff070a16));
    g.setGradientFill (bg);
    g.fillAll();

    g.setColour (cyan.withAlpha (0.035f));
    for (int x = 0; x < getWidth(); x += 32) g.drawVerticalLine (x, 0.0f, (float) getHeight());
    for (int y = 0; y < getHeight(); y += 32) g.drawHorizontalLine (y, 0.0f, (float) getWidth());

    juce::ColourGradient glow (violet.withAlpha (0.18f), 540, 110, juce::Colours::transparentBlack, 540 + 520, 110, true);
    g.setGradientFill (glow);
    g.fillRect (getLocalBounds().removeFromTop (260));

    // logo
    auto l = logoArea.toFloat();
    drawHudPanel (g, l, {}, cyan);
    auto t = l.reduced (18, 14);
    g.setFont (mono (10.5f, true));
    g.setColour (cyan.withAlpha (0.8f));
    g.drawText ("NEURAL AUDIO-TO-SYNTH ENGINE", t.removeFromTop (16), juce::Justification::centredLeft);
    g.setFont (sans (40.0f, true));
    juce::ColourGradient logo (cyan, t.getX(), 0, magenta, t.getX() + 300, 0, false);
    g.setGradientFill (logo);
    auto titleArea = t.removeFromTop (48);
    g.drawText ("SYNTHINKING", titleArea, juce::Justification::centredLeft);
    g.setColour (cyan.withAlpha (0.12f));
    g.drawText ("SYNTHINKING", titleArea.translated (0, 2), juce::Justification::centredLeft);
    g.setFont (mono (10.0f));
    g.setColour (dim);
    g.drawText ("v0.1  //  BASS  GUITAR  VOICE  ->  SYNTH", t.removeFromTop (16), juce::Justification::centredLeft);

    // estado del tracker
    auto& tel = processor.getTelemetry();
    auto s = statusArea.toFloat();
    g.setFont (mono (10.0f));
    const float conf = tel.confidence.load();
    g.setColour (dim);
    g.drawText ("TRACK CONF", s.removeFromTop (14), juce::Justification::centredLeft);
    auto bar = s.removeFromTop (6);
    g.setColour (line);
    g.fillRoundedRectangle (bar, 3.0f);
    g.setColour (conf > 0.8f ? ok : magenta);
    g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * juce::jlimit (0.0f, 1.0f, conf)), 3.0f);
}

void MainContent::resized()
{
    auto r = getLocalBounds().reduced (16);
    auto chatArea = r.removeFromRight (370);
    chat.setBounds (chatArea);
    r.removeFromRight (16);

    auto header = r.removeFromTop (232);
    logoArea = header.removeFromLeft (360).withHeight (128);
    auto under = juce::Rectangle<int> (logoArea.getX(), logoArea.getBottom() + 10, 360, 94);
    mode.setBounds (under.removeFromLeft (120).reduced (4, 8));
    octave.setBounds (under.removeFromLeft (110).reduced (4, 2));
    statusArea = under.reduced (8, 20);

    auto presetArea = header.removeFromRight (360);
    presets.setBounds (presetArea.removeFromTop (128));
    auto tabs = presetArea.withTrimmedTop (14).removeFromTop (34);
    synthTab.setBounds (tabs.removeFromLeft (tabs.getWidth() / 2 - 4));
    tabs.removeFromLeft (8);
    fxTab.setBounds (tabs);

    core.setBounds (header.reduced (10, 0));

    r.removeFromTop (12);
    synthPage.setBounds (r);
    fxPage.setBounds (r);
}

//==============================================================================
SynthinkingAudioProcessorEditor::SynthinkingAudioProcessorEditor (SynthinkingAudioProcessor& p)
    : AudioProcessorEditor (&p), content (p)
{
    setLookAndFeel (&lookAndFeel);
    addAndMakeVisible (content);
    content.setBounds (0, 0, MainContent::kWidth, MainContent::kHeight);

    setResizable (true, true);
    setResizeLimits (MainContent::kWidth / 2, MainContent::kHeight / 2, MainContent::kWidth * 3 / 2, MainContent::kHeight * 3 / 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) MainContent::kWidth / (double) MainContent::kHeight);
    setSize (MainContent::kWidth * 9 / 10, MainContent::kHeight * 9 / 10);
}

SynthinkingAudioProcessorEditor::~SynthinkingAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void SynthinkingAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg0);
}

void SynthinkingAudioProcessorEditor::resized()
{
    const float scale = (float) getWidth() / (float) MainContent::kWidth;
    content.setTransform (juce::AffineTransform::scale (scale));
}
