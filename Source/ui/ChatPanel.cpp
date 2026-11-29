#include "ChatPanel.h"

namespace synthinking
{
using namespace theme;

namespace
{
const char* kSuggestions[] = {
    "Hazlo más agresivo",
    "Busca un lead con vocoder",
    "Más brillo y un delay a 1/8",
    "Quiero un hard tune en La menor",
    "Lead de bajo estilo synthwave",
};
}

//==============================================================================
void ChatPanel::MessageList::setEntries (std::vector<ChatAgent::Entry> e, bool busyNow, int width)
{
    busy = busyNow;
    items.clear();
    float y = 8.0f;
    const float maxW = (float) width * 0.86f;

    for (auto& entry : e)
    {
        Item it;
        it.entry = entry;
        juce::AttributedString s;
        const bool isAction = entry.role == ChatAgent::Entry::Role::action;
        const auto colour = entry.role == ChatAgent::Entry::Role::error ? danger
                          : isAction ? dim.brighter (0.2f) : text;
        s.append (isAction ? juce::String::fromUTF8 ("\xe2\x9f\xa1 ") + entry.text : entry.text,
                  isAction ? mono (11.0f) : sans (13.5f), colour);
        s.setLineSpacing (2.0f);
        s.setWordWrap (juce::AttributedString::byWord);
        it.layout.createLayout (s, isAction ? (float) width - 24.0f : maxW - 20.0f);

        const float w = isAction ? (float) width - 16.0f : juce::jmin (maxW, it.layout.getWidth() + 22.0f);
        const float h = it.layout.getHeight() + (isAction ? 8.0f : 18.0f);
        const bool right = entry.role == ChatAgent::Entry::Role::user;
        it.bubble = { right ? (float) width - w - 8.0f : 8.0f, y, w, h };
        y += h + (isAction ? 4.0f : 10.0f);
        items.push_back (std::move (it));
    }
    setSize (width, (int) y + (busy ? 36 : 8));
}

void ChatPanel::MessageList::paint (juce::Graphics& g)
{
    for (auto& it : items)
    {
        const auto role = it.entry.role;
        if (role == ChatAgent::Entry::Role::action)
        {
            it.layout.draw (g, it.bubble.reduced (8.0f, 4.0f));
            continue;
        }
        const auto accent = role == ChatAgent::Entry::Role::user ? magenta
                          : role == ChatAgent::Entry::Role::error ? danger : cyan;
        g.setColour (accent.withAlpha (0.08f));
        g.fillRoundedRectangle (it.bubble, 8.0f);
        g.setColour (accent.withAlpha (0.55f));
        g.drawRoundedRectangle (it.bubble, 8.0f, 1.0f);
        it.layout.draw (g, it.bubble.reduced (11.0f, 9.0f));
    }

    if (busy)
    {
        const float y = (float) getHeight() - 28.0f;
        g.setFont (mono (11.0f));
        g.setColour (cyan.withAlpha (0.8f));
        g.drawText ("CLAUDE PROCESSING", 14, (int) y, 160, 20, juce::Justification::centredLeft);
        for (int i = 0; i < 3; ++i)
        {
            const float a = 0.3f + 0.7f * (0.5f + 0.5f * std::sin (dots * 4.0f - (float) i));
            g.setColour (magenta.withAlpha (a));
            g.fillEllipse (172.0f + (float) i * 10.0f, y + 7.0f, 6.0f, 6.0f);
        }
    }
}

//==============================================================================
ChatPanel::ChatPanel (ChatAgent& a) : agent (a)
{
    viewport.setViewedComponent (&list, false);
    viewport.setScrollBarsShown (true, false);
    viewport.setScrollBarThickness (6);
    addAndMakeVisible (viewport);

    input.setMultiLine (false);
    input.setReturnKeyStartsNewLine (false);
    input.setTextToShowWhenEmpty (juce::String::fromUTF8 ("Pídele algo a Claude... (ej. \"más oscuro con reverb\")"), dim);
    input.setFont (sans (14.0f));
    input.setIndents (10, 8);
    input.onReturnKey = [this] { sendCurrent(); };
    addAndMakeVisible (input);

    sendButton.onClick = [this] { sendCurrent(); };
    addAndMakeVisible (sendButton);

    keyButton.onClick = [this] { showKeyEditor (! keyEditorVisible); };
    keyButton.setTooltip ("API key de Anthropic (console.anthropic.com)");
    addAndMakeVisible (keyButton);

    clearButton.onClick = [this] { agent.clear(); };
    addAndMakeVisible (clearButton);

    keyEditor.setPasswordCharacter ((juce::juce_wchar) 0x2022);
    keyEditor.setTextToShowWhenEmpty ("sk-ant-...", dim);
    keyEditor.setFont (mono (13.0f));
    keyEditor.onReturnKey = [this] { saveKeyButton.triggerClick(); };
    addChildComponent (keyEditor);
    saveKeyButton.onClick = [this]
    {
        agent.setApiKey (keyEditor.getText());
        keyEditor.clear();
        showKeyEditor (false);
        refresh();
    };
    addChildComponent (saveKeyButton);

    for (auto* s : kSuggestions)
    {
        auto* b = suggestions.add (new juce::TextButton (juce::String::fromUTF8 (s)));
        b->onClick = [this, b] { agent.send (b->getButtonText()); };
        addAndMakeVisible (b);
    }

    agent.addChangeListener (this);
    startTimerHz (20);
    refresh();
}

ChatPanel::~ChatPanel()
{
    agent.removeChangeListener (this);
}

void ChatPanel::showKeyEditor (bool show)
{
    keyEditorVisible = show;
    keyEditor.setVisible (show);
    saveKeyButton.setVisible (show);
    if (show) keyEditor.grabKeyboardFocus();
    resized();
    repaint();
}

void ChatPanel::sendCurrent()
{
    const auto t = input.getText().trim();
    if (t.isEmpty()) return;
    agent.send (t);
    input.clear();
}

void ChatPanel::refresh()
{
    const auto entries = agent.getEntries();
    const bool atBottom = viewport.getViewPositionY() + viewport.getHeight() >= list.getHeight() - 20;
    list.setEntries (entries, agent.isBusy(), juce::jmax (100, viewport.getWidth() - 8));
    if (atBottom || agent.isBusy())
        viewport.setViewPosition (0, juce::jmax (0, list.getHeight() - viewport.getHeight()));

    const bool empty = entries.empty();
    for (auto* s : suggestions) s->setVisible (empty && ! keyEditorVisible);
    sendButton.setEnabled (! agent.isBusy());
    repaint();
}

void ChatPanel::changeListenerCallback (juce::ChangeBroadcaster*) { refresh(); }

void ChatPanel::timerCallback()
{
    phase += 0.05f;
    if (agent.isBusy())
    {
        list.dots = phase;
        list.repaint();
    }
    repaint (getLocalBounds().removeFromTop (70));
}

void ChatPanel::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    drawHudPanel (g, r, {}, magenta);

