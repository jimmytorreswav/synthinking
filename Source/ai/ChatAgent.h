#pragma once
// Synthinking AI - chat con Claude (Messages API + tool use) que controla el plugin.
// Las peticiones HTTP corren en un hilo propio; las herramientas se ejecutan en el
// hilo de mensajes a través de ChatToolHost.

#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <juce_data_structures/juce_data_structures.h>
#include <deque>
#include <memory>

namespace synthinking
{
class ChatToolHost
{
public:
    virtual ~ChatToolHost() = default;
    /** Se llama en el hilo de mensajes. Devuelve el texto del tool_result. `isError` marca fallos. */
    virtual juce::String executeTool (const juce::String& name, const juce::var& input, bool& isError) = 0;
    /** Referencia de parámetros/tags para el prompt de sistema (estable -> cacheable). */
    virtual juce::String getToolReference() const = 0;
};

class ChatAgent : private juce::Thread, public juce::ChangeBroadcaster
{
public:
    struct Entry
    {
        enum class Role { user, assistant, action, error };
        Role role;
        juce::String text;
    };

    explicit ChatAgent (ChatToolHost& host);
    ~ChatAgent() override;

    void send (const juce::String& userText);
    void clear();
    bool isBusy() const { return busy.load(); }
    std::vector<Entry> getEntries() const;

    void setApiKey (const juce::String& key);
    juce::String getApiKey() const;
    bool hasApiKey() const { return getApiKey().isNotEmpty(); }

    static constexpr const char* kModel = "claude-opus-5-5";

private:
    void run() override;
    void runConversation (const juce::String& userText);
    juce::var callApi (const juce::var& body, juce::String& error);
    juce::var buildRequest() const;
    static juce::var buildTools();
    juce::String buildSystemPrompt() const;
    juce::String runOnMessageThread (const juce::String& name, const juce::var& input, bool& isError);
    void addEntry (Entry::Role role, const juce::String& text);

    ChatToolHost& host;
    std::unique_ptr<juce::PropertiesFile> settings;

    mutable juce::CriticalSection lock;
    std::vector<Entry> entries;
    juce::Array<juce::var> history; // mensajes de la API (solo hilo de trabajo + clear con lock)
    std::deque<juce::String> pending;
    juce::WaitableEvent wake;
    std::atomic<bool> busy { false };
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>> (true);
};
} // namespace synthinking
