#pragma once
// Synthinking AI - panel de chat con Claude.

#include "Theme.h"
#include "../ai/ChatAgent.h"

namespace synthinking
{
class ChatPanel : public juce::Component, private juce::ChangeListener, private juce::Timer
{
public:
    explicit ChatPanel (ChatAgent& agent);
    ~ChatPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    class MessageList : public juce::Component
    {
    public:
        void setEntries (std::vector<ChatAgent::Entry> e, bool busyNow, int width);
        void paint (juce::Graphics&) override;
        float dots = 0.0f;
        bool busy = false;

    private:
        struct Item { ChatAgent::Entry entry; juce::TextLayout layout; juce::Rectangle<float> bubble; };
        std::vector<Item> items;
    };

    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    void sendCurrent();
    void refresh();
    void showKeyEditor (bool show);

    ChatAgent& agent;
    juce::Viewport viewport;
    MessageList list;
    juce::TextEditor input, keyEditor;
    juce::TextButton sendButton { "SEND" }, keyButton { "KEY" }, clearButton { "CLEAR" }, saveKeyButton { "SAVE" };
    juce::OwnedArray<juce::TextButton> suggestions;
    bool keyEditorVisible = false;
    float phase = 0.0f;
};
} // namespace synthinking