    auto header = r.reduced (16, 12).removeFromTop (46);
    g.setFont (mono (11.0f, true));
    g.setColour (magenta);
    g.drawText ("// SYNTHINKING AI", header.removeFromTop (16), juce::Justification::centredLeft);
    g.setFont (sans (19.0f, true));
    juce::ColourGradient grad (cyan, header.getX(), 0, magenta, header.getX() + 200, 0, false);
    g.setGradientFill (grad);
    g.drawText ("Neural Assistant", header.removeFromTop (26), juce::Justification::centredLeft);

    // estado
    const bool hasKey = agent.hasApiKey();
    const auto status = agent.isBusy() ? cyan : (hasKey ? ok : danger);
    const float pulse = 0.5f + 0.5f * std::sin (phase * (agent.isBusy() ? 6.0f : 2.0f));
    auto dot = juce::Rectangle<float> (8, 8).withCentre ({ r.getRight() - 24.0f, r.getY() + 26.0f });
    g.setColour (status.withAlpha (0.3f * pulse));
    g.fillEllipse (dot.expanded (5));
    g.setColour (status);
    g.fillEllipse (dot);
    g.setFont (mono (9.5f));
    g.setColour (dim);
    g.drawText (hasKey ? juce::String ("CLAUDE // ") + ChatAgent::kModel : juce::String ("NO API KEY"),
                juce::Rectangle<float> (r.getRight() - 250, r.getY() + 19, 212, 14), juce::Justification::centredRight);

    if (agent.getEntries().empty() && ! keyEditorVisible)
    {
        auto info = viewport.getBounds().toFloat().reduced (14, 10).removeFromTop (110);
        g.setFont (sans (13.0f));
        g.setColour (text.withAlpha (0.85f));
        g.drawFittedText (juce::String::fromUTF8 (
            "Describe el sonido que buscas y Claude ajusta los parámetros, busca entre los 1000 presets "
            "o te explica cómo sacar más partido a tu instrumento."), info.toNearestInt(), juce::Justification::topLeft, 6);
    }
    if (keyEditorVisible)
    {
        auto info = viewport.getBounds().toFloat().reduced (14, 10).removeFromTop (60);
        g.setFont (sans (12.5f));
        g.setColour (text.withAlpha (0.85f));
        g.drawFittedText (juce::String::fromUTF8 ("Pega tu API key de Anthropic (console.anthropic.com). "
                                                  "Se guarda en tu usuario, en la carpeta de ajustes de Synthinking."),
                          info.toNearestInt(), juce::Justification::topLeft, 4);
    }
}

void ChatPanel::resized()
{
    auto r = getLocalBounds().reduced (12);
    auto header = r.removeFromTop (60);
    auto buttons = header.removeFromBottom (22).removeFromRight (120);
    clearButton.setBounds (buttons.removeFromLeft (58));
    buttons.removeFromLeft (4);
    keyButton.setBounds (buttons);

    auto bottom = r.removeFromBottom (40);
    sendButton.setBounds (bottom.removeFromRight (64).reduced (0, 4));
    bottom.removeFromRight (6);
    input.setBounds (bottom.reduced (0, 4));
    r.removeFromBottom (8);

    viewport.setBounds (r);

    if (keyEditorVisible)
    {
        auto k = r.reduced (14).withTrimmedTop (70).removeFromTop (30);
        saveKeyButton.setBounds (k.removeFromRight (60));
        k.removeFromRight (6);
        keyEditor.setBounds (k);
    }

    auto s = r.reduced (14).withTrimmedTop (110);
    for (auto* b : suggestions)
    {
        b->setBounds (s.removeFromTop (30));
        s.removeFromTop (6);
    }
    refresh();
}
} // namespace synthinking
