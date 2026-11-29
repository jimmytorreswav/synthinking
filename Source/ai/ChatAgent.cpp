#include "ChatAgent.h"

namespace synthinking
{
namespace
{
juce::var obj (std::initializer_list<std::pair<const char*, juce::var>> props)
{
    auto* o = new juce::DynamicObject();
    for (auto& [k, v] : props) o->setProperty (k, v);
    return juce::var (o);
}

juce::var arr (std::initializer_list<juce::var> items)
{
    juce::Array<juce::var> a;
    for (auto& i : items) a.add (i);
    return juce::var (a);
}

juce::var strictTool (const char* name, const char* description, juce::var properties, juce::StringArray required)
{
    juce::Array<juce::var> req;
    for (auto& r : required) req.add (r);
    return obj ({ { "name", name },
                  { "description", description },
                  { "strict", true },
                  { "input_schema", obj ({ { "type", "object" },
                                           { "properties", properties },
                                           { "required", juce::var (req) },
                                           { "additionalProperties", false } }) } });
}
} // namespace

ChatAgent::ChatAgent (ChatToolHost& h) : juce::Thread ("Synthinking AI"), host (h)
{
    juce::PropertiesFile::Options o;
    o.applicationName = "Synthinking";
    o.filenameSuffix = ".settings";
    o.folderName = "Synthinking";
    o.osxLibrarySubFolder = "Application Support";
    settings = std::make_unique<juce::PropertiesFile> (o);
    startThread();
}

ChatAgent::~ChatAgent()
{
    alive->store (false);
    signalThreadShouldExit();
    wake.signal();
    stopThread (5000);
}

void ChatAgent::setApiKey (const juce::String& key)
{
    settings->setValue ("anthropicApiKey", key.trim());
    settings->saveIfNeeded();
}

juce::String ChatAgent::getApiKey() const
{
    auto key = settings->getValue ("anthropicApiKey");
    if (key.isEmpty())
        key = juce::SystemStats::getEnvironmentVariable ("ANTHROPIC_API_KEY", {});
    return key.trim();
}

void ChatAgent::send (const juce::String& userText)
{
    if (userText.trim().isEmpty()) return;
    {
        const juce::ScopedLock sl (lock);
        pending.push_back (userText.trim());
    }
    addEntry (Entry::Role::user, userText.trim());
    wake.signal();
}

void ChatAgent::clear()
{
    {
        const juce::ScopedLock sl (lock);
        if (busy.load()) return;
        entries.clear();
        history.clear();
    }
    sendChangeMessage();
}

std::vector<ChatAgent::Entry> ChatAgent::getEntries() const
{
    const juce::ScopedLock sl (lock);
    return entries;
}

void ChatAgent::addEntry (Entry::Role role, const juce::String& text)
{
    {
        const juce::ScopedLock sl (lock);
        entries.push_back ({ role, text });
    }
    sendChangeMessage();
}

void ChatAgent::run()
{
    while (! threadShouldExit())
    {
        wake.wait (500);
        for (;;)
        {
            juce::String next;
            {
                const juce::ScopedLock sl (lock);
                if (pending.empty()) break;
                next = pending.front();
                pending.pop_front();
            }
            busy = true;
            sendChangeMessage();
            runConversation (next);
            busy = false;
            sendChangeMessage();
            if (threadShouldExit()) return;
        }
    }
}

void ChatAgent::runConversation (const juce::String& userText)
{
    if (! hasApiKey())
    {
        addEntry (Entry::Role::error, "Falta la API key de Anthropic. Pulsa KEY en la cabecera del chat para añadirla.");
        return;
    }

    int historySizeBefore = 0;
    {
        const juce::ScopedLock sl (lock);
        historySizeBefore = history.size();
        history.add (obj ({ { "role", "user" }, { "content", userText } }));
    }

    for (int round = 0; round < 10 && ! threadShouldExit(); ++round)
    {
        juce::String error;
        const auto response = callApi (buildRequest(), error);
        if (error.isNotEmpty())
        {
            addEntry (Entry::Role::error, error);
            // Retira el turno fallido completo para que el historial siga siendo válido.
            const juce::ScopedLock sl (lock);
            history.removeRange (historySizeBefore, history.size() - historySizeBefore);
            return;
        }

        const auto content = response["content"];
        const auto stopReason = response["stop_reason"].toString();

        // Se guarda el contenido completo (thinking, fallback, tool_use...) tal cual: historial append-only.
        {
            const juce::ScopedLock sl (lock);
            history.add (obj ({ { "role", "assistant" }, { "content", content } }));
        }

        juce::Array<juce::var> toolResults;
        if (auto* blocks = content.getArray())
        {
            for (auto& block : *blocks)
            {
                const auto type = block["type"].toString();
                if (type == "text")
                {
                    const auto text = block["text"].toString().trim();
                    if (text.isNotEmpty()) addEntry (Entry::Role::assistant, text);
                }
                else if (type == "tool_use")
                {
                    bool isError = false;
                    const auto name = block["name"].toString();
                    const auto result = runOnMessageThread (name, block["input"], isError);
                    auto r = obj ({ { "type", "tool_result" }, { "tool_use_id", block["id"] }, { "content", result } });
                    if (isError) r.getDynamicObject()->setProperty ("is_error", true);
                    toolResults.add (r);
                }
            }
        }

        if (stopReason == "refusal")
        {
            addEntry (Entry::Role::error, "Claude no ha podido responder a esta petición.");
            const juce::ScopedLock sl (lock);
            history.removeRange (historySizeBefore, history.size() - historySizeBefore);
            return;
        }
        if (stopReason == "max_tokens")
        {
            addEntry (Entry::Role::error, "La respuesta se ha cortado por longitud.");
            const juce::ScopedLock sl (lock);
            history.removeRange (historySizeBefore, history.size() - historySizeBefore);
            return;
        }
        if (stopReason != "tool_use" || toolResults.isEmpty())
            return;

        const juce::ScopedLock sl (lock);
        history.add (obj ({ { "role", "user" }, { "content", juce::var (toolResults) } }));
    }
}

juce::String ChatAgent::runOnMessageThread (const juce::String& name, const juce::var& input, bool& isError)
{
    struct Job
    {
        juce::String name, result;
        juce::var input;
        bool isError = false;
        juce::WaitableEvent done;
    };
    auto job = std::make_shared<Job>();
    job->name = name;
    job->input = input;

    auto* hostPtr = &host;
    auto aliveFlag = alive;
    juce::MessageManager::callAsync ([job, hostPtr, aliveFlag]
    {
        if (aliveFlag->load())
            job->result = hostPtr->executeTool (job->name, job->input, job->isError);
        job->done.signal();
    });

    while (! job->done.wait (50))
        if (threadShouldExit()) { isError = true; return "cancelled"; }

    isError = job->isError;
    if (! isError && name != "get_state" && name != "search_presets")
        addEntry (Entry::Role::action, job->result);
    return job->result;
}

juce::var ChatAgent::buildTools()
{
    auto changeItem = obj ({ { "type", "object" },
                             { "properties", obj ({ { "id", obj ({ { "type", "string" }, { "description", "Parameter id, e.g. cutoff" } }) },
                                                    { "value", obj ({ { "type", "string" }, { "description", "New value: a number in the parameter's plain range (percent parameters use 0..1), a choice name, or on/off" } }) } }) },
                             { "required", arr ({ "id", "value" }) },
                             { "additionalProperties", false } });

    return arr ({
        strictTool ("get_state", "Returns the current value of every parameter and the loaded preset. Call before making relative changes (\"more\", \"less\").",
                    obj ({}), {}),
        strictTool ("set_parameters", "Sets one or more plugin parameters at once. Values are clamped to each parameter's range.",
                    obj ({ { "changes", obj ({ { "type", "array" }, { "items", changeItem } }) } }), { "changes" }),
        strictTool ("search_presets", "Searches the 1000 factory presets by words matched against names, categories and tags (English tags). Returns index, name, category and tags.",
                    obj ({ { "query", obj ({ { "type", "string" }, { "description", "Space-separated English keywords, e.g. 'supersaw bright delay'. Empty to list a category." } }) },
                           { "category", obj ({ { "type", "string" }, { "description", "Exact category name to restrict to, or empty for all" } }) },
                           { "limit", obj ({ { "type", "integer" }, { "description", "Max results (1-30)" } }) } }),
                    { "query", "category", "limit" }),
        strictTool ("load_preset", "Loads a factory preset by its index (0-999). Input, octave, dry and output settings are kept.",
                    obj ({ { "index", obj ({ { "type", "integer" } }) } }), { "index" }),
    });
}

juce::String ChatAgent::buildSystemPrompt() const
{
    return juce::String (
        "You are Synthinking AI, the sound-design assistant built into Synthinking, a real-time audio-to-synth plugin. "
        "A musician plays bass, guitar or sings (mic or line input); the plugin tracks the monophonic pitch and dynamics "
        "and drives a mono lead synthesizer: Osc 1 with unison (supersaw), Osc 2 + ring mod, sub, noise, a ladder filter "
        "with its own envelope, amp envelope, LFO, Hard Tune (scale quantization), then an FX chain: Vocoder (the input "
        "articulates the synth, with formant shift), Formant filter (vowels A-E-I-O-U with shift), Distortion (2x "
        "oversampled), Bitcrusher, Chorus, Delay (tempo sync, ping-pong) and Reverb.\n\n"
        "How to help:\n"
        "- Reply in the user's language (often Spanish), briefly and like a producer: one or two sentences about what you changed and why.\n"
        "- For sound requests, use set_parameters with musically sensible values; change several related parameters together. "
        "Call get_state first when the request is relative (more/less) or depends on the current sound.\n"
        "- For preset requests, call search_presets with English keywords from the tag list below, pick the best match, "
        "and load it with load_preset if the user wants to hear it; mention a couple of alternatives by name.\n"
        "- Percent parameters take 0..1. Times are milliseconds, cutoff is Hz, levels are dB.\n"
        "- Playing tips: for a bass used as a lead, suggest Octave +1 or +2; for voice, Vocoder and Formant work best.\n"
        "- Never invent parameter ids; use only the ones below.\n\n")
        + host.getToolReference();
}

juce::var ChatAgent::buildRequest() const
{
    auto system = arr ({ obj ({ { "type", "text" }, { "text", buildSystemPrompt() },
                                { "cache_control", obj ({ { "type", "ephemeral" } }) } }) });
    juce::Array<juce::var> messages;
    {
        const juce::ScopedLock sl (lock);
        messages = history;
    }
    return obj ({ { "model", kModel },
                  { "max_tokens", 16000 },
                  { "output_config", obj ({ { "effort", "low" } }) },
                  { "fallbacks", "default" },
                  { "system", system },
                  { "tools", buildTools() },
                  { "messages", juce::var (messages) } });
}

juce::var ChatAgent::callApi (const juce::var& body, juce::String& error)
{
    const auto key = getApiKey();
    const juce::String headers = "Content-Type: application/json\r\n"
                                 "x-api-key: " + key + "\r\n"
                                 "anthropic-version: 2026-10-21\r\n"
                                 "anthropic-beta: server-side-fallback-2026-07-01\r\n";

    int status = 0;
    auto url = juce::URL ("https://api.anthropic.com/v1/messages").withPOSTData (juce::JSON::toString (body, true));
    auto options = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inPostData)
                       .withExtraHeaders (headers)
                       .withHttpRequestCmd ("POST")
                       .withConnectionTimeoutMs (120000)
                       .withStatusCode (&status)
                       .withProgressCallback ([this] (int, int) { return ! threadShouldExit(); });

    for (int attempt = 0; attempt < 3; ++attempt)
    {
        auto stream = url.createInputStream (options);
        if (stream == nullptr)
        {
            error = "No se pudo conectar con api.anthropic.com. Revisa tu conexión a internet.";
            return {};
        }
        const auto text = stream->readEntireStreamAsString();
        const auto parsed = juce::JSON::parse (text);

        if (status == 200)
            return parsed;

        // reintento con espera en sobrecarga / límite de velocidad
        if ((status == 429 || status == 529 || status >= 500) && attempt < 2 && ! threadShouldExit())
        {
            juce::Thread::sleep (1500 * (attempt + 1));
            continue;
        }

        const auto msg = parsed["error"]["message"].toString();
        if (status == 401) error = "API key no válida (401). Revísala en KEY.";
        else if (status == 429) error = "Límite de peticiones alcanzado (429). Inténtalo en unos segundos.";
        else error = "Error de la API (" + juce::String (status) + "): " + (msg.isNotEmpty() ? msg : text.substring (0, 200));
        return {};
    }
    error = "La API no respondió.";
    return {};
}
} // namespace synthinking
